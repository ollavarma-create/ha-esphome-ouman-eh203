#include "../components/ouman_eh203/poll_scheduler.h"
#include <cassert>
#include <cstdint>
using namespace esphome::ouman_eh203;

static void attempt(PollScheduler &s, size_t expected, uint32_t now) {
  assert(s.next_due(now) == expected);
  s.mark_attempt(expected, now);
}

int main() {
  // All configured sensors due at startup, with independent periods.
  PollScheduler s;
  s.configure(0, 60000); s.configure(1, 15000);
  s.configure(2, 60000); s.configure(3, 10000);
  attempt(s, 0, 100); attempt(s, 1, 300);
  attempt(s, 2, 500); attempt(s, 3, 700);
  assert(s.next_due(10699) == SENSOR_COUNT);
  attempt(s, 3, 10700);
  attempt(s, 1, 15300);
  attempt(s, 3, 20700);
  assert(!s.due(0, 60099));
  assert(s.due(0, 60100));
  assert(!s.due(2, 60499));
  assert(s.due(2, 60500));

  // Legacy shared period, omitted slots, no startup delay per interval.
  PollScheduler legacy;
  legacy.configure(0, 15000); legacy.configure(3, 15000);
  attempt(legacy, 0, 0); attempt(legacy, 3, 200);
  assert(legacy.next_due(14999) == SENSOR_COUNT);
  attempt(legacy, 0, 15000);
  assert(legacy.next_due(15199) == SENSOR_COUNT);
  attempt(legacy, 3, 15200);
  assert(!legacy.due(1, 0xffffffffu));

  // Missed deadlines are coalesced; round-robin fairness even when overloaded.
  PollScheduler late;
  late.configure(0, 2000); late.configure(1, 2000);
  attempt(late, 0, 0); attempt(late, 1, 10000);
  attempt(late, 0, 20000); attempt(late, 1, 30000);
  assert(!late.due(1, 30001));
  assert(late.next_due(30001) == 0);
  late.mark_attempt(0, 30001);
  assert(late.next_due(30002) == SENSOR_COUNT);

  // millis() rollover and exact boundaries.
  PollScheduler wrap;
  wrap.configure(2, 2000);
  constexpr uint32_t start = 0xffffff00u;
  attempt(wrap, 2, start);
  assert(!wrap.due(2, uint32_t(start + 1999)));
  attempt(wrap, 2, uint32_t(start + 2000));
  assert(!wrap.due(2, uint32_t(start + 2001)));
  wrap.configure(2, 0);
  assert(wrap.next_due(50000) == SENSOR_COUNT);
  wrap.configure(2, 2000);
  attempt(wrap, 2, 50000);
}
