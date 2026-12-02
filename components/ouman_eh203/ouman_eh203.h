#pragma once
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "protocol.h"
#include "poll_scheduler.h"

namespace esphome {
namespace ouman_eh203 {

class OumanComponent : public Component, public uart::UARTDevice {
 public:
  void set_temperature_sensor(size_t index, sensor::Sensor *sensor, uint32_t interval_ms) {
    if (index < SENSOR_COUNT) {
      sensors_[index] = sensor;
      scheduler_.configure(index, sensor != nullptr ? interval_ms : 0);
    }
  }
  void setup() override;
  void loop() override;
  void dump_config() override;

 protected:
  sensor::Sensor *sensors_[SENSOR_COUNT]{};
  TemperatureParser parser_;
  PollScheduler scheduler_;
  size_t slot_{SENSOR_COUNT};
  uint32_t started_ms_{0};
  uint32_t waiting_since_{0};
  uint32_t last_rx_ms_{0};
  uint32_t last_finished_ms_{0};
  bool pending_{false};
  void finish_(float value, const char *reason);
};

}  // namespace ouman_eh203
}  // namespace esphome
