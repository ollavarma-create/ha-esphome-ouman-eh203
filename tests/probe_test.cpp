#include "../components/ouman_eh203/probe_policy.h"
#include "../components/ouman_eh203/poll_scheduler.h"
#include <cassert>
#include <cmath>
#include <initializer_list>
using namespace esphome::ouman_eh203;

static Result block(TemperatureParser &p, uint8_t id, const uint8_t (&data)[31], bool corrupt = false) {
  uint8_t frame[37]{2, 0x12, 33, 0, id};
  for (size_t i = 0; i < 31; ++i) frame[5+i] = data[i];
  for (size_t i = 1; i < 36; ++i) frame[36] += frame[i];
  if (corrupt) ++frame[36];
  float v = 999;
  Result result = Result::NONE;
  for (auto b : frame) result = p.feed(b, v);
  return result;
}

int main() {
  uint8_t request[6]{};
  assert(make_read_request(1, request) && request[1] == 0x81 && request[5] == 0x84);
  assert(make_read_request(17, request) && request[5] == 0x94);
  assert(!make_read_request(42, request));
  TemperatureParser p;
  uint8_t identity[31]{0,0,0,0,'2','0','3',0,215};
  p.begin(1);
  assert(block(p,1,identity) == Result::VALID);
  assert(firmware_code(p.data()) == 215);
  assert(block(p,1,identity,true) == Result::INVALID);
  assert(block(p,17,identity) == Result::INVALID);
  identity[4] = 'X';
  assert(firmware_code(identity) == 0);
  uint8_t routing[31]{0,0,1,2};
  p.begin(17);
  assert(block(p,17,routing) == Result::VALID);
  assert(room_routing(215,p.data()) == RoomRouting::ENABLED);
  routing[3] = 0x0c;
  assert(block(p,17,routing) == Result::VALID);
  assert(room_routing(215,p.data()) == RoomRouting::DISABLED);
  assert(room_routing(216,p.data()) == RoomRouting::DISABLED);
  assert(room_routing(143,p.data()) == RoomRouting::DISABLED);
  assert(room_routing(146,p.data()) == RoomRouting::DISABLED);
  assert(room_routing(0,p.data()) == RoomRouting::UNKNOWN);
  routing[3] = 0x0b;
  assert(room_routing(215,routing) == RoomRouting::UNKNOWN);

  for (size_t slot : {L1_VALVE_SLOT, L2_VALVE_SLOT}) {
    const uint8_t id = valve_config_id(slot);
    assert(id == (slot == L1_VALVE_SLOT ? 12 : 14));
    assert(make_read_request(id,request) && request[1] == 0x81);
    uint8_t config[31]{};
    const size_t offset = slot == L1_VALVE_SLOT ? 21 : 17;
    config[slot == L1_VALVE_SLOT ? 17 : 21] = 2;
    p.begin(id);
    assert(block(p,id,config) == Result::VALID);
    assert(valve_type(215,slot,p.data()) == ValveType::THREE_STATE);
    config[offset] = 1;
    assert(block(p,id,config) == Result::VALID);
    assert(valve_type(215,slot,p.data()) == ValveType::VOLTAGE_0_10);
    assert(valve_type(143,slot,p.data()) == ValveType::VOLTAGE_0_10);
    config[offset] = 2;
    assert(block(p,id,config) == Result::VALID);
    assert(valve_type(215,slot,p.data()) == ValveType::VOLTAGE_2_10);
    assert(valve_type(0,slot,p.data()) == ValveType::UNKNOWN);
    config[offset] = 255;
    assert(block(p,id,config) == Result::VALID);
    assert(valve_type(215,slot,p.data()) == ValveType::UNKNOWN);
    assert(block(p,id,config,true) == Result::INVALID);
    assert(block(p,id == 12 ? 14 : 12,config) == Result::INVALID);
  }
  assert(matching_voltage_modes(ValveType::VOLTAGE_0_10,ValveType::VOLTAGE_0_10));
  assert(matching_voltage_modes(ValveType::VOLTAGE_2_10,ValveType::VOLTAGE_2_10));
  assert(!matching_voltage_modes(ValveType::VOLTAGE_0_10,ValveType::VOLTAGE_2_10));
  assert(!matching_voltage_modes(ValveType::VOLTAGE_2_10,ValveType::THREE_STATE));
  assert(!matching_voltage_modes(ValveType::THREE_STATE,ValveType::THREE_STATE));
  assert(!matching_voltage_modes(ValveType::UNKNOWN,ValveType::UNKNOWN));
  uint8_t t6[31]{};
  t6[8] = 5;
  assert(t6_route(215,t6) == T6Route::L2_ROOM);
  assert(t6_route(216,t6) == T6Route::L2_ROOM);
  assert(t6_route(143,t6) == T6Route::L2_ROOM);
  assert(t6_route(146,t6) == T6Route::L2_ROOM);
  assert(t6_route(0,t6) == T6Route::UNKNOWN);
  t6[8] = 0x0c; t6[9] = 5;
  assert(t6_route(215,t6) == T6Route::FREE_TEMPERATURE);
  assert(t6_route(143,t6) == T6Route::FREE_TEMPERATURE);
  t6[19] = 5;
  assert(!t6_is_temperature(t6_route(215,t6)));
  assert(!t6_is_temperature(t6_route(143,t6)));
  t6[19] = 0x0c; t6[11] = 5;
  assert(!t6_is_temperature(t6_route(215,t6)));
  t6[11] = 0x0c; t6[12] = 5;
  assert(!t6_is_temperature(t6_route(215,t6)));
  t6[12] = 0x0c; t6[8] = 5;
  assert(!t6_is_temperature(t6_route(215,t6)));
  t6[8] = 0x0c; t6[9] = 0x0c; t6[8] = 0x0b;
  assert(!t6_is_temperature(t6_route(215,t6)));
  assert(make_read_request(27,request) && request[1] == 0x81);
  for (auto id : DIAGNOSTIC_IDS) {
    assert(make_read_request(id,request) && request[1] == 0x81);
    p.begin(id);
    float v = 999;
    if (single_byte_payload(id)) {
      // Raw command candidates: do not assume percentage or temperature.
      for (uint8_t raw : {uint8_t(0), uint8_t(50), uint8_t(100), uint8_t(255)}) {
        uint8_t frame[]{2,6,3,0,id,raw,uint8_t(6+3+id+raw)};
        Result res = Result::NONE;
        for (auto b : frame) res = p.feed(b,v);
        assert(res == Result::VALID && v == 999 && p.data()[0] == raw);
      }
      uint8_t wrong_length[]{2,6,4,0,id,0,50,uint8_t(6+4+id+50)};
      assert(p.feed(wrong_length[0],v) == Result::NONE);
      assert(p.feed(wrong_length[1],v) == Result::NONE);
      assert(p.feed(wrong_length[2],v) == Result::INVALID);
      p.reset();
      continue;
    }
    uint8_t raw[]{2,6,4,0,id,0x86,0x5a,uint8_t(6+4+id+0x86+0x5a)};
    Result res = Result::NONE;
    for (auto b : raw) res = p.feed(b,v);
    assert(res == Result::VALID && v == 999 && p.data()[0] == 0x86 && p.data()[1] == 0x5a);
  }
  // Independent bench perturbations: T10 = 10.30 C, T11 = 25.20 C.
  assert(TEMPERATURE_IDS[9] == 34 && TEMPERATURE_IDS[10] == 41);
  assert(!diagnostic_id(34) && !diagnostic_id(41));
  for (size_t slot = 9; slot <= 10; ++slot) {
    const uint8_t id = TEMPERATURE_IDS[slot];
    const uint8_t hi = slot == 9 ? 0x04 : 0x09;
    const uint8_t lo = slot == 9 ? 0x06 : 0xd8;
    assert(make_read_request(id,request) && request[1] == 0x81);
    p.begin(id);
    float v = 999;
    uint8_t frame[]{2,6,4,0,id,hi,lo,uint8_t(6+4+id+hi+lo)};
    Result res = Result::NONE;
    for (auto b : frame) res = p.feed(b,v);
    assert(res == Result::VALID && std::fabs(v-(slot == 9 ? 10.30f : 25.20f)) < 0.001f);
    uint8_t missing[]{2,6,4,0,id,0x86,0x5a,uint8_t(6+4+id+0x86+0x5a)};
    for (auto b : missing) res = p.feed(b,v);
    assert(res == Result::SENSOR_ERROR);
  }
  assert(effective_interval(60000,ChannelState::DISABLED,true) == 0);
  assert(effective_interval(60000,ChannelState::DISABLED,false) == 60000);
  assert(effective_interval(60000,ChannelState::SENSOR_FAULT,true) == 120000);
  assert(effective_interval(300000,ChannelState::SENSOR_FAULT,true) == 300000);
  assert(effective_interval(15000,ChannelState::REJECTED,true) == 600000);
  assert(effective_interval(15000,ChannelState::COMM_ERROR,true) == 15000);
  assert(effective_interval(0,ChannelState::SENSOR_FAULT,true) == 0);

  ProbeSchedule s;
  assert(s.due(0));
  s.complete(100,true);
  assert(!s.due(86400099));
  assert(s.due(86400100));
  s.complete(1000,false);
  assert(!s.due(60999));
  assert(s.due(61000));
  s.complete(0xffffff00u,true);
  assert(!s.due(uint32_t(0xffffff00u+86399999u)));
  assert(s.due(uint32_t(0xffffff00u+86400000u)));
  s.complete(42,true); s.force(); assert(s.due(43));
  s.configure(false,86400000); assert(!s.due(44));

  LinkTracker link;
  link.timeout(0, 0x0f); assert(!link.reply());
  link.timeout(0, 0x0b); link.timeout(1, 0x0b); link.timeout(3, 0x0b);
  assert(link.reply()); assert(!link.reply());
  // Full eight-channel outage must include upper slots; omitted channels do not count.
  for (size_t i = 0; i < 7; ++i) link.timeout(i, 0xff);
  assert(!link.reply());
  for (size_t i = 0; i < 8; ++i) link.timeout(i, 0xff);
  assert(link.reply());
  link.timeout(7, 0x80);
  assert(link.reply());
  for (size_t i = 0; i < 8; ++i) link.timeout(i, 0x1ff);
  assert(!link.reply());
  for (size_t i = 0; i < 9; ++i) link.timeout(i, 0x1ff);
  assert(link.reply());
  for (size_t i = 0; i < 10; ++i) link.timeout(i, 0x7ff);
  assert(!link.reply());
  for (size_t i = 0; i < 11; ++i) link.timeout(i, 0x7ff);
  assert(link.reply());
  // The new upper slot crosses the previous 16-bit mask boundary.
  for (size_t i = 0; i < 16; ++i) link.timeout(i, 0x1ffffu);
  assert(!link.reply());
  for (size_t i = 0; i < 17; ++i) link.timeout(i, 0x1ffffu);
  assert(link.reply());
  link.timeout(16, 0x10000u); assert(link.reply());
  for (size_t i = 0; i < SENSOR_COUNT; ++i) link.timeout(i, (uint32_t(1) << SENSOR_COUNT) - 1);
  assert(link.reply());
  PollScheduler scheduler;
  scheduler.configure(2,60000); scheduler.mark_attempt(2,100);
  scheduler.set_interval(2,120000);
  assert(!scheduler.due(2,60100)); assert(scheduler.due(2,120100));
  scheduler.set_interval(2,0); assert(!scheduler.due(2,999999));
  scheduler.set_interval(2,60000); scheduler.force_due(2); assert(scheduler.due(2,101));
}
