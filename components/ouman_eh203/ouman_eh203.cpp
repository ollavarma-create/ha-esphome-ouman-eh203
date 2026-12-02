#include "ouman_eh203.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome {
namespace ouman_eh203 {

static const char *const TAG = "ouman_eh203";
static constexpr uint32_t RESPONSE_TIMEOUT_MS = 1500;
static constexpr uint32_t QUIET_MS = 150;
static constexpr size_t ROOM_SLOT = 2;

void OumanComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "Ouman EH-203 read-only measurements");
  ESP_LOGCONFIG(TAG, "  Auto probe: %s, interval %lu ms", probe_.enabled() ? "yes" : "no",
                static_cast<unsigned long>(probe_.interval()));
  for (size_t i = 0; i < SENSOR_COUNT; ++i) {
    if (sensors_[i] != nullptr) {
      ESP_LOGCONFIG(TAG, "  ID %u, normal interval %lu ms", static_cast<unsigned>(poll_id(i)),
                    static_cast<unsigned long>(normal_intervals_[i]));
      LOG_SENSOR("    ", "Measurement", sensors_[i]);
    }
  }
  for (size_t i = 0; i < 2; ++i) {
    if (normal_intervals_[L1_CURVE_SLOT+i] != 0)
      ESP_LOGCONFIG(TAG, "  ID %u, heating curve interval %lu ms", unsigned(65+i),
                    static_cast<unsigned long>(normal_intervals_[L1_CURVE_SLOT+i]));
  }
}

void OumanComponent::setup() {
  last_rx_ms_ = last_finished_ms_ = millis();
}

uint8_t OumanComponent::current_id_() const {
  if (slot_ == IDENTITY) return 1;
  if (slot_ == ROUTING) return 17;
  if (curve_slot(slot_) && legacy_curve_read_) return legacy_curve_id(slot_);
  if (slot_ == L1_TYPE) return 12;
  if (slot_ == L2_TYPE) return 14;
  if (valve_slot(slot_) && valve_phase_ != ValvePhase::VALUE) return valve_config_id(slot_);
  if (slot_ == DIAGNOSTIC) return DIAGNOSTIC_IDS[diagnostic_index_];
  if (slot_ == T6_SLOT && t6_phase_ != T6Phase::VALUE) return 17;
  return poll_id(slot_);
}

uint32_t OumanComponent::active_mask_() const {
  uint32_t mask = 0;
  for (size_t i = 0; i < SENSOR_COUNT; ++i)
    if (scheduler_.interval(i) != 0) mask |= uint32_t(1u << i);
  // Slow configuration reads must not delay live-channel outage detection.
  const uint32_t live = mask & ((uint32_t(1) << NUMERIC_COUNT) - 1);
  return live != 0 ? live : mask;
}

void OumanComponent::set_state_(size_t slot, ChannelState state) {
  if (states_[slot] == state) return;
  const uint32_t before = scheduler_.interval(slot);
  states_[slot] = state;
  const uint32_t after = effective_interval(normal_intervals_[slot], state, probe_.enabled());
  scheduler_.set_interval(slot, after);
  // Recovery resets all channels in one loop iteration; log the batch once
  // instead of producing a burst of per-channel UNKNOWN messages.
  if (state != ChannelState::UNKNOWN)
    ESP_LOGD(TAG, "ID %u: state %u, interval %lu ms", static_cast<unsigned>(poll_id(slot)),
             static_cast<unsigned>(state), static_cast<unsigned long>(after));
  if (before == 0 && after != 0) scheduler_.force_due(slot);
}

void OumanComponent::refresh_channels_() {
  unsigned count = 0;
  for (size_t i = 0; i < SENSOR_COUNT; ++i) {
    if (normal_intervals_[i] == 0 || states_[i] == ChannelState::DISABLED) continue;
    set_state_(i, ChannelState::UNKNOWN);
    scheduler_.force_due(i);
    ++count;
  }
  ESP_LOGD(TAG, "Recovery refresh: %u channels due", count);
}

