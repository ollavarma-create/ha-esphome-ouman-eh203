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
  ESP_LOGCONFIG(TAG, "Ouman EH-203 read-only temperatures");
  ESP_LOGCONFIG(TAG, "  Auto probe: %s, interval %lu ms", probe_.enabled() ? "yes" : "no",
                static_cast<unsigned long>(probe_.interval()));
  for (size_t i = 0; i < SENSOR_COUNT; ++i) {
    if (sensors_[i] != nullptr) {
      ESP_LOGCONFIG(TAG, "  ID %u, normal interval %lu ms", static_cast<unsigned>(TEMPERATURE_IDS[i]),
                    static_cast<unsigned long>(normal_intervals_[i]));
      LOG_SENSOR("    ", "Temperature", sensors_[i]);
    }
  }
}

void OumanComponent::setup() {
  last_rx_ms_ = last_finished_ms_ = millis();
}

uint8_t OumanComponent::current_id_() const {
  if (slot_ == IDENTITY) return 1;
  if (slot_ == ROUTING) return 17;
  return TEMPERATURE_IDS[slot_];
}

uint16_t OumanComponent::active_mask_() const {
  uint16_t mask = 0;
  for (size_t i = 0; i < SENSOR_COUNT; ++i)
    if (scheduler_.interval(i) != 0) mask |= uint16_t(1u << i);
  return mask;
}

void OumanComponent::set_state_(size_t slot, ChannelState state) {
  if (states_[slot] == state) return;
  const uint32_t before = scheduler_.interval(slot);
  states_[slot] = state;
  const uint32_t after = effective_interval(normal_intervals_[slot], state, probe_.enabled());
  scheduler_.set_interval(slot, after);
  ESP_LOGD(TAG, "ID %u: state %u, interval %lu ms", static_cast<unsigned>(TEMPERATURE_IDS[slot]),
           static_cast<unsigned>(state), static_cast<unsigned long>(after));
  if (before == 0 && after != 0) scheduler_.force_due(slot);
}

void OumanComponent::refresh_channels_() {
  for (size_t i = 0; i < SENSOR_COUNT; ++i) {
    if (sensors_[i] == nullptr || states_[i] == ChannelState::DISABLED) continue;
    set_state_(i, ChannelState::UNKNOWN);
    scheduler_.force_due(i);
  }
}

void OumanComponent::finish_probe_(Result result, uint32_t now) {
  if (slot_ == IDENTITY) {
    firmware_ = result == Result::VALID ? firmware_code(parser_.data()) : 0;
    identity_ok_ = firmware_ != 0;
    if (identity_ok_) {
      ESP_LOGI(TAG, "Probe: EH-203 firmware %u.%02u", unsigned(firmware_ / 100), unsigned(firmware_ % 100));
      if (firmware_ != 215)
        ESP_LOGI(TAG, "Probe: routing suppression not verified for this firmware");
    } else {
      ESP_LOGW(TAG, "Probe: identity unavailable or unknown");
    }
    slot_ = ROUTING;
    waiting_since_ = now;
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
  probe_.complete(now, identity_ok_ && routing_ok);
  slot_ = IDLE;
  if (refresh_after_probe_) {
    refresh_channels_();
    refresh_after_probe_ = false;
  }
  ESP_LOGI(TAG, "Probe complete (%s)", identity_ok_ && routing_ok ? "read OK" : "partial; fallback polling");
}

void OumanComponent::finish_(Result result, float value, const char *reason) {
  const uint32_t now = millis();
  if (reason != nullptr) ESP_LOGW(TAG, "ID %u: %s", unsigned(current_id_()), reason);
  if (slot_ == IDENTITY || slot_ == ROUTING) {
    finish_probe_(result, now);
  } else {
    if (!pending_) scheduler_.mark_attempt(slot_, now);
    const bool reply = result == Result::VALID || result == Result::SENSOR_ERROR || result == Result::REJECTED;
    if (reply && link_.reply() && probe_.enabled()) {
      ESP_LOGI(TAG, "Controller communication recovered; scheduling probe and refresh");
      probe_.force();
      refresh_after_probe_ = true;
    } else if (result == Result::NONE && pending_) {
      link_.timeout(slot_, active_mask_());
    }
    ChannelState state = ChannelState::COMM_ERROR;
    if (result == Result::VALID) state = ChannelState::ACTIVE;
    else if (result == Result::SENSOR_ERROR) state = ChannelState::SENSOR_FAULT;
    else if (result == Result::REJECTED) state = ChannelState::REJECTED;
    set_state_(slot_, state);
    sensors_[slot_]->publish_state(value);
    slot_ = IDLE;
  }
  pending_ = false;
  parser_.reset();
  last_finished_ms_ = millis();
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
  if (slot_ < SENSOR_COUNT) scheduler_.mark_attempt(slot_, now);
  pending_ = true;
  write_array(request, sizeof(request));
}

}  // namespace ouman_eh203
}  // namespace esphome
