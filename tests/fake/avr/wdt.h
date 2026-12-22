#pragma once
constexpr int WDTO_4S=4;
inline void wdt_enable(int timeout) { assert(timeout==4); }
inline void wdt_reset() {}
