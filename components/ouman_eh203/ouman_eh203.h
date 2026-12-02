#pragma once
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "protocol.h"
#include "poll_scheduler.h"
#include "probe_policy.h"

namespace esphome {
namespace ouman_eh203 {

class OumanComponent : public Component, public uart::UARTDevice {
 public:
  void set_temperature_sensor(size_t index, sensor::Sensor *sensor, uint32_t interval_ms) {
    if (index < SENSOR_COUNT) {
      sensors_[index] = sensor;
      normal_intervals_[index] = sensor != nullptr ? interval_ms : 0;
      scheduler_.configure(index, normal_intervals_[index]);
    }
  }
  void set_probe_options(bool enabled, uint32_t interval_ms) { probe_.configure(enabled, interval_ms); }
  void setup() override;
  void loop() override;
  void dump_config() override;

 protected:
  sensor::Sensor *sensors_[SENSOR_COUNT]{};
  TemperatureParser parser_;
  PollScheduler scheduler_;
  uint32_t normal_intervals_[SENSOR_COUNT]{};
  ChannelState states_[SENSOR_COUNT]{};
  ProbeSchedule probe_;
  LinkTracker link_;
  bool identity_ok_{false};
  bool refresh_after_probe_{false};
  uint8_t firmware_{0};
  static constexpr size_t IDLE = SENSOR_COUNT;
  static constexpr size_t IDENTITY = SENSOR_COUNT + 1;
  static constexpr size_t ROUTING = SENSOR_COUNT + 2;
  size_t slot_{IDLE};
  uint32_t started_ms_{0};
  uint32_t waiting_since_{0};
  uint32_t last_rx_ms_{0};
  uint32_t last_finished_ms_{0};
  bool pending_{false};
  uint8_t current_id_() const;
  uint16_t active_mask_() const;
  void set_state_(size_t slot, ChannelState state);
  void finish_(Result result, float value, const char *reason);
  void finish_probe_(Result result, uint32_t now);
  void refresh_channels_();
};

}  // namespace ouman_eh203
}  // namespace esphome
