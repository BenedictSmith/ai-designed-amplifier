#pragma once
#include <cstdint>
#include <cstddef>
struct TwoWire {
    uint8_t reg = 0, regs[256] = {}; bool present = true; int pending = -1;
    void begin() {} void setClock(uint32_t) {}
    void beginTransmission(uint8_t) { pending = -1; }
    void write(const uint8_t *d, size_t n) { if (n == 2) regs[d[0]] = d[1]; else reg = d[0]; }
    void write(uint8_t r) { reg = r; }
    uint8_t endTransmission(bool = true) { return present ? 0 : 2; }
    uint8_t requestFrom(uint8_t, uint8_t n) { return n; }
    int read() { return regs[reg]; }
};
inline TwoWire Wire, Wire1;
