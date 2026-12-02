#include "../components/ouman_eh203/protocol.h"
#include <cassert>
#include <cmath>
#include <initializer_list>
using namespace esphome::ouman_eh203;

static Result feed(TemperatureParser &p, std::initializer_list<uint8_t> bytes, float &v) {
  Result result = Result::NONE;
  for (auto b : bytes) result = p.feed(b, v);
  return result;
}

int main() {
  TemperatureParser p;
  float v = 999;
  // All 14 captures, represented by 9 distinct headers.
  for (uint8_t h : {0x0a,0x12,0x1a,0x22,0x2a,0x32,0x3a,0x2e,0x06}) {
    assert(feed(p,{0x02,h,0x04,0,0x12,0xfe,0x66,uint8_t(h+0x7a)},v)==Result::VALID);
    assert(std::fabs(v+4.10f)<0.001f);
  }
  assert(feed(p,{0x02,0x81,0x02,0x80,0x12,0x95},v)==Result::INVALID);
  assert(feed(p,{0x02,0x81,0x02,0,0x12,0x95},v)==Result::INVALID);
  assert(feed(p,{0x02,0x01,0x02,0,0xff,0x02},v)==Result::REJECTED);
  assert(feed(p,{0x02,0x02,0x04,0,0x12,0x86,0x5a,0xf8},v)==Result::SENSOR_ERROR);
  assert(feed(p,{0x02,0x02,0x04,0,0x12,0x09,0xc4,0xe5},v)==Result::VALID);
  assert(std::fabs(v-25.0f)<0.001f);
  assert(feed(p,{0x02,0x02,0x04,0,0x13,0x09,0xc4,0xe6},v)==Result::INVALID);
  assert(feed(p,{0x02,0x02,0x04,0,0x12,0x09,0xc4,0xe4},v)==Result::INVALID);
  assert(feed(p,{0x99,0x02,0x02,0x04},v)==Result::NONE);
  assert(feed(p,{0,0x12,0xfe,0x66,0x7c},v)==Result::VALID);
  assert(feed(p,{0x02,0x02,0xff},v)==Result::INVALID);
  assert(feed(p,{0x02,0x02},v)==Result::NONE);
  p.reset();
  assert(feed(p,{0x02,0x02,0x04,0,0x12,0xfe,0x66,0x7c},v)==Result::VALID);
  // Other supported IDs and cross-transaction response rejection.
  for (auto id : TEMPERATURE_IDS) {
    uint8_t request[6]{};
    assert(make_read_request(id, request));
    assert(request[0] == 2 && request[1] == 0x81 && request[2] == 2);
    assert(request[3] == 0 && request[4] == id && request[5] == uint8_t(0x83 + id));
    p.begin(id);
    assert(feed(p,{2,6,4,0,id,0x09,0xc4,uint8_t(6+4+id+9+0xc4)},v)==Result::VALID);
    assert(std::fabs(v-25.0f)<0.001f);
    assert(feed(p,{2,6,4,0,id,0x86,0x5a,uint8_t(6+4+id+0x86+0x5a)},v)==Result::SENSOR_ERROR);
    assert(feed(p,{2,6,4,0,0x12,0xfe,0x66,0x80},v)==(id==18?Result::VALID:Result::INVALID));
  }
  uint8_t bad_request[6]{};
  assert(!make_read_request(13, bad_request));
  assert(!make_read_request(255, bad_request));
  p.begin(20);
  assert(feed(p,{2,1,2,0,0xff,2},v)==Result::REJECTED);
}
