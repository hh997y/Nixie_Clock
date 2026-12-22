// Execute the actual sketch loop with deterministic simulated registers and pins.
#include "time.ino"
#include <cstdio>

static void run(unsigned n) {
  while (n--) { ++ms; loop(); }
}
static void tap(int pin) {
  pins[pin]=true; run(40);
  pins[pin]=false; run(40);
}
static bool blank() {
  return PORTA==255 && PORTC==255 && PORTL==255;
}

static void ScreenTests(Clock &model, Display &screen) {
  Settings cfg;
  cfg.night=1; cfg.startHour=23; cfg.endHour=7; cfg.dim=1;
  screen.settings=cfg;
  assert(!cfg.inNight({22,59,59}) && cfg.inNight({23,0,0}));
  assert(cfg.inNight({6,59,59}) && !cfg.inNight({7,0,0}));
  cfg.startHour=5;
  assert(cfg.inNight({5,45,0}) && !cfg.inNight({4,59,59}));
  cfg.endHour=5;
  assert(!cfg.inNight({5,0,0}));
  cfg.day=6;
  assert(!cfg.valid());
  for (uint8_t page=1;page<=10;page++) {
    for(int i=0;i<50;i++) {
      cfg=screen.settings;
      cfg.increment(page);
      assert(cfg.valid());
      screen.settings=cfg;
    }
  }
  screen.settings=Settings{};
  screen.settings.day=5;
  screen.settings.effect=2;
  screen.settings.night=1;
  screen.settings.startHour=23;
  screen.settings.endHour=7;
  Reading r={{12,34,40},{26,12,16},false};
  model.update(r,100);
  r.time.c++;
  model.update(r,1100);
  auto s=screen.scan(model,1200);
  assert(s.split==8 && s.from[2]==4 && s.to[2]==0x14);
  screen.settings.effect=1;
  s=screen.scan(model,1200);
  assert(s.from[2]==0xf4 && s.split==16);
  screen.settings.effect=0;
  assert(screen.scan(model,1100).split==0);
  for (uint8_t level=1;level<=5;level++) {
    screen.settings.day=level;
    publish(screen.scan(model,1300));
    int lit=!blank();
    for(int i=1;i<16;i++) { refreshSlot(); lit+=!blank(); }
    assert(lit==duty(level));
  }
  r.time={23,1,1}; model.update(r,1500);
  screen.settings.dim=0;
  assert(screen.scan(model,1500).on==0 && screen.scan(model,1500).dots==0);
  assert(screen.route(model,Key::Change,false,1550)==Key::None);
  assert(screen.scan(model,1600).on==16);
  screen.route(model,Key::None,false,31550);
  assert(screen.scan(model,31550).on==0);
  r.time={10,0,1}; model.update(r,31700);
  screen.route(model,Key::Plus,true,32000);
  screen.route(model,Key::None,false,32090);
  assert(screen.settings.day==1 && !screen.persist(33000) && screen.persist(33600));
  screen.route(model,Key::Plus,true,34000);
  screen.route(model,Key::None,true,35200);
  assert(screen.menu());
  screen.route(model,Key::Plus,true,35400);
  screen.route(model,Key::Set,false,35600);
  assert(screen.settings.day==2 && !screen.menu());
  storage::save(screen.settings);
  assert(storage::load().day==2);
  EEPROM.bytes[65]^=1;
  assert(storage::load().day==Settings{}.day);
  puts("PASS crossfade, fade, 5 PWM levels, night/wake, menu and EEPROM checksum");
}

int main() {
  PORTF=3;
  setup();
  assert(blank() && DDRA==255 && DDRC==255 && DDRL==255);
  run(100);
  assert(PORTA==0x21 && PORTC==0x43 && PORTL==0x03 && PORTF==0xc3);
  tap(18);
  assert(PORTA==0x62 && PORTC==0x21 && PORTL==0x51);
  tap(18); assert(blank()); run(740);
  assert(probe.reads==1 && PORTA==0 && PORTC==0x80 && PORTL==0x52);
  tap(18);
  tap(18); tap(18); tap(18); run(800);
  assert(probe.reads==1 && PORTA==0x21); // Cancel during conversion.
  probe.connected=false;
  tap(18); tap(18); run(800);
  assert(blank()); tap(18);
  probe.connected=true; probe.bad=true;
  tap(18); tap(18); run(800);
  assert(blank()); tap(18);
  Wire.connected=false; run(1600);
  assert(blank());
  Wire.connected=true; Wire.timeout=true; run(150);
  assert(blank());
  Wire.timeout=false; run(100);
  assert(PORTA==0x21 && Wire.writes==0);
  puts("PASS board startup, pins, async sensor, cancel, disconnect, CRC and I2C timeout");

  Wire.regs[15]=0x89;
  tap(2); tap(2); tap(3); tap(2); // 12:34:30 to 22:34:30
  assert(Wire.writes==2 && Wire.regs[2]==0x22 && Wire.regs[15]==9);
  assert(Wire.regs[4]==0x15 && PORTA==0x22);
  tap(2); tap(18); tap(2); // Date
  for(int i=0;i<5;++i) tap(18);
  tap(3); tap(2); // 2026-12-16, Wednesday
  assert(Wire.writes==3 && Wire.regs[3]==3 && Wire.regs[4]==0x16 && Wire.regs[2]==0x22);
  tap(2); tap(2); tap(3); tap(2); // invalid 32:34:30
  assert(Wire.writes==3);
  run(30100); assert(PORTA==0x22 && Wire.writes==3);
  Wire.ignoreWrite=true;
  assert(!commitEdit(Action::WriteTime,{9,30,0}));
  assert(!commitEdit(Action::WriteDate,{26,2,29}));
  assert(Wire.writes==4);
  puts("PASS setting time/date, independent writes, OSF, timeout and readback failure");
  // Test the one-use protocol, including reboots and bad checksums.
  Wire.ignoreWrite=false;
  ms=0;
  uint8_t cmd[11]={0xa7,0x32,1,0x19,26,12,16,9,28,31,0};
  cmd[10]=storage::checksum(cmd,10);
  EEPROM.put(0,cmd);
  syncRtc::service();
  assert(Wire.regs[0]==0x31 && Wire.regs[1]==0x28 && Wire.regs[2]==9);
  assert(Wire.regs[3]==3 && Wire.regs[4]==0x16);
  assert(EEPROM.read(0)==0 && EEPROM.read(19)==0); // Frozen fake clock, no tick.
  unsigned written=Wire.writes;
  syncRtc::service();
  cmd[10]^=1;
  EEPROM.put(0,cmd);
  syncRtc::service();
  assert(Wire.writes==written);
  puts("PASS one-shot time setting, weekday, stale reboot and CRC rejection");

  Clock model;
  Display screen;
  ScreenTests(model,screen);
}