void OumanComponent::finish_probe_(Result result, uint32_t now) {
  if (slot_ == IDENTITY) {
    firmware_ = result == Result::VALID ? firmware_code(parser_.data()) : 0;
    identity_ok_ = firmware_ != 0;
    if (identity_ok_) {
      ESP_LOGI(TAG, "Probe: EH-203 firmware %u.%02u", unsigned(firmware_ / 100), unsigned(firmware_ % 100));
      if (firmware_ != 215)
        ESP_LOGW(TAG, "Probe: routing interpretation provisional for this firmware; using validated layout");
    } else {
      ESP_LOGW(TAG, "Probe: identity unavailable or unknown");
    }
    slot_ = ROUTING;
    waiting_since_ = now;
    return;
  }
  if (slot_ == L1_TYPE || slot_ == L2_TYPE) {
    const size_t valve = slot_ == L1_TYPE ? L1_VALVE_SLOT : L2_VALVE_SLOT;
    const ValveType type = result == Result::VALID && identity_ok_
        ? valve_type(firmware_, valve, parser_.data()) : ValveType::UNKNOWN;
    apply_valve_type_(valve, type);
    if (type == ValveType::UNKNOWN) probe_success_ = false;
    if (slot_ == L1_TYPE && sensors_[L2_VALVE_SLOT] != nullptr) {
      slot_ = L2_TYPE;
      waiting_since_ = now;
      return;
    }
    continue_probe_(now);
    return;
  }
  if (slot_ == DIAGNOSTIC) {
    if (result == Result::VALID) {
      const auto *d = parser_.data();
      const uint8_t id = current_id_();
      if (single_byte_payload(id))
        ESP_LOGI(TAG, "Diagnostic ID %u raw %02X (decimal %u)", unsigned(id), unsigned(d[0]), unsigned(d[0]));
      else
        ESP_LOGI(TAG, "Diagnostic ID %u raw %02X %02X", unsigned(id), unsigned(d[0]), unsigned(d[1]));
    }
    if (++diagnostic_index_ == DIAGNOSTIC_COUNT) complete_probe_(now);
    else waiting_since_ = now;
    return;
  }
  const bool routing_ok = result == Result::VALID;
  if (routing_ok) {
    // Selected measurement-routing bytes for bench comparison, not identity/serial data.
    const uint8_t *d = parser_.data();
    ESP_LOGD(TAG, "Probe: ID17 routing offsets 3/7/8/9/10/11/12/15/16/19 = %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
             unsigned(d[3]), unsigned(d[7]), unsigned(d[8]), unsigned(d[9]), unsigned(d[10]),
             unsigned(d[11]), unsigned(d[12]), unsigned(d[15]), unsigned(d[16]), unsigned(d[19]));
  }
  const RoomRouting routing = routing_ok && identity_ok_
      ? room_routing(firmware_, parser_.data()) : RoomRouting::UNKNOWN;
  if (sensors_[ROOM_SLOT] != nullptr) {
    if (routing == RoomRouting::DISABLED) {
      set_state_(ROOM_SLOT, ChannelState::DISABLED);
      sensors_[ROOM_SLOT]->publish_state(NAN);
      ESP_LOGI(TAG, "Probe: L1 room not configured; polling suspended until next probe");
    } else {
      if (states_[ROOM_SLOT] == ChannelState::DISABLED) set_state_(ROOM_SLOT, ChannelState::UNKNOWN);
      ESP_LOGI(TAG, "Probe: L1 room routing %s; normal measurement evaluation",
               routing == RoomRouting::ENABLED ? "enabled" : "unknown");
    }
  }
  if (sensors_[T6_SLOT] != nullptr)
    apply_t6_route_(routing_ok && identity_ok_ ? t6_route(firmware_, parser_.data()) : T6Route::UNKNOWN);
  probe_success_ = identity_ok_ && routing_ok;
  if (sensors_[L1_VALVE_SLOT] != nullptr || sensors_[L2_VALVE_SLOT] != nullptr) {
    slot_ = sensors_[L1_VALVE_SLOT] != nullptr ? L1_TYPE : L2_TYPE;
    waiting_since_ = now;
    return;
  }
  continue_probe_(now);
}

void OumanComponent::continue_probe_(uint32_t now) {
  if (diagnostic_probe_ && probe_success_) {
    diagnostic_index_ = 0;
    slot_ = DIAGNOSTIC;
    waiting_since_ = now;
    return;
  }
  complete_probe_(now);
}

