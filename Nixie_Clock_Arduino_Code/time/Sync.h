#pragma once
#include "Storage.h"

bool readRegisters(uint8_t reg, uint8_t *data, uint8_t count);
bool writeRegisters(uint8_t reg, const uint8_t *data, uint8_t count);

namespace syncRtc {
// The host releases RESET on a timed boundary. RTC programming never depends
// on a build timestamp. A read-only request uses the same edge capture path.
inline bool setCalendar(const uint8_t *cmd) {
  using namespace nixie;
  const Triple date{cmd[4],cmd[5],cmd[6]}, time{cmd[7],cmd[8],cmd[9]};
  if (!validDate(date) || !validTime(time)) return false;
  uint8_t status;
  if (!readRegisters(15,&status,1) || millis()>=250) return false;
  const uint8_t values[]={bcd(time.c),bcd(time.b),bcd(time.a),weekday(date),
                          bcd(date.c),bcd(date.b),bcd(date.a)};
  while (millis()<250) delay(1);
  if (!writeRegisters(0,values,7)) return false;
  uint8_t check[7];
  if (!readRegisters(0,check,7) || memcmp(values,check,7)) return false;
  if (!(status&0x80)) return true;
  status=(status&8)|3;
  return writeRegisters(15,&status,1);
}

inline void service() {
  if (EEPROM.read(0)!=0xa7) return;
  uint8_t cmd[11];
  EEPROM.get(0,cmd);
  EEPROM.update(0,0);  // Invalidate before any I2C write, including on reset.
  if (EEPROM.read(0)!=0 || cmd[1]!=0x32 || storage::checksum(cmd,10)!=cmd[10]
      || (cmd[2]!=1 && cmd[2]!=2)) return;
  uint8_t response[15]={0x51,cmd[3],cmd[2],0};
  if (cmd[2]==2 || setCalendar(cmd)) {
    uint8_t raw[16], prior=0xff;
    nixie::Reading r;
    while (millis()<1650) {
      const uint16_t ms=millis();
      if (!readRegisters(0,raw,sizeof raw) || !nixie::decodeRtc(raw,r)) break;
      if (prior!=0xff && prior!=r.time.c) {
        response[3]=1;
        response[4]=r.date.a; response[5]=r.date.b; response[6]=r.date.c;
        response[7]=r.time.a; response[8]=r.time.b; response[9]=r.time.c;
        response[10]=raw[3]; response[11]=r.stopped;
        response[12]=ms&255; response[13]=ms>>8;
        break;
      }
      prior=r.time.c;
      delay(1);
    }
  }
  response[14]=storage::checksum(response,14);
  EEPROM.put(16,response);
}
}
