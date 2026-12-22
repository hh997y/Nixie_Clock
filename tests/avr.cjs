// Run the released application image from address zero. No real device access.
const avr = require('avr8js');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const file = process.argv[2] || '.pio/build/clock/firmware.hex';
const flash = new Uint16Array(131072).fill(0xffff);
const bytes = new Uint8Array(flash.buffer);
let end = 0;
for (const line of fs.readFileSync(file, 'ascii').trim().split(/\r?\n/)) {
  assert.match(line, /^:[0-9a-f]+$/i);
  const r = Buffer.from(line.slice(1), 'hex');
  assert.equal(r.reduce((a, b) => a + b, 0) & 255, 0);
  assert.equal(r[0]+5, r.length);
  if (r[3] === 1) break;
  assert.equal(r[3], 0); // Deliberately reject images needing an extended address.
  assert.equal(r.readUInt16BE(1), end);
  bytes.set(r.subarray(4,-1), end);
  end += r[0];
}
assert(end > 0 && end < 65536);
// 0x200..0x21ff SRAM. Timer0 and TWI vector numbers from iomxx0_1.h.
const cpu = new avr.CPU(flash, 0x2100);
const ports = {};
for (const p of 'ACDEFGL') ports[p] = new avr.AVRIOPort(cpu, avr['port'+p+'Config']);
new avr.AVRTimer(cpu, {...avr.timer0Config, compAInterrupt:42, compBInterrupt:44, ovfInterrupt:46});
new avr.AVRTimer(cpu,{...avr.timer2Config,compAInterrupt:26,compBInterrupt:28,ovfInterrupt:30});
const mem = new avr.EEPROMMemoryBackend(4096);
new avr.AVREEPROM(cpu, mem);
const sync = process.argv.includes("--sync");
function crc(a) {
  let x = 0;
  for (const b of a) {
    x ^= b;
    for(let j=0;j<8;j++) x=((x<<1)^((x&128)?7:0))&255;
  }
  return x;
}
if (sync) {
  const command=[167,50,1,33,26,12,16,12,34,50];
  mem.memory.set([...command,crc(command)]);
}
const i2c = new avr.AVRTWI(cpu, {...avr.twiConfig,twiInterrupt:78}, 16000000);
const regs = new Uint8Array(16);
regs.set([0x56,0x34,0x12,2,0x15,0x12,0x26]);
let index = 0, first = false, writes = 0;
i2c.eventHandler = {
  start() { i2c.completeStart(); },
  stop() { i2c.completeStop(); },
  connectToSlave(address, write) { first = write; i2c.completeConnect(address === 0x68); },
  writeByte(b) {
    if (first) index = b;
    else { regs[index++] = b; writes++; }
    first = false;
    i2c.completeWrite(true);
  },
  readByte() { i2c.completeRead(regs[index++]); },
};
function run(ms) {
  const until = cpu.cycles + ms*16000;
  while (cpu.cycles < until) { avr.avrInstruction(cpu); cpu.tick(); }
}
function output() {
  return ['A','C','L'].map(p => cpu.data[avr['port'+p+'Config'].PORT]);
}
function tap(port,bit) {
  ports[port].setPin(bit,true); run(55);
  ports[port].setPin(bit,false); run(55);
}
if (sync) {
  run(450);
  assert.equal(writes,7);
  assert.deepEqual([...regs.slice(0,7)],[0x50,0x34,0x12,3,0x16,0x12,0x26]);
  run(800);
  regs[0]=0x51;
  run(170);
  assert.equal(mem.memory[0],0);
  assert.deepEqual([...mem.memory.slice(16,28)],[81,33,1,1,26,12,16,12,34,51,3,0]);
  assert.equal(crc(mem.memory.slice(16,30)),mem.memory[30]);
  console.log("PASS AVR one-shot RTC exchange, edge ms",mem.memory[28]+256*mem.memory[29]);
  process.exit(0);
}
run(120);
assert.deepEqual(output(), [0x21,0x43,0x65]);
assert.equal(writes,0);
tap('D',3);
assert.deepEqual(output(), [0x62,0x21,0x51]);
tap('D',3);
tap('D',3);
assert.deepEqual(output(), [0x21,0x43,0x65]);
tap('E',4); tap('E',4); tap('E',5);
assert.equal(writes,0);
tap('E',4);
assert.equal(writes,3);
assert.equal(regs[2],0x22);
assert.deepEqual(output(), [0x22,0x43,0x65]);
console.log('PASS AVR HEX', end, 'bytes, GPIO, three buttons and simulated DS3231 read/write');

const observed=new Set();
ports.L.addListener((value)=>observed.add(value));
regs[0]=0x57;
run(110);
assert(observed.has(0x65) && observed.has(0x75));
run(160);
assert.equal(output()[2],0x75);
tap("E",5);
observed.clear();
run(30);
assert(observed.has(0xff) && observed.has(0x75));
run(1650);
assert.equal(mem.memory[64],0x21);
assert.equal(mem.memory[65],1);
assert.equal(mem.memory[75],crc(mem.memory.slice(65,75)));
console.log("PASS AVR timer mixed digits, PWM blanking and deferred EEPROM write");
