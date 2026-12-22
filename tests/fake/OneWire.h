#pragma once
struct OneWire {
  bool connected=true, done=true, bad=false;
  uint32_t start=0;
  unsigned reads=0;
  explicit OneWire(int pin) { assert(pin==41); }
  bool reset() { return connected; }
  void skip() {}
  void write(uint8_t byte) {
    if (byte==0x44) start=ms;
    else assert(byte==0xbe && ms-start>=750);
  }
  bool read_bit() { return done; }
  void read_bytes(uint8_t *p,uint8_t n) {
    assert(n==9);
    ++reads;
    memset(p,0,n); p[0]=132; p[4]=127; p[8]=bad ? 1 : 0;
  }
  static uint8_t crc8(const uint8_t *,int len) { assert(len==8); return 0; }
};
