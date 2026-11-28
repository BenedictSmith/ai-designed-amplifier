#pragma once
#include <Wire.h>
#include <string>
#include <cstdarg>
#include <cstdio>
#define SSD1306_SWITCHCAPVCC 2
#define SSD1306_WHITE 1
struct Adafruit_SSD1306 {
    std::string text, shown;
    Adafruit_SSD1306(int, int, TwoWire *, int, uint32_t, uint32_t) {}
    bool begin(int, int, bool, bool) { return true; }
    void setTextSize(int) {} void setTextColor(int) {}
    void clearDisplay() { text.clear(); } void setCursor(int, int) {}
    void println(const char *s) { text += s; text += '\n'; }
    void printf(const char *f, ...) { char b[128]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); text += b; }
    void display() { shown = text; }
};
