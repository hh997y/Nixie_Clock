#pragma once
struct FakeRtc {
  uint8_t regs[16]={0x30,0x34,0x12,2,0x15,0x12,0x26};
  uint8_t tx[16], n=0, pos=0;
  unsigned writes=0;
  bool connected=true, timeout=false, ignoreWrite=false;
  void begin() {}
  void setWireTimeout(uint32_t us,bool reset) { assert(us>0 && reset); }
  void clearWireTimeoutFlag() {}
  bool getWireTimeoutFlag() { return timeout; }
  void beginTransmission(uint8_t addr) { assert(addr==0x68); n=0; }
  void write(uint8_t b) { tx[n++]=b; }
  void write(const uint8_t *b,uint8_t len) { while (len--) write(*b++); }
  uint8_t endTransmission() {
    if (!connected) return 2;
    pos=tx[0];
    if (n>1) {
      ++writes;
      assert(pos+n-1<=16);
      if (!ignoreWrite) {
        if (pos==15) regs[15]=(tx[1]&0x88)|(tx[1]&regs[15]&3);
        else memcpy(regs+pos,tx+1,n-1);
      }
    }
    return 0;
  }
  uint8_t requestFrom(uint8_t addr,uint8_t count) {
    assert(addr==0x68 && pos+count<=16);
    return connected ? count : 0;
  }
  uint8_t read() { return regs[pos++]; }
} Wire;