void OumanComponent::complete_probe_(uint32_t now) {
  probe_.complete(now, probe_success_);
  slot_ = IDLE;
  if (refresh_after_probe_) {
    refresh_channels_();
    refresh_after_probe_ = false;
  }
  ESP_LOGI(TAG, "Probe complete (%s)", probe_success_ ? "read OK" : "partial; fallback polling");
}

void OumanComponent::apply_t6_route_(T6Route route) {
  if (!t6_is_temperature(route)) {
    set_state_(T6_SLOT, ChannelState::DISABLED);
    sensors_[T6_SLOT]->publish_state(NAN);
    ESP_LOGI(TAG, "T6: temperature route unavailable; polling suspended until next probe");
  } else {
    if (states_[T6_SLOT] == ChannelState::DISABLED) set_state_(T6_SLOT, ChannelState::UNKNOWN);
    ESP_LOGI(TAG, "T6: physical input 6 configured as %s", route == T6Route::L2_ROOM ? "L2 room" : "free temperature");
  }
}

void OumanComponent::apply_valve_type_(size_t slot, ValveType type) {
  if (!voltage_mode(type)) {
    set_state_(slot, ChannelState::DISABLED);
    sensors_[slot]->publish_state(NAN);
    ESP_LOGI(TAG, "ID %u: actuator type %s; percentage polling suspended until next probe",
             unsigned(poll_id(slot)), type == ValveType::THREE_STATE ? "three-state" : "unknown");
  } else {
    if (states_[slot] == ChannelState::DISABLED) set_state_(slot, ChannelState::UNKNOWN);
    ESP_LOGI(TAG, "ID %u: actuator type %s", unsigned(poll_id(slot)),
             type == ValveType::VOLTAGE_0_10 ? "0-10 V" : "2-10 V");
  }
}

// Configuration/value/configuration checks use the same UART owner.
// A matching pair does not make the three wire reads atomic.
bool OumanComponent::advance_valve_(Result &result, float &value, uint32_t now) {
  if (result == Result::VALID || result == Result::REJECTED) observe_reply_();
  if (valve_phase_ == ValvePhase::PRE && result == Result::VALID) {
    valve_before_ = valve_type(firmware_, slot_, parser_.data());
    if (!voltage_mode(valve_before_)) {
      apply_valve_type_(slot_, valve_before_);
      if (valve_before_ == ValveType::UNKNOWN) probe_.force();
      slot_ = IDLE;
      return false;
    }
    valve_phase_ = ValvePhase::VALUE;
    waiting_since_ = now;
    return false;
  }
  if (valve_phase_ == ValvePhase::VALUE && result == Result::VALID) {
    if (!decode_control(slot_, parser_.data(), valve_value_)) {
      result = Result::INVALID;
      value = NAN;
      ESP_LOGW(TAG, "ID %u: invalid valve command", unsigned(poll_id(slot_)));
    } else {
      valve_phase_ = ValvePhase::POST;
      waiting_since_ = now;
      return false;
    }
  } else if (valve_phase_ == ValvePhase::POST && result == Result::VALID) {
    const ValveType after = valve_type(firmware_, slot_, parser_.data());
    if (!voltage_mode(after)) {
      apply_valve_type_(slot_, after);
      if (after == ValveType::UNKNOWN) probe_.force();
      slot_ = IDLE;
      return false;
    }
    if (!matching_voltage_modes(valve_before_, after)) {
      result = Result::INVALID;
      value = NAN;
      ESP_LOGW(TAG, "ID %u: actuator type changed during sample", unsigned(poll_id(slot_)));
    } else {
      value = valve_value_;
    }
  }
  valve_phase_ = ValvePhase::PRE;
  return true;
}

void OumanComponent::observe_reply_() {
  if (link_.reply() && probe_.enabled()) {
    ESP_LOGI(TAG, "Controller communication recovered; scheduling probe and refresh");
    probe_.force();
    refresh_after_probe_ = true;
  }
}

