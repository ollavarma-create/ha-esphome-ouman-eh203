#include "ouman_eh203.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome {
namespace ouman_eh203 {

static const char *const TAG = "ouman_eh203";
static constexpr uint32_t RESPONSE_TIMEOUT_MS = 1500;
static constexpr uint32_t QUIET_MS = 150;

void OumanComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "Ouman EH-203 read-only temperatures");
  for (size_t i = 0; i < SENSOR_COUNT; ++i) {
    if (sensors_[i] != nullptr) {
      ESP_LOGCONFIG(TAG, "  Parameter ID %u", static_cast<unsigned>(TEMPERATURE_IDS[i]));
      LOG_SENSOR("    ", "Temperature", sensors_[i]);
    }
  }
  LOG_UPDATE_INTERVAL(this);
}

void OumanComponent::next_(uint32_t now) {
  while (slot_ < SENSOR_COUNT && sensors_[slot_] == nullptr) ++slot_;
  waiting_since_ = now;
  pending_ = false;
  parser_.reset();
}

void OumanComponent::finish_(float value, const char *reason) {
  if (reason != nullptr)
    ESP_LOGW(TAG, "ID %u: %s", static_cast<unsigned>(TEMPERATURE_IDS[slot_]), reason);
  sensors_[slot_]->publish_state(value);
  ++slot_;
  next_(millis());
}

void OumanComponent::update() {
  if (slot_ < SENSOR_COUNT) return;  // Never overlap poll cycles.
  slot_ = 0;
  next_(millis());
}

void OumanComponent::loop() {
  uint32_t now = millis();
  if (pending_ && uint32_t(now - started_ms_) >= RESPONSE_TIMEOUT_MS)
    finish_(NAN, "Response timeout");

  // Bounded work; only the active request may accept a reply.
  for (unsigned i = 0; i < 64 && available(); ++i) {
    uint8_t b;
    if (!read_byte(&b)) break;
    last_rx_ms_ = millis();
    if (!pending_) continue;
    float value = 0;
    switch (parser_.feed(b, value)) {
      case Result::VALID:
        finish_(value, nullptr);
        break;
      case Result::REJECTED:
        finish_(NAN, "Read rejected");
        break;
      case Result::SENSOR_ERROR:
        finish_(NAN, "Sensor disconnected");
        break;
      case Result::INVALID:
        ESP_LOGW(TAG, "Invalid frame discarded");
        break;
      case Result::NONE:
        break;
    }
  }

  if (pending_ || slot_ >= SENSOR_COUNT) return;
  now = millis();
  // Quiet guard between requests also drains delayed/unsolicited bytes.
  // The protocol has no transaction identifier; an arbitrarily late same-ID
  // reply cannot be distinguished from a fresh one.
  if (available() || uint32_t(now - last_rx_ms_) < QUIET_MS) {
    if (uint32_t(now - waiting_since_) >= RESPONSE_TIMEOUT_MS)
      finish_(NAN, "RX not idle; skipping read");
    return;
  }
  if (uint32_t(now - waiting_since_) < QUIET_MS) return;
  uint8_t request[6];
  if (!make_read_request(TEMPERATURE_IDS[slot_], request)) {
    finish_(NAN, "Unsupported ID");
    return;
  }
  parser_.begin(TEMPERATURE_IDS[slot_]);
  started_ms_ = now;
  pending_ = true;
  write_array(request, sizeof(request));
}

}  // namespace ouman_eh203
}  // namespace esphome
