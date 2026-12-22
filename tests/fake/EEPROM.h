#pragma once
struct MockEEPROM {
  uint8_t bytes[4096];
  MockEEPROM() { memset(bytes,255,sizeof bytes); }
  uint8_t read(int i) { return bytes[i]; }
  void update(int i,uint8_t b) { bytes[i]=b; }
  template<class T> void get(int i,T &v) { memcpy(&v,bytes+i,sizeof v); }
  template<class T> void put(int i,const T &v) { memcpy(bytes+i,&v,sizeof v); }
} EEPROM;
