#pragma once
#include "protocol.h"

namespace esphome {
namespace ouman_eh203 {

// Static storage; one attempt per interval, no catch-up bursts.
// Round-robin among due slots prevents a fast slot starving a slow slot.
class PollScheduler {
 public:
  void configure(size_t slot, uint32_t interval_ms) {
    if (slot < SENSOR_COUNT) {
      intervals_[slot] = interval_ms;
      attempted_[slot] = false;
    }
  }

  void set_interval(size_t slot, uint32_t interval_ms) {
    if (slot < SENSOR_COUNT) intervals_[slot] = interval_ms;
  }

  void force_due(size_t slot) {
    if (slot < SENSOR_COUNT) attempted_[slot] = false;
  }

  uint32_t interval(size_t slot) const {
    return slot < SENSOR_COUNT ? intervals_[slot] : 0;
  }

  bool due(size_t slot, uint32_t now) const {
    return slot < SENSOR_COUNT && intervals_[slot] != 0 &&
           (!attempted_[slot] || uint32_t(now - last_attempt_[slot]) >= intervals_[slot]);
  }

  size_t next_due(uint32_t now) const {
    for (size_t offset = 0; offset < SENSOR_COUNT; ++offset) {
      const size_t slot = (cursor_ + offset) % SENSOR_COUNT;
      if (due(slot, now)) return slot;
    }
    return SENSOR_COUNT;
  }

  void mark_attempt(size_t slot, uint32_t now) {
    if (slot >= SENSOR_COUNT || intervals_[slot] == 0) return;
    attempted_[slot] = true;
    last_attempt_[slot] = now;
    cursor_ = (slot + 1) % SENSOR_COUNT;
  }

 private:
  uint32_t intervals_[SENSOR_COUNT]{};
  uint32_t last_attempt_[SENSOR_COUNT]{};
  bool attempted_[SENSOR_COUNT]{};
  size_t cursor_{0};
};

}  // namespace ouman_eh203
}  // namespace esphome
