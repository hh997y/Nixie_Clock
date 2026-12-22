#include "Clock.h"

namespace nixie {
namespace {
uint8_t pairValue(uint8_t a, uint8_t b) { return 10*a + b; }
uint8_t days(uint8_t year, uint8_t month) {
  if (month == 2) return year % 4 == 0 ? 29 : 28;
  return month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}
bool decode(uint8_t reg, uint8_t &value) {
  if ((reg & 15) > 9 || (reg >> 4) > 9) return false;
  value = pairValue(reg >> 4, reg & 15);
  return true;
}
Frame uniform(uint8_t digit) {
  Frame f;
  for (auto &d : f.digits) d = digit;
  return f;
}
}

void Frame::set(Triple v) {
  digits[0] = v.a / 10; digits[1] = v.a % 10;
  digits[2] = v.b / 10; digits[3] = v.b % 10;
  digits[4] = v.c / 10; digits[5] = v.c % 10;
}
Triple Frame::value() const {
  return {pairValue(digits[0],digits[1]), pairValue(digits[2],digits[3]),
          pairValue(digits[4],digits[5])};
}
bool validTime(Triple v) { return v.a < 24 && v.b < 60 && v.c < 60; }
bool validDate(Triple v) {
  return v.a < 100 && v.b >= 1 && v.b <= 12 && v.c >= 1 && v.c <= days(v.a,v.b);
}
uint8_t weekday(Triple date) {
  // 2000-01-01 was Saturday. Monday = 1.
  uint16_t n = 365U * date.a + (date.a + 3) / 4 + date.c - 1;
  for (uint8_t m = 1; m < date.b; ++m) n += days(date.a,m);
  return (n + 5) % 7 + 1;
}
uint8_t bcd(uint8_t n) { return ((n / 10) << 4) | (n % 10); }

bool decodeRtc(const uint8_t *r, Reading &result) {
  Triple t, d;
  if ((r[2] & 0x80) || (r[5] & 0x80) || !decode(r[0],t.c) || !decode(r[1],t.b)
      || !decode(r[4],d.c) || !decode(r[5],d.b) || !decode(r[6],d.a)) return false;
  if (r[2] & 0x40) {
    if (!decode(r[2] & 31,t.a) || t.a < 1 || t.a > 12) return false;
    t.a = t.a % 12 + ((r[2] & 32) ? 12 : 0);
  } else if (!decode(r[2],t.a)) return false;
  if (!validTime(t) || !validDate(d)) return false;
  result = {t,d,(r[15] & 128) != 0};
  return true;
}

Frame temperature(int16_t raw16) {
  Frame f;
  if (raw16 < -55*16 || raw16 > 125*16) return f;
  const uint16_t mag = raw16 < 0 ? -raw16 : raw16;
  const uint16_t hundredths = (uint32_t(mag)*100 + 8) / 16;
  f.set({uint8_t(hundredths/10000), uint8_t(hundredths/100%100), uint8_t(hundredths%100)});
  // IN-14 has no minus sign. Negative temperatures leave the first pair dark.
  if (raw16 < 0) f.digits[0] = f.digits[1] = Blank;
  return f;
}

Frame midnight(uint16_t ms) {
  // Original daoshu(): four full cycles, then stop one more tube every 500 ms.
  const uint8_t fixed = ms < 2000 ? 0 : (ms >= 4500 ? 6 : 1 + (ms-2000)/500);
  Frame f = uniform(ms/50%10);
  for (uint8_t i=0; i<fixed; ++i) f.digits[i] = 0;
  return f;
}

bool Button::pressed(bool high, uint32_t now) {
  if (raw != high) { raw = high; changedAt = now; }
  if (stable == raw || now - changedAt < 25) return false;
  stable = raw;
  return stable;
}

void Clock::update(Reading reading, uint32_t now) {
  const bool continuous = haveRtc && now - lastRead < 1500;
  if (!continuous || !(reading.time == rtc.time)) {
    prior = rtc.time;
    const Triple t = reading.time;
    fade = continuous && normal() && t.c == (prior.c+1)%60
           && !(t.a==23 && t.b==59 && t.c>=55) && (t.a || t.b || t.c);
    secondStart = now;
    roll = continuous && mode == Mode::Time && reading.time.c == 0 && rtc.time.c == 59
           && rtc.time.b != reading.time.b && (reading.time.a || reading.time.b);
  }
  rtc = reading;
  haveRtc = true;
  lastRead = now;
}

void Clock::enter(Mode next, uint32_t now) {
  mode = next;
  activity = now;
  cursor = 0;
  roll = fade = failed = false;
  if (mode == Mode::EditTime) edit.set(rtc.time);
  if (mode == Mode::EditDate) edit.set(rtc.date);
  if (mode == Mode::Temperature) temp = Frame{};
}

void Clock::tick(uint32_t now) {
  if (now - lastRead >= 1500) haveRtc = false;
  if (mode == Mode::Time) return;
  const uint32_t timeout = mode == Mode::Date ? 10000 : mode == Mode::Temperature ? 12000 : 30000;
  if (now - activity >= timeout) enter(Mode::Time,now);
}

Action Clock::handle(Key key, uint32_t now) {
  if (key == Key::None) return Action::None;
  activity = now;
  failed = false;
  switch (mode) {
    case Mode::Time:
      if (key == Key::Set) enter(Mode::ChooseTime,now);
      if (key == Key::Change) enter(Mode::Date,now);
      break;
    case Mode::Date:
      if (key == Key::Change) { enter(Mode::Temperature,now); return Action::Measure; }
      break;
    case Mode::Temperature:
      if (key == Key::Change) enter(Mode::Time,now);
      break;
    case Mode::ChooseTime:
      if (key == Key::Set) enter(Mode::EditTime,now);
      if (key == Key::Change) enter(Mode::ChooseDate,now);
      break;
    case Mode::ChooseDate:
      if (key == Key::Set) enter(Mode::EditDate,now);
      if (key == Key::Change) enter(Mode::Time,now);
      break;
    case Mode::EditTime:
    case Mode::EditDate:
      if (key == Key::Change) cursor = (cursor+1)%6;
      if (key == Key::Plus) edit.digits[cursor] = (edit.digits[cursor]+1)%10;
      if (key == Key::Set) {
        const Triple v = edit.value();
        const bool date = mode == Mode::EditDate;
        if (date ? validDate(v) : validTime(v))
          return date ? Action::WriteDate : Action::WriteTime;
        cursor = date ? ((v.b < 1 || v.b > 12) ? 2 : 4)
                      : (v.a >= 24 ? 0 : v.b >= 60 ? 2 : 4);
        failed = true;
      }
      break;
  }
  return Action::None;
}

void Clock::saved(bool success, uint32_t now) {
  if (!success) { failed = true; activity = now; return; }
  enter(Mode::Time,now);
  haveRtc = false; // Force a fresh RTC reading before displaying a successful edit.
}

Frame Clock::render(uint32_t now, bool rolling) const {
  Frame f;
  const uint32_t elapsed = now - activity;
  if (mode == Mode::Temperature) return temp;
  if (mode == Mode::EditTime || mode == Mode::EditDate) {
    f = edit;
    if (failed && elapsed < 1500) {
      if ((elapsed / 125) % 2) f.digits[cursor & 0xfe] = f.digits[cursor | 1] = Blank;
    } else if ((elapsed / 400) % 2) f.digits[cursor] = Blank;
    return f;
  }
  if (mode == Mode::ChooseTime || mode == Mode::ChooseDate) {
    if (!(elapsed / 400 % 2)) f.set(mode == Mode::ChooseTime ? rtc.time : rtc.date);
    return f;
  }
  if (!haveRtc) { f.dots = (now / 250) % 2; return f; }
  if (mode == Mode::Date) { f.set(rtc.date); return f; }
  const Triple t = rtc.time;
  const uint32_t phase = now - secondStart;
  if (t.a == 23 && t.b == 59 && t.c >= 55) {
    const uint16_t offset = phase < 1000 ? phase : 999;
    return midnight((t.c-55)*1000 + offset);
  }
  if (rolling && roll && phase < 500) return uniform(phase/50);
  f.set(t);
  f.dots = rtc.stopped ? (phase < 125 || (phase >= 250 && phase < 375)) : phase < 500;
  return f;
}
}
