#pragma once
#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "protocol.h"

namespace esphome {
namespace ouman_eh203 {

class OumanOutdoorSensor : public sensor::Sensor, public PollingComponent, public uart::UARTDevice {
 public:
  void update() override;
  void loop() override;
  void dump_config() override;

 protected:
  OutdoorParser parser_;
  uint32_t started_ms_{0};
  bool pending_{false};
  void fail_(const char *reason);
};

}  // namespace ouman_eh203
}  // namespace esphome
