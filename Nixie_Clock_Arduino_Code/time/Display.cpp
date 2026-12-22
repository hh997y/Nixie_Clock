#include "Display.h"

namespace nixie {
bool Settings::valid() const {
  return day>=1 && day<=5 && effect<=2 && roll<=1 && night<=1 && startHour<24
      && endHour<24 && startMinute<60 && endMinute<60 && dim<=5 && dots<=3;
}
bool Settings::inNight(Triple now) const {
  const int start = startHour*60 + startMinute;
  const int end = endHour*60 + endMinute;
  const int t = now.a*60 + now.b;
  return night && (start < end ? start <= t && t < end
                               : start > end && (t >= start || t < end));
}
uint8_t Settings::field(uint8_t i) const {
  const uint8_t fields[] = {0,day,effect,roll,night,startHour,startMinute,endHour,endMinute,dim,dots};
  return i <= 10 ? fields[i] : 0;
}
void Settings::increment(uint8_t i) {
  switch (i) {
    case 1: day = day%5+1; break;
    case 2: effect = (effect+1)%3; break;
    case 3: roll ^= 1; break;
    case 4: night ^= 1; break;
    case 5: startHour = (startHour+1)%24; break;
    case 6: startMinute = (startMinute+5)%60; break;
    case 7: endHour = (endHour+1)%24; break;
    case 8: endMinute = (endMinute+5)%60; break;
    case 9: dim = (dim+1)%6; break;
    case 10: dots = (dots+1)%4; break;
  }
}

Key Display::route(const Clock &clock, Key key, bool plusDown, uint32_t now) {
  if (awake && now-wakeStart >= 30000) awake=false;
  if (page && now-lastAction >= 30000) page=0;
  if (page) {
    if (key != Key::None) lastAction=now;
    if (key == Key::Change) page = page%10+1;
    if (key == Key::Plus) edit.increment(page);
    if (key == Key::Set) {
      settings=edit;
      page=0;
      changed=true;
      awake=false;
    }
    return Key::None;
  }
  if (!clock.normal()) { holding=false; return key; }
  const bool night=clock.trusted() && settings.inNight(clock.time());
  if (!night) awake=false;
  if (key != Key::None && night && !awake && settings.dim==0) {
    awake=true; wakeStart=now;
    return Key::None;
  }
  if (key != Key::None && awake) wakeStart=now;
  if (key == Key::Plus) {
    holding=true;
    heldSince=now;
    return Key::None;
  }
  if (key != Key::None) holding=false;
  if (holding && !plusDown) {
    holding=false;
    if (night && !awake) settings.dim = settings.dim%5+1;
    else settings.increment(1);
    changed=true;
    lastAction=now;
  } else if (holding && now-heldSince>=1200) {
    holding=false;
    page=1;
    edit=settings;
    lastAction=now;
  }
  return key;
}

bool Display::persist(uint32_t now) {
  if (!changed || now-lastAction<1500) return false;
  changed=false;
  return true;
}

Scan Display::scan(const Clock &clock, uint32_t now) const {
  Frame f=clock.render(now, settings.roll);
  const bool normal=clock.normal() && clock.trusted();
  const bool night=normal && settings.inNight(clock.time());
  uint8_t level=night && !awake ? settings.dim : settings.day;
  if (page) {
    f.set({page,0,edit.field(page)});
    f.digits[2]=f.digits[3]=Blank;
    f.dots=false;
    level=page==1 ? edit.day : (page==9 && edit.dim ? edit.dim : 5);
  }
  Scan s{};
  s.on=duty(level);
  s.dots=f.dots ? s.on : 0;
  const uint32_t phase=clock.phase(now);
  if (normal && !page) {
    if (settings.dots==0) s.dots=0;
    if (settings.dots==2) s.dots=s.on;
    if (settings.dots==3) {
      const uint16_t ms=phase%1000;
      s.dots=(ms<500 ? ms : 1000-ms)*s.on/500;
    }
  }
  Frame before=f;
  if (normal && !page && settings.effect && phase<200 && clock.canFade(settings.roll)) {
    before.set(clock.previous());
    if (settings.effect==2) {
      s.split=(s.on*(200-phase)+100)/200;
    } else if (phase<100) {
      s.split=(s.on*(100-phase)+50)/100;
      for (uint8_t i=0;i<6;++i) if (before.digits[i]!=f.digits[i]) f.digits[i]=Blank;
    } else {
      s.split=(s.on*(200-phase)+50)/100;
      for (uint8_t i=0;i<6;++i) if (before.digits[i]!=f.digits[i]) before.digits[i]=Blank;
    }
  }
  for (uint8_t i=0;i<3;++i) {
    s.from[i]=before.port(i);
    s.to[i]=f.port(i);
  }
  return s;
}
}
