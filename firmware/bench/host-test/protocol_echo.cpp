// Feeds stdin to the firmware Controller one line at a time, as loop() would, and prints every reply.
// Used by demo_test.js to compare the firmware with the emulator in firmware/control.html.
#include "../src/Control.h"
#include <cstdio>
#include <iostream>
#include <string>

static void print(const char *line) { std::printf("%s\n", line); }

int main() {
    Controller c(print);
    Settings blank{};
    c.load(blank);
    c.loadCalibration(Calibration{});
    std::string line;
    while (std::getline(std::cin, line)) {
        line += '\n';
        for (char ch : line) c.receive(ch, 0);
        if (c.saveRequested) c.markSaved(true);
        c.poll();
    }
}
