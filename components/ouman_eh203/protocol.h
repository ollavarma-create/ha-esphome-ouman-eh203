#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome {
namespace ouman_eh203 {

static constexpr uint8_t TEMPERATURE_IDS[] = {18, 20, 21, 24, 23, 25, 26, 33, 27, 34, 41};
static constexpr size_t TEMPERATURE_COUNT = sizeof(TEMPERATURE_IDS) / sizeof(TEMPERATURE_IDS[0]);
// Slots append to the existing public YAML order. Duplicate block IDs
// are intentional: independent entities may use different intervals.
static constexpr uint8_t CONTROL_IDS[] = {15, 15, 16, 51, 45, 45, 49, 50};
static constexpr size_t NUMERIC_COUNT = TEMPERATURE_COUNT + sizeof(CONTROL_IDS) / sizeof(CONTROL_IDS[0]);
static constexpr size_t L1_CURVE_SLOT = NUMERIC_COUNT;
static constexpr size_t L2_CURVE_SLOT = NUMERIC_COUNT + 1;
static constexpr size_t SENSOR_COUNT = NUMERIC_COUNT + 2;
inline bool curve_slot(size_t slot) { return slot == L1_CURVE_SLOT || slot == L2_CURVE_SLOT; }
inline bool curve_id(uint8_t id) { return id == 65 || id == 66; }
inline uint8_t legacy_curve_id(size_t slot) { return slot == L1_CURVE_SLOT ? 12 : 14; }
static_assert(SENSOR_COUNT <= 32, "Link tracking mask capacity exceeded");
static constexpr size_t L1_VALVE_SLOT = TEMPERATURE_COUNT + 6;
static constexpr size_t L2_VALVE_SLOT = TEMPERATURE_COUNT + 7;
inline bool valve_slot(size_t slot) { return slot == L1_VALVE_SLOT || slot == L2_VALVE_SLOT; }
inline uint8_t valve_config_id(size_t slot) { return slot == L1_VALVE_SLOT ? 12 : 14; }
inline bool configuration_id(uint8_t id) { return id == 12 || id == 14; }
inline uint8_t poll_id(size_t slot) {
  if (curve_slot(slot)) return slot == L1_CURVE_SLOT ? 65 : 66;
  return slot < TEMPERATURE_COUNT ? TEMPERATURE_IDS[slot] : CONTROL_IDS[slot - TEMPERATURE_COUNT];
}
inline bool control_id(uint8_t id) {
  for (auto known : CONTROL_IDS) if (known == id) return true;
  return false;
}
inline bool decode_control(size_t slot, const uint8_t *d, float &value) {
  switch (slot - TEMPERATURE_COUNT) {
    case 0: value = d[14]; return true;  // L1 calculated target
    case 1: value = d[26]; return true;  // L2 corrected target (LCD Yhteisvaikutus), bench confirmed
    case 2: value = (uint16_t(d[1]) << 8 | d[2]) / 10.0f; return true;
    case 3: case 6: case 7:
      if (d[0] > 100) return false;
      value = d[0]; return true;
    case 4: value = (d[1] & 8) ? 1.0f : 0.0f; return true;
    case 5: value = (d[1] & 16) ? 1.0f : 0.0f; return true;
    default: return false;
  }
}

static constexpr size_t T6_SLOT = 8;
static_assert(TEMPERATURE_IDS[T6_SLOT] == 27, "T6 slot mismatch");
static constexpr uint8_t DIAGNOSTIC_IDS[] = {19, 22, 28, 29, 30, 31, 32, 49, 50};
static constexpr size_t DIAGNOSTIC_COUNT = sizeof(DIAGNOSTIC_IDS) / sizeof(DIAGNOSTIC_IDS[0]);

inline bool single_byte_payload(uint8_t id) { return id == 49 || id == 50 || id == 51; }

inline bool diagnostic_id(uint8_t id) {
  for (auto known : DIAGNOSTIC_IDS) if (known == id) return true;
  return false;
}

// No arbitrary IDs or writes exposed.
inline bool make_read_request(uint8_t id, uint8_t (&frame)[6]) {
  bool allowed = id == 1 || id == 17 || configuration_id(id) || curve_id(id) || diagnostic_id(id) || control_id(id);
  for (auto known : TEMPERATURE_IDS) if (known == id) allowed = true;
  if (!allowed) return false;
  frame[0] = 0x02;
  frame[1] = 0x81;
  frame[2] = 0x02;
  frame[3] = 0;
  frame[4] = id;
  frame[5] = uint8_t(0x83 + id);
  return true;
}

enum class Result : uint8_t { NONE, INVALID, REJECTED, SENSOR_ERROR, VALID };

class TemperatureParser {
 public:
  void reset() { size_ = 0; }
  void begin(uint8_t id) { reset(); id_ = id; }
  const uint8_t *data() const { return frame_ + 5; }
  Result feed(uint8_t byte, float &temperature) {
    if (size_ == 0 && byte != 0x02) return Result::NONE;
    frame_[size_++] = byte;
    if (size_ < 3) return Result::NONE;
    const uint8_t expected = (id_ == 1 || id_ == 17 || id_ == 15 || id_ == 16 || configuration_id(id_) || curve_id(id_)) ? 33 : (single_byte_payload(id_) ? 3 : 4);
    if (frame_[2] != 2 && frame_[2] != expected) {
      reset();
      if (byte == 0x02) frame_[size_++] = byte;
      return Result::INVALID;
    }
    const size_t total = frame_[2] + 4;
    if (size_ < total) return Result::NONE;
    reset();
    uint8_t sum = 0;
    for (size_t i = 1; i < total - 1; ++i) sum += frame_[i];
    if (sum != frame_[total - 1] || frame_[3] != 0) return Result::INVALID;
    if (total == 6 && frame_[4] == 0xff) return Result::REJECTED;
    if (total != size_t(expected + 4) || frame_[4] != id_) return Result::INVALID;
    if (id_ == 1 || id_ == 17 || configuration_id(id_) || curve_id(id_) || diagnostic_id(id_) || control_id(id_)) return Result::VALID;
    const uint16_t raw = (uint16_t(frame_[5]) << 8) | frame_[6];
    if (raw == 0x865a) return Result::SENSOR_ERROR;
    const int32_t signed_raw = raw >= 0x8000 ? int32_t(raw) - 65536 : raw;
    temperature = signed_raw / 100.0f;
    return Result::VALID;
  }

 private:
  uint8_t frame_[37]{};
  size_t size_{0};
  uint8_t id_{18};
};

}  // namespace ouman_eh203
}  // namespace esphome
