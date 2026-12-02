#pragma once
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <cstdio>

namespace esphome {
namespace ouman_eh203 {

struct HeatingCurve {
  uint8_t count{0};
  bool provisional{false};
  int16_t x[5]{};
  uint8_t y[5]{};
};

inline int16_t signed_byte(uint8_t b) { return b < 128 ? b : int16_t(b) - 256; }

// Matches Manager's active points; outer X values are manual conventions.
inline bool decode_curve(const uint8_t *d, HeatingCurve &out, bool legacy = false) {
  out = HeatingCurve{};
  HeatingCurve c;
  if (legacy || d[0] == 1) {
    c.count = 3;
    c.provisional = legacy;
    c.x[0] = -20; c.x[1] = 0; c.x[2] = 20;
    for (size_t i = 0; i < 3; ++i) {
      c.y[i] = d[legacy ? i : 1 + 2*i];
      if (legacy && (c.y[i] < 5 || c.y[i] > 120)) return false;
    }
  } else if (d[0] == 0) {
    c.count = 5;
    c.x[0] = -20; c.x[4] = 20;
    for (size_t i = 1; i < 4; ++i) c.x[i] = signed_byte(d[5+i]);
    for (size_t i = 0; i < 5; ++i) c.y[i] = d[i+1];
  } else return false;
  for (size_t i = 1; i < c.count; ++i)
    if (c.x[i] <= c.x[i-1]) return false;
  out = c;
  return true;
}

inline float curve_temperature(const HeatingCurve &c, float outdoor) {
  if ((c.count != 3 && c.count != 5) || !std::isfinite(outdoor)) return NAN;
  if (outdoor <= c.x[0]) return c.y[0];
  for (size_t i = 1; i < c.count; ++i)
    if (outdoor <= c.x[i])
      return c.y[i-1] + (outdoor-c.x[i-1]) * (int(c.y[i])-int(c.y[i-1])) / (c.x[i]-c.x[i-1]);
  return c.y[c.count-1];
}

inline void curve_json(const HeatingCurve &c, char (&buf)[128]) {
  if (c.count != 3 && c.count != 5) {
    std::snprintf(buf, sizeof(buf), "{\"available\":false}");
  } else if (c.count == 3) {
    std::snprintf(buf,sizeof(buf),"{\"mode\":3,\"provisional\":%s,\"points\":[[%d,%u],[%d,%u],[%d,%u]]}",
      c.provisional ? "true" : "false", int(c.x[0]),unsigned(c.y[0]),int(c.x[1]),unsigned(c.y[1]),int(c.x[2]),unsigned(c.y[2]));
  } else {
    std::snprintf(buf,sizeof(buf),"{\"mode\":5,\"provisional\":false,\"points\":[[%d,%u],[%d,%u],[%d,%u],[%d,%u],[%d,%u]]}",
      int(c.x[0]),unsigned(c.y[0]),int(c.x[1]),unsigned(c.y[1]),int(c.x[2]),unsigned(c.y[2]),int(c.x[3]),unsigned(c.y[3]),int(c.x[4]),unsigned(c.y[4]));
  }
}

}  // namespace ouman_eh203
}  // namespace esphome
