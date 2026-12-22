#include "Clock.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
using namespace nixie;

static std::string digits(const Frame &f) {
  std::string s;
  for (uint8_t d : f.digits) {
    assert(d < 10 || d == Blank);
    s += d == Blank ? '_' : '0'+d;
  }
  return s;
}

static void dayTest() {
  Clock c;
  for (unsigned s=0; s<86400; ++s) {
    const uint32_t ms = s*1000;
    Triple t{uint8_t(s/3600),uint8_t(s/60%60),uint8_t(s%60)};
    c.update({t,{26,12,15},false},ms);
    c.tick(ms);
    if (s >= 86395) {
      for (int j=0; j<1000; j+=50)
        assert(digits(c.render(ms+j)) == digits(midnight((s-86395)*1000+j)));
      continue;
    }
    for (int j=0; j<10; ++j) {
      Frame f = c.render(ms+50*j);
      if (s && s%60 == 0) assert(digits(f) == std::string(6,'0'+j));
      else assert(f.value() == t);
    }
    Frame plain = c.render(ms+500);
    assert(plain.value() == t && !plain.dots);
    assert(plain.port(0) == (t.a%10)*16+t.a/10);
    assert(plain.port(1) == (t.b%10)*16+t.b/10);
    assert(plain.port(2) == (t.c%10)*16+t.c/10);
  }
  c.update({{0,0,0},{26,12,16},false},86400000);
  assert(digits(c.render(86400300)) == "000000");
  assert(digits(midnight(1950)) == "999999");
  assert(digits(midnight(2950)) == "009999");
  assert(digits(midnight(4450)) == "000009");
  assert(digits(midnight(4950)) == "000000");
  puts("PASS 86400 clock seconds, rollover, BCD port order and animation timing");
}

static void calendarTest() {
  int dateCount=0;
  int expected=6;
  for (int year=0; year<100; ++year) {
    for(int month=0; month<=13; ++month) {
      for(int day=0; day<=32; ++day) {
        const Triple d{uint8_t(year),uint8_t(month),uint8_t(day)};
        const int lengths[]={0,31,28+(year%4==0),31,30,31,30,31,31,30,31,30,31,0};
        assert(validDate(d)==(day>0 && day<=lengths[month]));
        if (!validDate(d)) continue;
        assert(weekday(d)==expected);
        expected=expected%7+1;
        ++dateCount;
      }
    }
  }
  assert(dateCount==36525);
  Reading r;
  uint8_t raw[16]={0x59,0x58,0x72,1,0x29,0x02,0x24};
  raw[15]=0x80;
  assert(decodeRtc(raw,r) && r.time.a==12 && r.stopped);
  raw[2]=0x52;
  assert(decodeRtc(raw,r) && r.time.a==0);
  raw[2]=0x24; assert(!decodeRtc(raw,r));
  raw[2]=0x23; raw[6]=0x23; assert(!decodeRtc(raw,r));
  raw[6]=0x24; raw[0]=0x1b; assert(!decodeRtc(raw,r));
  raw[0]=0x12; raw[5]=0x82; assert(!decodeRtc(raw,r));
  assert(!validTime({23,60,0}) && !validTime({23,59,60}));
  puts("PASS 36525 dates, weekdays, leap years, RTC format and invalid values");
}

static void controlsTest() {
  Clock c;
  const uint32_t t=0xfffffff0U;
  Button press;
  assert(!press.pressed(true,t));
  assert(!press.pressed(false,t+4));
  assert(!press.pressed(true,t+8));
  assert(!press.pressed(true,t+32));
  assert(press.pressed(true,t+33));
  assert(!press.pressed(true,t+900));
  assert(!press.pressed(false,t+1000));
  assert(!press.pressed(false,t+1050));
  assert(!press.pressed(true,t+1100));
  assert(press.pressed(true,t+1125));
  Reading r{{23,59,55},{26,12,15},false};
  c.update(r,t);
  c.handle(Key::Change,t+60);
  assert(digits(c.render(t+61))=="261215");
  assert(c.handle(Key::Change,t+80)==Action::Measure);
  assert(digits(c.render(t+100))=="______");
  c.measured(132);
  assert(digits(c.render(t+900))=="000825");
  c.handle(Key::Change,t+910);
  c.tick(t+1600);
  assert(digits(c.render(t+1600))=="______");
  r.time={12,34,56}; c.update(r,t+1700);
  assert(digits(c.render(t+1700))=="123456");
  c.handle(Key::Set,2000); c.handle(Key::Set,2100);
  c.handle(Key::Plus,2200);
  assert(c.handle(Key::Set,2300)==Action::WriteTime);
  assert(c.pending()==(Triple{22,34,56}));
  c.saved(false,2300);
  c.handle(Key::Plus,2400);
  assert(c.handle(Key::Set,2500)==Action::None);
  c.update(r,32500);
  c.tick(32500);
  assert(digits(c.render(32500))=="123456");
  r.date={25,2,28}; c.update(r,33000);
  c.handle(Key::Set,33100); c.handle(Key::Change,33200); c.handle(Key::Set,33300);
  for (int i=0;i<5;++i) c.handle(Key::Change,33400+i*50);
  c.handle(Key::Plus,33900);
  assert(c.handle(Key::Set,34000)==Action::None);
  c.handle(Key::Change,34100); c.handle(Key::Plus,34200);
  assert(c.handle(Key::Set,34300)==Action::WriteDate);
  assert(c.pending()==(Triple{25,2,20}));
  c.saved(true,34300);
  c.update(r,34301);
  assert(digits(c.render(34301))=="123456");
  puts("PASS debounce, millis wrap, edit/timeout, invalid saves, RTC loss and recovery");
}

int main(int argc, char**) {
  if (argc>1) {
    for(int ms=0;ms<5000;ms+=50) puts(digits(midnight(ms)).c_str());
    return 0;
  }
  dayTest();
  calendarTest();
  controlsTest();
  assert(digits(temperature(0))=="000000");
  assert(digits(temperature(1))=="000006");
  assert(digits(temperature(376))=="002350");
  assert(digits(temperature(-56))=="__0350");
  assert(digits(temperature(-880))=="__5500");
  assert(digits(temperature(2000))=="012500");
  assert(digits(temperature(-2032))=="______");
  puts("PASS temperature rounding, signs and range");
}
