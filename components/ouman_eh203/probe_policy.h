#pragma once
#include "protocol.h"

namespace esphome {
namespace ouman_eh203 {

enum class ChannelState : uint8_t { UNKNOWN, ACTIVE, DISABLED, SENSOR_FAULT, REJECTED, COMM_ERROR };
enum class RoomRouting : uint8_t { UNKNOWN, ENABLED, DISABLED };

// Identity and validated routing structure are required; version is diagnostic.
// Routing semantics were bench-tested on 2.15; other firmware is provisional.
// The ID1 decoder matches the Manager's identity decoder.
inline uint8_t firmware_code(const uint8_t *data) {
  return data[4] == '2' && data[5] == '0' && data[6] == '3' ? data[8] : 0;
}
inline RoomRouting room_routing(uint8_t firmware, const uint8_t *data) {
  if (firmware == 0) return RoomRouting::UNKNOWN;
  if (data[3] == 0x0c) return RoomRouting::DISABLED;
  if (data[3] == 0x02) return RoomRouting::ENABLED;
  return RoomRouting::UNKNOWN;
}
enum class T6Route : uint8_t { UNKNOWN, NOT_TEMPERATURE, L2_ROOM, FREE_TEMPERATURE };

inline T6Route t6_route(uint8_t firmware, const uint8_t *data) {
  if (firmware == 0) return T6Route::UNKNOWN;
  // Only one independently observed physical input-6 temperature route.
  const bool room = data[8] == 5;
  const bool free = data[9] == 5;
  if (room == free) return T6Route::NOT_TEMPERATURE;
  for (size_t i = 0; i <= 16; ++i)
    if (i != 8 && i != 9 && data[i] == 5) return T6Route::NOT_TEMPERATURE;
  if (data[19] == 5) return T6Route::NOT_TEMPERATURE;
  return room ? T6Route::L2_ROOM : T6Route::FREE_TEMPERATURE;
}
inline bool t6_is_temperature(T6Route route) {
  return route == T6Route::L2_ROOM || route == T6Route::FREE_TEMPERATURE;
}
enum class ValveType : uint8_t { UNKNOWN, THREE_STATE, VOLTAGE_0_10, VOLTAGE_2_10 };
inline ValveType valve_type(uint8_t firmware, size_t slot, const uint8_t *data) {
  if (firmware == 0 || !valve_slot(slot)) return ValveType::UNKNOWN;
  const uint8_t raw = data[slot == L1_VALVE_SLOT ? 21 : 17];
  switch (raw) {
    case 0: return ValveType::THREE_STATE;
    case 1: return ValveType::VOLTAGE_0_10;
    case 2: return ValveType::VOLTAGE_2_10;
    default: return ValveType::UNKNOWN;
  }
}
inline bool voltage_mode(ValveType type) {
  return type == ValveType::VOLTAGE_0_10 || type == ValveType::VOLTAGE_2_10;
}
inline bool matching_voltage_modes(ValveType before, ValveType after) {
  return voltage_mode(before) && before == after;
}
inline uint32_t effective_interval(uint32_t normal, ChannelState state, bool adaptive) {
  if (!adaptive || normal == 0) return normal;
  if (state == ChannelState::DISABLED) return 0;
  uint32_t minimum = 0;
  if (state == ChannelState::SENSOR_FAULT) minimum = 120000;
  if (state == ChannelState::REJECTED) minimum = 600000;
  return normal > minimum ? normal : minimum;
}

class ProbeSchedule {
 public:
  void configure(bool enabled, uint32_t interval) { enabled_ = enabled; interval_ = interval; }
  bool enabled() const { return enabled_; }
  uint32_t interval() const { return interval_; }
  bool due(uint32_t now) const {
    return enabled_ && (forced_ || !completed_ ||
      uint32_t(now - last_ms_) >= (success_ || interval_ < 60000 ? interval_ : 60000));
  }
  void force() { forced_ = true; }
  void complete(uint32_t now, bool success) {
    completed_ = true; forced_ = false; success_ = success; last_ms_ = now;
  }
 private:
  bool enabled_{true}, forced_{false}, completed_{false}, success_{false};
  uint32_t interval_{86400000}, last_ms_{0};
};

// A link outage is inferred only after every currently polled channel
// has timed out since the last valid wire reply; a rejection or sensor
// sentinel is still evidence of a responding controller.
class LinkTracker {
 public:
  void timeout(size_t slot, uint32_t active_mask) {
    if (slot >= SENSOR_COUNT) return;
    failed_ |= uint32_t(1u << slot);
    if (active_mask != 0 && (failed_ & active_mask) == active_mask) offline_ = true;
  }
  bool reply() {
    bool recovered = offline_;
    failed_ = 0; offline_ = false;
    return recovered;
  }
 private:
  uint32_t failed_{0};
  bool offline_{false};
};

}  // namespace ouman_eh203
}  // namespace esphome
