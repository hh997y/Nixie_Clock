#pragma once
#include "Display.h"
#include <EEPROM.h>

// Offsets 0..15 are a single-use ISP clock command, 16..31 are its reply.
// Preferences start on a separate EEPROM page.
namespace storage {
constexpr int Preferences = 64;
inline uint8_t checksum(const uint8_t *bytes, uint8_t length) {
  uint8_t crc=0;
  while (length--) {
    crc ^= *bytes++;
    for (uint8_t i=0;i<8;++i) crc=(crc&0x80) ? (crc<<1)^7 : crc<<1;
  }
  return crc;
}
inline void save(const nixie::Settings &s) {
  static_assert(sizeof(s)==10,"Revise settings format before adding fields");
  EEPROM.put(Preferences+1,s);
  EEPROM.update(Preferences+11,checksum(reinterpret_cast<const uint8_t*>(&s),sizeof s));
  EEPROM.update(Preferences,0x21);
}
inline nixie::Settings load() {
  nixie::Settings s;
  EEPROM.get(Preferences+1,s);
  if (EEPROM.read(Preferences)==0x21 && s.valid() &&
      EEPROM.read(Preferences+11)==checksum(reinterpret_cast<const uint8_t*>(&s),sizeof s))
    return s;
  return {};
}
}