// A T6 value is published only after two matching, validated routing reads.
// The protocol offers no atomic configuration/value snapshot.
bool OumanComponent::advance_t6_(Result &result, float &value, uint32_t now) {
  const bool reply = result == Result::VALID || result == Result::SENSOR_ERROR || result == Result::REJECTED;
  if (reply) observe_reply_();
  if (t6_phase_ == T6Phase::PRE) {
    if (result == Result::VALID) {
      t6_before_ = t6_route(firmware_, parser_.data());
      if (!t6_is_temperature(t6_before_)) {
        apply_t6_route_(t6_before_);
        slot_ = IDLE;
        return false;
      }
      t6_phase_ = T6Phase::VALUE;
      waiting_since_ = now;
      return false;
    }
  } else if (t6_phase_ == T6Phase::VALUE) {
    if (result == Result::VALID || result == Result::SENSOR_ERROR) {
      t6_result_ = result;
      t6_value_ = value;
      t6_phase_ = T6Phase::POST;
      waiting_since_ = now;
      return false;
    }
  } else {
    if (result == Result::VALID) {
      const T6Route after = t6_route(firmware_, parser_.data());
      if (after != t6_before_) {
        apply_t6_route_(after);
        sensors_[T6_SLOT]->publish_state(NAN);
        slot_ = IDLE;
        t6_phase_ = T6Phase::PRE;
        return false;
      }
      result = t6_result_;
      value = t6_value_;
    }
  }
  t6_phase_ = T6Phase::PRE;
  return true;
}

void OumanComponent::finish_(Result result, float value, const char *reason) {
  const uint32_t now = millis();
  if (reason != nullptr) ESP_LOGW(TAG, "ID %u: %s", unsigned(current_id_()), reason);
  if (slot_ == IDENTITY || slot_ == ROUTING || slot_ == DIAGNOSTIC || slot_ == L1_TYPE || slot_ == L2_TYPE) {
    finish_probe_(result, now);
  } else {
    if (!pending_) scheduler_.mark_attempt(slot_, now);
    if (curve_slot(slot_) && result == Result::REJECTED && !legacy_curve_read_ &&
        firmware_ >= 100 && firmware_ < 200) {
      observe_reply_();
      legacy_curve_read_ = true;
      waiting_since_ = now;
      pending_ = false;
      parser_.reset();
      last_finished_ms_ = millis();
      return;
    }
    if (slot_ == T6_SLOT && !advance_t6_(result, value, now)) {
      pending_ = false;
      parser_.reset();
      last_finished_ms_ = millis();
      return;
    }
    if (valve_slot(slot_) && !advance_valve_(result, value, now)) {
      pending_ = false;
      parser_.reset();
      last_finished_ms_ = millis();
      return;
    }
    const bool reply = result == Result::VALID || result == Result::SENSOR_ERROR || result == Result::REJECTED;
    if (reply) observe_reply_();
    else if (result == Result::NONE && pending_) {
      link_.timeout(slot_, active_mask_());
    }
    if (curve_slot(slot_)) publish_curve_(slot_, result);
    else publish_slot_(slot_, result, value);
    // Reuse a control-block response for sibling entities already due at
    // transaction start, without accelerating their configured cadence.
    if (pending_ && slot_ >= TEMPERATURE_COUNT && slot_ < NUMERIC_COUNT) {
      for (size_t i = TEMPERATURE_COUNT; i < NUMERIC_COUNT; ++i) {
        if (i == slot_ || poll_id(i) != poll_id(slot_) || !scheduler_.due(i, started_ms_)) continue;
        scheduler_.mark_attempt(i, started_ms_);
        if (result == Result::NONE) link_.timeout(i, active_mask_());
        publish_slot_(i, result, value);
      }
    }
    slot_ = IDLE;
  }
  pending_ = false;
  parser_.reset();
  last_finished_ms_ = millis();
}

void OumanComponent::publish_slot_(size_t slot, Result result, float value) {
  ChannelState state = ChannelState::COMM_ERROR;
  if (result == Result::VALID) {
    if (slot < TEMPERATURE_COUNT || valve_slot(slot) || decode_control(slot, parser_.data(), value)) {
      state = ChannelState::ACTIVE;
    } else {
      value = NAN;
      ESP_LOGW(TAG, "ID %u: invalid control value", unsigned(poll_id(slot)));
    }
  } else if (result == Result::SENSOR_ERROR) state = ChannelState::SENSOR_FAULT;
  else if (result == Result::REJECTED) state = ChannelState::REJECTED;
  set_state_(slot, state);
  sensors_[slot]->publish_state(value);
  if (slot == 0) {
    outdoor_ = state == ChannelState::ACTIVE ? value : NAN;
    publish_curve_temperatures_();
  }
}

