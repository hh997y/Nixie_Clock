// IN-14 clock v2.1, original ATmega2560 board at 16 MHz.
#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <avr/wdt.h>
#include "Sync.h"
#ifdef __AVR__
#include <util/atomic.h>
#endif
using namespace nixie;

#ifdef __AVR__
#if !defined(__AVR_ATmega2560__) || F_CPU != 16000000UL
#error Use the 16 MHz ATmega2560 target for this pin layout
#endif

// A watchdog reset can leave the AVR watchdog running with a very short timeout.
void earlyWatchdogOff() __attribute__((naked, used, section(".init3")));
void earlyWatchdogOff() {
  MCUSR = 0;
  wdt_disable();
}
#endif

constexpr uint8_t RtcAddress = 0x68;
constexpr uint8_t ButtonPins[] = {2, 3, 18};  // External pull-down resistors.
constexpr Key ButtonKeys[] = {Key::Set, Key::Plus, Key::Change};
Button buttons[3];
Clock controller;
OneWire probe(41);
bool converting = false;
uint32_t conversionStart = 0;
uint32_t lastPoll = 0;
bool forcePoll = true;

Display panel;
Scan pendingScan{};
Scan activeScan{};
uint8_t slot = 0;

// One compare interrupt every 125 us. Latch only at the start of each PWM cycle.
void refreshSlot() {
  if (!slot) activeScan=pendingScan;
  const uint8_t *image=slot<activeScan.split ? activeScan.from : activeScan.to;
  const bool lit=slot<activeScan.on;
  PORTA=lit ? image[0] : 0xff;
  PORTC=lit ? image[1] : 0xff;
  PORTL=lit ? image[2] : 0xff;
  const uint8_t dots=_BV(PF6)|_BV(PF7);
  PORTF=(PORTF & ~dots) | (slot<activeScan.dots ? dots : 0);
  slot=(slot+1)&15;
}

#ifdef __AVR__
ISR(TIMER2_COMPA_vect) { refreshSlot(); }
#endif

void publish(const Scan &scan) {
#ifdef __AVR__
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { pendingScan=scan; }
#else
  pendingScan=scan;
  slot=0;
  refreshSlot();
#endif
}

Key readKeys(uint32_t now) {
  Key event = Key::None;
  for (uint8_t i = 0; i < 3; ++i) {
    if (buttons[i].pressed(digitalRead(ButtonPins[i]) == HIGH, now)) event = ButtonKeys[i];
  }
  return event;
}

bool readRegisters(uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.clearWireTimeoutFlag();
  Wire.beginTransmission(RtcAddress);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.getWireTimeoutFlag()) return false;
  if (Wire.requestFrom(RtcAddress,count) != count || Wire.getWireTimeoutFlag()) return false;
  for (uint8_t i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

bool writeRegisters(uint8_t reg, const uint8_t *data, uint8_t count) {
  Wire.clearWireTimeoutFlag();
  Wire.beginTransmission(RtcAddress);
  Wire.write(reg);
  Wire.write(data,count);
  return Wire.endTransmission() == 0 && !Wire.getWireTimeoutFlag();
}

void pollRtc(uint32_t now) {
  if (!forcePoll && now - lastPoll < 50) return;
  forcePoll = false;
  lastPoll = now;
  uint8_t regs[16];
  Reading reading;
  if (readRegisters(0,regs,sizeof regs) && decodeRtc(regs,reading)) {
    controller.update(reading,now);
  }
}

// Commit only the selected fields, then check their actual register contents.
bool commitEdit(Action action, Triple v) {
  const bool date = action == Action::WriteDate;
  if (date ? !validDate(v) : (action != Action::WriteTime || !validTime(v))) return false;
  const uint8_t data[] = {uint8_t(date ? weekday(v) : 0), bcd(v.c), bcd(v.b), bcd(v.a)};
  const uint8_t reg = date ? 3 : 0;
  const uint8_t count = date ? 4 : 3;
  const uint8_t *bytes = data + (date ? 0 : 1);
  uint8_t actual[4];
  if (!writeRegisters(reg,bytes,count) || !readRegisters(reg,actual,count)
      || memcmp(actual,bytes,count)) return false;
  if (!date) {
    uint8_t status;
    if (!readRegisters(15,&status,1)) return false;
    if (status & 0x80) {
      // Clear oscillator-stop only after an explicit time setting. Writing ones
      // to A1F and A2F leaves any concurrently raised alarm flags untouched.
      status = (status & 0x08) | 0x03;
      if (!writeRegisters(15,&status,1)) return false;
    }
  }
  return true;
}

void startMeasurement() {
  converting = probe.reset();
  if (!converting) return;
  probe.skip();                      // Single externally powered DS18B20.
  probe.write(0x44);
  conversionStart = millis();
}

void pollTemperature(uint32_t now) {
  if (!controller.measuring()) converting = false;
  if (!converting || now - conversionStart < 760) return;
  converting = false;
  if (!probe.read_bit() || !probe.reset()) return;
  probe.skip();
  probe.write(0xbe);
  uint8_t scratch[9];
  probe.read_bytes(scratch,9);
  if (OneWire::crc8(scratch,8) != scratch[8] || scratch[4] == 0) return;
  const int16_t raw = int16_t(uint16_t(scratch[1]) << 8 | scratch[0]);
  controller.measured(raw);
}

void setup() {
  PORTA = PORTC = PORTL = 0xff;       // Preload the original blank code.
  DDRA = DDRC = DDRL = 0xff;
  DDRF |= _BV(PF6) | _BV(PF7);
  for (uint8_t pin : ButtonPins) pinMode(pin,INPUT);
  Wire.begin();
  Wire.setWireTimeout(10000,true);
  wdt_enable(WDTO_4S);
  syncRtc::service();
  panel.settings=storage::load();
#ifdef __AVR__
  TCCR2B=0;
  TCCR2A=_BV(WGM21);
  TCNT2=0;
  OCR2A=249;
  TIFR2=_BV(OCF2A);
  TIMSK2=_BV(OCIE2A);
  TCCR2B=_BV(CS21);
#endif
}

void loop() {
  const uint32_t now = millis();
  pollRtc(now);
  controller.tick(now);
  const Key key=readKeys(now);
  const Action action=controller.handle(panel.route(controller,key,buttons[1].down(),now),now);
  if (panel.persist(now)) storage::save(panel.settings);
  if (action == Action::Measure) startMeasurement();
  if (action == Action::WriteTime || action == Action::WriteDate) {
    controller.saved(commitEdit(action,controller.pending()),now);
    forcePoll = true;
  }
  pollTemperature(millis());
  publish(panel.scan(controller,millis()));
  wdt_reset();
}
