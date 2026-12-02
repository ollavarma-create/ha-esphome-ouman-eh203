#pragma once
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "protocol.h"
#include "heating_curve.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "poll_scheduler.h"
#include "probe_policy.h"

namespace esphome {
namespace ouman_eh203 {

class OumanComponent : public Component, public uart::UARTDevice {
 public:
  void set_temperature_sensor(size_t index, sensor::Sensor *sensor, uint32_t interval_ms) {
    if (index < NUMERIC_COUNT) {
      sensors_[index] = sensor;
      normal_intervals_[index] = sensor != nullptr ? interval_ms : 0;
      scheduler_.configure(index, normal_intervals_[index]);
    }
  }
  void set_curve_entities(size_t index, text_sensor::TextSensor *text, sensor::Sensor *temperature, uint32_t interval_ms) {
    if (index >= 2) return;
    curve_text_[index] = text;
    curve_temp_[index] = temperature;
    const size_t slot = L1_CURVE_SLOT + index;
    normal_intervals_[slot] = (text != nullptr || temperature != nullptr) ? interval_ms : 0;
    scheduler_.configure(slot, normal_intervals_[slot]);
  }
  void set_probe_options(bool enabled, uint32_t interval_ms) { probe_.configure(enabled, interval_ms); }
  void set_diagnostic_probe(bool enabled) { diagnostic_probe_ = enabled; }
  void setup() override;
  void loop() override;
  void dump_config() override;

 protected:
  sensor::Sensor *sensors_[SENSOR_COUNT]{};
  text_sensor::TextSensor *curve_text_[2]{};
  sensor::Sensor *curve_temp_[2]{};
  HeatingCurve curves_[2]{};
  float outdoor_{NAN};
  bool legacy_curve_read_{false};
  TemperatureParser parser_;
  PollScheduler scheduler_;
  uint32_t normal_intervals_[SENSOR_COUNT]{};
  ChannelState states_[SENSOR_COUNT]{};
  ProbeSchedule probe_;
  LinkTracker link_;
  bool identity_ok_{false};
  bool refresh_after_probe_{false};
  uint8_t firmware_{0};
  bool diagnostic_probe_{false};
  bool probe_success_{false};
  size_t diagnostic_index_{0};
  enum class T6Phase : uint8_t { PRE, VALUE, POST };
  T6Phase t6_phase_{T6Phase::PRE};
  T6Route t6_before_{T6Route::UNKNOWN};
  Result t6_result_{Result::NONE};
  float t6_value_{0};
  enum class ValvePhase : uint8_t { PRE, VALUE, POST };
  ValvePhase valve_phase_{ValvePhase::PRE};
  ValveType valve_before_{ValveType::UNKNOWN};
  float valve_value_{0};
  static constexpr size_t IDLE = SENSOR_COUNT;
  static constexpr size_t IDENTITY = SENSOR_COUNT + 1;
  static constexpr size_t ROUTING = SENSOR_COUNT + 2;
  static constexpr size_t DIAGNOSTIC = SENSOR_COUNT + 3;
  static constexpr size_t L1_TYPE = SENSOR_COUNT + 4;
  static constexpr size_t L2_TYPE = SENSOR_COUNT + 5;
  size_t slot_{IDLE};
  uint32_t started_ms_{0};
  uint32_t waiting_since_{0};
  uint32_t last_rx_ms_{0};
  uint32_t last_finished_ms_{0};
  bool pending_{false};
  uint8_t current_id_() const;
  uint32_t active_mask_() const;
  void publish_slot_(size_t slot, Result result, float value);
  void set_state_(size_t slot, ChannelState state);
  void finish_(Result result, float value, const char *reason);
  void finish_probe_(Result result, uint32_t now);
  void refresh_channels_();
  void complete_probe_(uint32_t now);
  void apply_t6_route_(T6Route route);
  bool advance_t6_(Result &result, float &value, uint32_t now);
  void observe_reply_();
  void publish_curve_(size_t slot, Result result);
  void publish_curve_temperatures_();
  void continue_probe_(uint32_t now);
  void apply_valve_type_(size_t slot, ValveType type);
  bool advance_valve_(Result &result, float &value, uint32_t now);
};

}  // namespace ouman_eh203
}  // namespace esphome
