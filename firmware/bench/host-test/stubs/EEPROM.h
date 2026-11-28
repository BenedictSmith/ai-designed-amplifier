#pragma once
#include <cstring>
#include <cstdint>
struct EEPROMClass {
    uint8_t mem[1080]; int writes = 0;
    EEPROMClass() { memset(mem, 0xff, sizeof mem); }
    template <class T> T &get(int a, T &t) { memcpy(&t, mem + a, sizeof t); return t; }
    template <class T> const T &put(int a, const T &t) { memcpy(mem + a, &t, sizeof t); ++writes; return t; }
};
inline EEPROMClass EEPROM;
