#include "ouman_eh203.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome {
namespace ouman_eh203 {

static const char *const TAG = "ouman_eh203";
static constexpr uint32_t RESPONSE_TIMEOUT_MS = 1500;

void OumanOutdoorSensor::dump_config() {
  ESP_LOGCONFIG(TAG, "Ouman EH-203 read-only outdoor temperature");
  LOG_SENSOR("  ", "Outdoor temperature", this);
  LOG_UPDATE_INTERVAL(this);
}

void OumanOutdoorSensor::fail_(const char *reason) {
  pending_ = false;
  parser_.reset();
  ESP_LOGW(TAG, "%s", reason);
  publish_state(NAN);
}

void OumanOutdoorSensor::update() {
  if (pending_) return;  // Never overlap transactions or retry immediately.
  if (available()) {
    ESP_LOGW(TAG, "RX not idle; skipping poll");
    publish_state(NAN);
    return;
  }
  parser_.reset();
  started_ms_ = millis();
  pending_ = true;
  write_array(READ_OUTDOOR, sizeof(READ_OUTDOOR));
}

void OumanOutdoorSensor::loop() {
  if (pending_ && uint32_t(millis() - started_ms_) >= RESPONSE_TIMEOUT_MS)
    fail_("Response timeout");
  // Bound work per loop; discard unsolicited/late data when idle.
  for (unsigned i = 0; i < 64 && available(); ++i) {
    uint8_t b;
    if (!read_byte(&b)) break;
    if (!pending_) continue;
    float value = 0;
    switch (parser_.feed(b, value)) {
      case Result::VALID:
        pending_ = false;
        publish_state(value);
        break;
      case Result::REJECTED:
        fail_("Read rejected");
        break;
      case Result::SENSOR_ERROR:
        fail_("Outdoor sensor disconnected");
        break;
      case Result::INVALID:
        ESP_LOGW(TAG, "Invalid frame discarded");
        break;
      case Result::NONE:
        break;
    }
  }
}

}  // namespace ouman_eh203
}  // namespace esphome
