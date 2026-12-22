#pragma once
#include "Clock.h"

namespace nixie {
// Each 2 ms PWM period contains 16 slots. Both banks are complete BCD images.
struct Scan {
  uint8_t from[3], to[3];
  uint8_t split, on, dots;
};

inline uint8_t duty(uint8_t level) {
  const uint8_t slots[] = {0,4,7,10,13,16};
  return level <= 5 ? slots[level] : 16;
}

struct Settings {
  uint8_t day = 5;
  uint8_t effect = 2;  // 0 direct, 1 fade out/in, 2 crossfade
  uint8_t roll = 1;
  uint8_t night = 1;
  uint8_t startHour = 23, startMinute = 0, endHour = 7, endMinute = 0;
  uint8_t dim = 1;
  uint8_t dots = 1;    // 0 off, 1 blink, 2 steady, 3 breathe
  bool valid() const;
  bool inNight(Triple now) const;
  uint8_t field(uint8_t index) const;
  void increment(uint8_t index);
};

class Display {
  Settings edit;
  uint32_t lastAction = 0, wakeStart = 0, heldSince = 0;
  bool awake = false, holding = false, changed = false;
  uint8_t page = 0;
public:
  Settings settings;
  // Route only time-screen gestures. Existing date/time editing stays independent.
  Key route(const Clock &clock, Key key, bool plusDown, uint32_t now);
  bool persist(uint32_t now);
  Scan scan(const Clock &clock, uint32_t now) const;
  bool menu() const { return page != 0; }
};
}
