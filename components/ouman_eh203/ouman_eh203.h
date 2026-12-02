#pragma once
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "protocol.h"

namespace esphome {
namespace ouman_eh203 {

class OumanComponent : public PollingComponent, public uart::UARTDevice {
 public:
  void set_temperature_sensor(size_t index, sensor::Sensor *sensor) {
    if (index < SENSOR_COUNT) sensors_[index] = sensor;
  }
  void update() override;
  void loop() override;
  void dump_config() override;

 protected:
  sensor::Sensor *sensors_[SENSOR_COUNT]{};
  TemperatureParser parser_;
  size_t slot_{SENSOR_COUNT};
  uint32_t started_ms_{0};
  uint32_t waiting_since_{0};
  uint32_t last_rx_ms_{0};
  bool pending_{false};
  void next_(uint32_t now);
  void finish_(float value, const char *reason);
};

}  // namespace ouman_eh203
}  // namespace esphome
