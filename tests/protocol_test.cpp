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
  // Captured factory-reset payloads and existing Manager decoders.
  uint8_t request[6]{};
  uint8_t targets[31]{};
  targets[14] = 30; targets[26] = 46;
  uint8_t setpoint[31]{};
  setpoint[1] = 2; setpoint[2] = 0x44;
  for (uint8_t id : {15, 16}) {
    assert(make_read_request(id, request) && request[1] == 0x81);
    p.begin(id);
    uint8_t frame[37]{2,6,33,0,id};
    const uint8_t *d = id == 15 ? targets : setpoint;
    for (size_t i = 0; i < 31; ++i) frame[5+i] = d[i];
    for (size_t i = 1; i < 36; ++i) frame[36] += frame[i];
    Result r = Result::NONE;
    for (auto b : frame) r = p.feed(b,v);
    assert(r == Result::VALID);
    if (id == 15) {
      assert(decode_control(11,p.data(),v) && v == 30);
      assert(decode_control(12,p.data(),v) && v == 46);
    } else {
      assert(decode_control(13,p.data(),v) && v == 58);
    }
    ++frame[36];
    for (auto b : frame) r = p.feed(b,v);
    assert(r == Result::INVALID);
  }
  // Reconstructed regression payload based on the observed +5 C shift.
  targets[14] = 27; targets[15] = 46; targets[25] = 5; targets[26] = 51;
  p.begin(15);
  uint8_t shifted[37]{2,6,33,0,15};
  for (size_t i = 0; i < 31; ++i) shifted[5+i] = targets[i];
  for (size_t i = 1; i < 36; ++i) shifted[36] += shifted[i];
  Result shifted_result = Result::NONE;
  for (auto b : shifted) shifted_result = p.feed(b,v);
  assert(shifted_result == Result::VALID);
  assert(decode_control(11,p.data(),v) && v == 27);
  assert(decode_control(12,p.data(),v) && v == 51);
  p.begin(51);
  assert(feed(p,{2,6,3,0,51,100,uint8_t(6+3+51+100)},v) == Result::VALID);
  assert(decode_control(14,p.data(),v) && v == 100);
  assert(feed(p,{2,6,3,0,51,101,uint8_t(6+3+51+101)},v) == Result::VALID);
  assert(!decode_control(14,p.data(),v));
  p.begin(45);
  assert(feed(p,{2,6,4,0,45,0xfe,0x08,uint8_t(6+4+45+0xfe + 8)},v) == Result::VALID);
  assert(decode_control(15,p.data(),v) && v == 1);
  assert(decode_control(16,p.data(),v) && v == 0);
  assert(feed(p,{2,6,4,0,45,0xfe,0x10,uint8_t(6+4+45+0xfe + 16)},v) == Result::VALID);
  assert(decode_control(15,p.data(),v) && v == 0);
  assert(decode_control(16,p.data(),v) && v == 1);
  for (size_t slot : {L1_VALVE_SLOT, L2_VALVE_SLOT}) {
    const uint8_t id = poll_id(slot);
    assert(id == (slot == L1_VALVE_SLOT ? 49 : 50));
    assert(make_read_request(id, request) && request[1] == 0x81);
    p.begin(id);
    for (uint8_t raw : {uint8_t(0), uint8_t(28), uint8_t(36), uint8_t(52), uint8_t(72), uint8_t(74), uint8_t(100), uint8_t(101), uint8_t(255)}) {
      assert(feed(p,{2,6,3,0,id,raw,uint8_t(6+3+id+raw)},v) == Result::VALID);
      assert(decode_control(slot,p.data(),v) == (raw <= 100));
      if (raw <= 100) assert(v == raw);
    }
  }
  assert(poll_id(11)==15 && poll_id(12)==15 && poll_id(16)==45);
  uint8_t bad_request[6]{};
  assert(!make_read_request(13, bad_request));
  assert(!make_read_request(255, bad_request));
  p.begin(20);
  assert(feed(p,{2,1,2,0,0xff,2},v)==Result::REJECTED);
}