void OumanComponent::publish_curve_(size_t slot, Result result) {
  const size_t i = slot - L1_CURVE_SLOT;
  HeatingCurve &curve = curves_[i];
  curve = HeatingCurve{};
  const bool valid = result == Result::VALID && firmware_ != 0 &&
                     decode_curve(parser_.data(), curve, legacy_curve_read_);
  set_state_(slot, valid ? ChannelState::ACTIVE :
      (result == Result::REJECTED ? ChannelState::REJECTED : ChannelState::COMM_ERROR));
  if (curve_text_[i] != nullptr) {
    char text[128];
    curve_json(curve, text);
    curve_text_[i]->publish_state(text);
  }
  if (curve_temp_[i] != nullptr)
    curve_temp_[i]->publish_state(curve_temperature(curve, outdoor_));
  if (!valid) ESP_LOGW(TAG, "ID %u: heating curve unavailable", unsigned(poll_id(slot)));
}

void OumanComponent::publish_curve_temperatures_() {
  for (size_t i = 0; i < 2; ++i)
    if (curve_temp_[i] != nullptr)
      curve_temp_[i]->publish_state(curve_temperature(curves_[i], outdoor_));
}

void OumanComponent::loop() {
  uint32_t now = millis();
  if (pending_ && uint32_t(now - started_ms_) >= RESPONSE_TIMEOUT_MS)
    finish_(Result::NONE, NAN, "Response timeout");

  for (unsigned i = 0; i < 64 && available(); ++i) {
    uint8_t b;
    if (!read_byte(&b)) break;
    last_rx_ms_ = millis();
    if (!pending_) continue;
    float value = 0;
    switch (parser_.feed(b, value)) {
      case Result::VALID:
        finish_(Result::VALID, value, nullptr);
        break;
      case Result::REJECTED:
        finish_(Result::REJECTED, NAN, "Read rejected");
        break;
      case Result::SENSOR_ERROR:
        finish_(Result::SENSOR_ERROR, NAN, "Sensor disconnected");
        break;
      case Result::INVALID:
        ESP_LOGW(TAG, "Invalid frame discarded");
        break;
      case Result::NONE:
        break;
    }
  }

  if (pending_) return;
  now = millis();
  if (slot_ == IDLE) {
    if (probe_.due(now)) {
      slot_ = IDENTITY;
      identity_ok_ = false;
      firmware_ = 0;
      ESP_LOGI(TAG, "Probe starting");
    } else {
      slot_ = scheduler_.next_due(now);
      if (slot_ == IDLE) return;
      if (slot_ == T6_SLOT) t6_phase_ = T6Phase::PRE;
      if (curve_slot(slot_)) legacy_curve_read_ = false;
      if (valve_slot(slot_)) valve_phase_ = ValvePhase::PRE;
    }
    waiting_since_ = now;
  }
  if (available() || uint32_t(now - last_rx_ms_) < QUIET_MS) {
    if (uint32_t(now - waiting_since_) >= RESPONSE_TIMEOUT_MS)
      finish_(Result::NONE, NAN, "RX not idle; skipping read");
    return;
  }
  if (uint32_t(now - last_finished_ms_) < QUIET_MS) return;
  uint8_t request[6];
  if (!make_read_request(current_id_(), request)) {
    finish_(Result::NONE, NAN, "Unsupported ID");
    return;
  }
  parser_.begin(current_id_());
  started_ms_ = now;
  if (slot_ < SENSOR_COUNT && (slot_ != T6_SLOT || t6_phase_ == T6Phase::PRE) &&
      (!valve_slot(slot_) || valve_phase_ == ValvePhase::PRE) &&
      (!curve_slot(slot_) || !legacy_curve_read_))
    scheduler_.mark_attempt(slot_, now);
  pending_ = true;
  write_array(request, sizeof(request));
}

}  // namespace ouman_eh203
}  // namespace esphome
