#include "../components/ouman_eh203/probe_policy.h"
#include "../components/ouman_eh203/poll_scheduler.h"
#include <cassert>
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
  assert(room_routing(216,p.data()) == RoomRouting::UNKNOWN);
  assert(room_routing(143,p.data()) == RoomRouting::UNKNOWN);
  routing[3] = 0x0b;
  assert(room_routing(215,routing) == RoomRouting::UNKNOWN);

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
  PollScheduler scheduler;
  scheduler.configure(2,60000); scheduler.mark_attempt(2,100);
  scheduler.set_interval(2,120000);
  assert(!scheduler.due(2,60100)); assert(scheduler.due(2,120100));
  scheduler.set_interval(2,0); assert(!scheduler.due(2,999999));
  scheduler.set_interval(2,60000); scheduler.force_due(2); assert(scheduler.due(2,101));
}
