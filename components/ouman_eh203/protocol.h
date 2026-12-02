#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome {
namespace ouman_eh203 {

// Initial scope: only ID 18, outdoor temperature. No write operation.
static constexpr uint8_t READ_OUTDOOR[] = {0x02, 0x81, 0x02, 0x00, 0x12, 0x95};
enum class Result : uint8_t { NONE, INVALID, REJECTED, SENSOR_ERROR, VALID };

class OutdoorParser {
 public:
  void reset() { size_ = 0; }
  Result feed(uint8_t byte, float &temperature) {
    if (size_ == 0 && byte != 0x02) return Result::NONE;
    frame_[size_++] = byte;
    if (size_ < 3) return Result::NONE;
    // Only the two documented reply sizes for this transaction are supported.
    if (frame_[2] != 2 && frame_[2] != 4) {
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
    if (total != 8 || frame_[4] != 0x12) return Result::INVALID;
    // Header flags are deliberately not interpreted.
    const uint16_t raw = (uint16_t(frame_[5]) << 8) | frame_[6];
    if (raw == 0x865a) return Result::SENSOR_ERROR;
    const int32_t signed_raw = raw >= 0x8000 ? int32_t(raw) - 65536 : raw;
    temperature = signed_raw / 100.0f;
    return Result::VALID;
  }

 private:
  uint8_t frame_[8]{};
  size_t size_{0};
};

}  // namespace ouman_eh203
}  // namespace esphome
