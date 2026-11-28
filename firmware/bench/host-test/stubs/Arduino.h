// Minimal host stand-ins for the Teensy core, only enough to compile and exercise main.cpp.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <string>
#include <deque>
#include <initializer_list>
#ifndef PI
#define PI 3.14159265358979f
#endif
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
inline int pinLevel[64];
inline void digitalWriteFast(int p, int v) { pinLevel[p] = v; }
inline void digitalWrite(int p, int v) { pinLevel[p] = v; }
inline int digitalReadFast(int p) { return p == 12 ? HIGH : pinLevel[p]; }
inline void pinMode(int p, int mode) { if (mode == INPUT_PULLUP) pinLevel[p] = HIGH; }
inline void delay(unsigned) {}
inline uint32_t hostMillis = 0;
inline uint32_t millis() { return hostMillis; }
struct elapsedMillis { uint32_t start = hostMillis; operator uint32_t() const { return hostMillis - start; } elapsedMillis &operator=(uint32_t v) { start = hostMillis - v; return *this; } };
template <class T> T constrain(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
struct HostSerial {
    std::deque<char> in; std::string out; bool open = true;
    void begin(unsigned long) {}
    int available() { return int(in.size()); }
    int read() { char c = in.front(); in.pop_front(); return (unsigned char)c; }
    void print(const char *s) { out += s; }
    void print(char c) { out += c; }
    int printf(const char *fmt, ...) { char b[512]; va_list a; va_start(a, fmt); int n = vsnprintf(b, sizeof b, fmt, a); va_end(a); out += b; return n; }
    explicit operator bool() const { return open; }
};
inline HostSerial Serial;
