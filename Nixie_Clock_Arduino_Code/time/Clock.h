#pragma once
#include <stdint.h>

namespace nixie {

// HH MM SS or YY MM DD. RTC dates are restricted to 2000–2099.
struct Triple {
  uint8_t a, b, c;
  bool operator==(Triple x) const { return a == x.a && b == x.b && c == x.c; }
};
struct Reading {
  Triple time, date;
  bool stopped;
};

constexpr uint8_t Blank = 15;
struct Frame {
  uint8_t digits[6] = {Blank, Blank, Blank, Blank, Blank, Blank};
  bool dots = true;
  void set(Triple v);
  Triple value() const;
  // The left tube is wired to the low nibble on all three ports.
  uint8_t port(uint8_t pair) const {
    return digits[2*pair] | (digits[2*pair+1] << 4);
  }
};

bool validTime(Triple v);
bool validDate(Triple v);
uint8_t weekday(Triple date);
bool decodeRtc(const uint8_t *data, Reading &result);
uint8_t bcd(uint8_t number);
Frame temperature(int16_t raw16);
Frame midnight(uint16_t elapsedMs);

enum class Key : uint8_t { None, Set, Plus, Change };
enum class Mode : uint8_t { Time, Date, Temperature, ChooseTime, ChooseDate, EditTime, EditDate };
enum class Action : uint8_t { None, Measure, WriteTime, WriteDate };

class Button {
  bool raw = false, stable = false;
  uint32_t changedAt = 0;
public:
  bool down() const { return stable; }
  bool pressed(bool high, uint32_t now);
};

class Clock {
  Reading rtc = {{0,0,0}, {0,1,1}, false};
  Mode mode = Mode::Time;
  uint32_t lastRead = 0, secondStart = 0, activity = 0;
  bool haveRtc = false, roll = false, failed = false;
  uint8_t cursor = 0;
  Frame edit, temp;
  Triple prior = {0,0,0};
  bool fade = false;
  void enter(Mode next, uint32_t now);
public:
  void update(Reading reading, uint32_t now);
  void tick(uint32_t now);
  Action handle(Key key, uint32_t now);
  void saved(bool success, uint32_t now);
  Triple pending() const { return edit.value(); }
  bool measuring() const { return mode == Mode::Temperature; }
  void measured(int16_t raw16) { temp = temperature(raw16); }
  bool normal() const { return mode == Mode::Time; }
  bool trusted() const { return haveRtc && !rtc.stopped; }
  Triple time() const { return rtc.time; }
  Triple previous() const { return prior; }
  uint32_t phase(uint32_t now) const { return now-secondStart; }
  bool canFade(bool rolling) const { return fade && !(rolling && roll); }
  Frame render(uint32_t now, bool rolling=true) const;
};
}
