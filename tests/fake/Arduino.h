#pragma once
#include <cassert>
#include <stdint.h>
#include <cstring>
#define _BV(n) (1U << (n))
constexpr uint8_t PF6=6, PF7=7, INPUT=0, HIGH=1;
static uint32_t ms;
static uint8_t PORTA, PORTC, PORTL, PORTF, DDRA, DDRC, DDRL, DDRF;
static bool pins[20];
inline uint32_t millis() { return ms; }
inline void pinMode(uint8_t pin,uint8_t mode) { assert(pin<20 && mode==INPUT); }
inline int digitalRead(uint8_t pin) { return pins[pin]; }
inline void delay(uint32_t n) { ms+=n; }
