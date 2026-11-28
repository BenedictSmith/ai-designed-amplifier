// Host test of main.cpp's audio path and serial loop, built against stubs/ (not the Teensy core).
// It checks routing, levels, the input selector and the unchanged telemetry line, not timing.
#include "../src/main.cpp"
#include <cstdio>
#include <regex>
#include <vector>

// Optical receiver stand-in: the test decides lock, rate and samples.
volatile uint32_t OpticalInput::bursts = 0, OpticalInput::overruns = 0, OpticalInput::shortBlocks = 0, OpticalInput::realignments = 0;
static bool opticalLocked = false;
OpticalInput::OpticalInput() : AudioStream(0, nullptr), _resampler(100, 20, 80) {}
void OpticalInput::update() {}
bool OpticalInput::isLocked() { return opticalLocked; }
double OpticalInput::getInputFrequency() const { return opticalLocked ? 48000.0 : 0.0; }

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)
static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

static void pack(audio_block_t &msb, audio_block_t &lsb, unsigned i, float x) {
    const int32_t s = int32_t(lrintf(fmaxf(-1, fminf(8388607.0f / 8388608, x)) * 8388608.0f));
    msb.data[i] = int16_t(s >> 8);
    lsb.data[i] = int16_t(uint16_t((s & 0xff) << 8));
}
static float unpack(const audio_block_t *msb, const audio_block_t *lsb, unsigned i) {
    return (int32_t(msb->data[i]) * 256 + (uint16_t(lsb->data[i]) >> 8)) / 8388608.0f;
}

struct Signal { float left = 0, right = 0, hz = 1000; };
static unsigned t = 0;
static audio_block_t blocks_[8];
// Run n blocks and return each output's peak over the last 8.
static std::vector<float> run(unsigned n, Signal rca, Signal opt = {}, bool optical = false, std::vector<float> *capture = nullptr, bool peakAll = false, bool captureAll = false, unsigned captureChannel = 0) {
    std::vector<float> peak(6, 0);
    for (unsigned b = 0; b < n; ++b) {
        opticalLocked = optical;
        SPDIF_SIS = optical ? SPDIF_SIS_CNEW : SPDIF_SIS_LOCKLOSS;
        for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i, ++t) {
            const float a = sinf(2 * PI * rca.hz * t / 48000), o = sinf(2 * PI * opt.hz * t / 48000);
            pack(blocks_[0], blocks_[1], i, rca.left * a);
            pack(blocks_[2], blocks_[3], i, rca.right * a);
            pack(blocks_[4], blocks_[5], i, opt.left * o);
            pack(blocks_[6], blocks_[7], i, opt.right * o);
        }
        for (unsigned i = 0; i < 8; ++i) processing.hostInputs[i] = &blocks_[i];
        processing.update();
        if (capture && (captureAll || b + 4 >= n))
            for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i)
                capture->push_back(unpack(processing.hostOutputs[2*captureChannel], processing.hostOutputs[2*captureChannel+1], i));
        if (peakAll || b + 8 >= n)
            for (unsigned ch = 0; ch < 6; ++ch)
                for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i)
                    peak[ch] = fmaxf(peak[ch], fabsf(unpack(processing.hostOutputs[2 * ch], processing.hostOutputs[2 * ch + 1], i)));
    }
    return peak;
}
static void command(const char *text) { for (const char *p = text; *p; ++p) Serial.in.push_back(*p); loop(); }
static void show(const char *what, const std::vector<float> &p) {
    std::printf("%-34s", what);
    for (float v : p) std::printf(" %8.5f", v);
    std::printf("\n");
}

#if defined(AMP_RELEASE_LEVEL)
static double distortion(const std::vector<float> &signal) {
    const unsigned n = 480; // ten exact 1 kHz cycles at 48 kHz
    const unsigned first = signal.size() - n;
    double a = 0, b = 0, mean = 0;
    for (unsigned i = 0; i < n; ++i) {
        const double phase = 2 * PI * i / 48;
        a += signal[first+i] * sin(phase);
        b += signal[first+i] * cos(phase);
        mean += signal[first+i];
    }
    a *= 2.0/n; b *= 2.0/n; mean /= n;
    double residual = 0;
    for (unsigned i = 0; i < n; ++i) {
        const double phase = 2 * PI * i / 48;
        const double d = signal[first+i] - mean - a*sin(phase) - b*cos(phase);
        residual += d*d;
    }
    return sqrt(residual/n) / (hypot(a,b)/sqrt(2.0));
}
int main() {
    setup();
    command("$IN rca\n$MUTE 0\n");
    std::vector<float> wave;
    auto p = run(50, Signal{1,1}, {}, false, &wave);
    CHECK(near(p[0], 0.550, 0.003));
    control.emitState();
    CHECK(!control.calibrated && Serial.out.find("calibrated=0") != std::string::npos);
    CHECK(distortion(wave) < 0.001); // 0 dBFS sine is scaled, never flat-topped
    command("$VOL -3\n$SAVE\n");
    Calibration absent; EEPROM.get(kCalibrationEepromAddress, absent);
    CHECK(EEPROM.writes == 1 && !calibrationValid(absent) && !control.calibrated);
    command("$VOL 0\n");
    command("$CAL 700\n");
    CHECK(!control.calibrated && control.shouldPersistCalibration());
    wave.clear(); auto q = run(50, Signal{1,1}, {}, false, &wave);
    CHECK(near(q[0]/p[0], 700.0/550.0, 0.003));
    CHECK(distortion(wave) < 0.001);
    command("$CAL 2 900\n");
    q = run(50, Signal{1,1});
    CHECK(near(q[1]/q[0], 900.0/700.0, 0.005));
    p = run(50, Signal{1,1,60});
    command("$CAL 1000\n");
    q = run(50, Signal{1,1,60});
    CHECK(near(q[5]/p[5], 1.0, 0.003)); // DAC6 is line level, not calibrated
    // Check both directions of the crossover switch at full-scale 50 Hz.
    command("$XO 200\n");
    auto highSteady = run(80, Signal{1,1,50});
    command("$XO 60\n");
    auto down = run(20, Signal{1,1,50}, {}, false, nullptr, true);
    auto lowSteady = run(80, Signal{1,1,50});
    command("$XO 200\n");
    auto up = run(20, Signal{1,1,50}, {}, false, nullptr, true);
    const float limit = 1.10f * fmaxf(highSteady[5], lowSteady[5]);
    CHECK(down[5] <= limit && up[5] <= limit);
    CHECK(down[5] <= 1.0f && up[5] <= 1.0f);
    const float speakerLimit = 1.10f * fmaxf(highSteady[0], lowSteady[0]);
    CHECK(down[0] <= speakerLimit && up[0] <= speakerLimit);
    command("$XO 200\n"); run(80, Signal{1,1,50});
    std::vector<float> rapid;
    run(2, Signal{1,1,50}, {}, false, &rapid, false, true, 5);
    for (unsigned hz : {60u, 90u, 120u, 60u}) {
        char cmd[32]; snprintf(cmd, sizeof cmd, "$XO %u\n", hz);
        command(cmd);
        run(2, Signal{1,1,50}, {}, false, &rapid, false, true, 5);
    }
    run(80, Signal{1,1,50}, {}, false, &rapid, false, true, 5);
    loop(); // service queued final target after the first fade completes
    run(80, Signal{1,1,50}, {}, false, &rapid, false, true, 5);
    CHECK(crossover == 60 && queuedCrossover == 0);
    float largestStep = 0;
    for (size_t i = 1; i < rapid.size(); ++i)
        largestStep = fmaxf(largestStep, fabsf(rapid[i] - rapid[i-1]));
    CHECK(largestStep < 0.08f); // smooth 50 Hz waveform, no >1 FS coefficient step
    for (unsigned ch = 1; ch <= 6; ++ch) {
        char cmd[24]; snprintf(cmd, sizeof cmd, "$ID %u\n", ch);
        command(cmd);
        auto id = run(40, Signal{1,1});
        for (unsigned other = 0; other < 6; ++other)
            CHECK(other + 1 == ch ? id[other] <= 0.0501f && id[other] > 0.049f : id[other] == 0);
    }
    command("$CAL 3 777\n$VOL -18\n$TRIM 2 -6\n$SAVE\n");
    CHECK(control.settings.volumeDb == -18 && control.settings.trimDb[1] == -6);
    command("$DEFAULTS\n");
    CHECK(control.calibrated && control.calibrationPermille[2] == 777 &&
        control.settings.volumeDb == 0 && control.settings.trimDb[1] == 0);
    Calibration persisted; EEPROM.get(kCalibrationEepromAddress, persisted);
    CHECK(calibrationValid(persisted) && persisted.gainPermille[2] == 777);
    command("$IN rca\n$MUTE 0\n$HELLO\n");
    for (int pin : {2, 3, 4}) {
        pinLevel[pin] = LOW; loop(); CHECK(!ampFault); // AMP_EN is low
        control.emitState(); CHECK(Serial.out.find("fault=0") != std::string::npos);
        pinLevel[pin] = HIGH;
    }
    pinLevel[0] = HIGH; // simulate a future bridge-enabled image
    for (int pin : {2, 3, 4}) {
        pinLevel[pin] = LOW; loop(); CHECK(ampFault);
        control.emitState(); CHECK(Serial.out.find("fault=1") != std::string::npos);
        auto silent = run(4, Signal{1,1});
        for (float v : silent) CHECK(v == 0);
        pinLevel[pin] = HIGH; loop(); CHECK(!ampFault);
    }
    pinLevel[0] = LOW; loop();
    command("$IN rca\n$MUTE 0\n");
    calibratedGain[0] = 2.0f; // force a cascade overshoot beyond the configured range
    q = run(50, Signal{1,1});
    CHECK(q[0] <= 1.0f && q[0] > 0.999f);
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "release path passed", failures);
    return failures ? 1 : 0;
}
#else
int main() {
    setup();
    CHECK(codecReady);
    const Signal both{0.5f, 0.5f}, leftOnly{0.5f, 0}, rightOnly{0, 0.5f};

    auto p = run(40, both); show("boot (muted), RCA in-phase", p);
    for (float v : p) CHECK(v == 0);

    command("a"); // legacy RCA, as on the original bench image
    p = run(40, both); show("legacy a, in-phase 0.5 FS 1 kHz", p);
    for (unsigned ch = 0; ch < 5; ++ch) CHECK(near(p[ch], 0.05, 0.0005)); // 0.1 bench gain x 0.5
    CHECK(p[5] < 0.0005); // sub low-pass rejects 1 kHz

    p = run(40, Signal{1.0f, 1.0f}); show("full-scale input stays bounded", p);
    for (float v : p) CHECK(v <= 0.1f + 1e-6f);

    p = run(40, leftOnly); show("mono, left only", p);
    for (unsigned ch = 0; ch < 5; ++ch) CHECK(near(p[ch], 0.025, 0.0003)); // -6.02 dB

    command("$VOL -20\n");
    p = run(40, both); show("$VOL -20", p);
    for (unsigned ch = 0; ch < 5; ++ch) CHECK(near(p[ch], 0.005, 0.00005));

    command("$VOL 0\n$TRIM 2 -6\n");
    p = run(40, both); show("$TRIM 2 -6", p);
    CHECK(near(p[1], 0.05 * 0.50119, 0.0003));
    CHECK(near(p[0], 0.05, 0.0005) && near(p[2], 0.05, 0.0005));
    command("$TRIM 2 0\n");

    command("$ROUTE stereo\n$PAIR 4 5\n");
    p = run(40, leftOnly); show("stereo 4/5, left only", p);
    CHECK(near(p[3], 0.05, 0.0005) && p[4] < 0.0001);
    for (unsigned ch = 0; ch < 3; ++ch) CHECK(near(p[ch], 0.025, 0.0003));
    p = run(40, rightOnly); show("stereo 4/5, right only", p);
    CHECK(near(p[4], 0.05, 0.0005) && p[3] < 0.0001);
    p = run(40, Signal{0.5f, 0.5f, 60}); show("stereo, 60 Hz in-phase (sub)", p);
    CHECK(p[5] > 0.04);
    command("$ROUTE mono\n");

    command("$VOL -30\n$ID 2\n");
    p = run(40, both); show("$ID 2 ignores volume", p);
    CHECK(near(p[1], 0.05, 0.001));
    for (unsigned ch : {0u, 2u, 3u, 4u, 5u}) CHECK(p[ch] == 0);

    command("$VOL 0\n$IN auto\n$MUTE 0\n");
    p = run(40, both); show("auto, no optical -> RCA", p);
    CHECK(near(p[0], 0.05, 0.0005));
    p = run(60, both, Signal{0.2f, 0.2f, 2000}, true); show("auto, optical 0.2 FS 2 kHz", p);
    CHECK(near(p[0], 0.02, 0.0003));
    p = run(40, both); show("auto, optical lost -> RCA", p);
    CHECK(near(p[0], 0.05, 0.0005));
    command("$IN opt\n");
    p = run(40, both); show("$IN opt without optical", p);
    for (float v : p) CHECK(v == 0);
    command("$MUTE 1\n");
    p = run(40, both); show("$MUTE 1", p);
    for (float v : p) CHECK(v == 0);

    CHECK(near(calibratedGain[0], 0.550, 1e-7));
    hostMillis += 300; loop();
    CHECK(display.shown.find("UNCAL") != std::string::npos);
    command("$CAL 880\n"); CHECK(near(calibratedGain[0], 0.88, 1e-7));
    command("$CAL 1001\n"); CHECK(near(calibratedGain[0], 0.88, 1e-7));
    // A crossover change during a steady signal retains IIR state, avoiding a zero-state step.
    command("a");
    run(40, Signal{0.5f, 0.5f, 120});
    const float beforeState = high[0].z1;
    CHECK(fabsf(beforeState) > 0.001f);
    command("$XO 140\n");
    CHECK(near(high[0].z1, beforeState, 1e-7));
    run(40, Signal{0.5f, 0.5f, 120});
    // Each wired active-low bridge fault must suppress all DAC outputs.
    // D0 is AMP_EN; D5 is only the sub relay and must not gate bridge faults.
    command("$HELLO\n");
    for (int pin : {2, 3, 4}) {
        pinLevel[pin] = LOW; loop(); CHECK(!ampFault);
        control.emitState(); CHECK(Serial.out.find("fault=0") != std::string::npos);
        pinLevel[pin] = HIGH;
    }
    pinLevel[5] = HIGH; pinLevel[2] = LOW; loop(); CHECK(!ampFault);
    pinLevel[2] = HIGH; pinLevel[5] = LOW;
    pinLevel[0] = HIGH; // simulate bridge-enabled release image
    for (int pin : {2, 3, 4}) {
        Serial.out.clear();
        pinLevel[pin] = LOW; loop(); CHECK(ampFault);
        control.emitState(); CHECK(Serial.out.find("fault=1") != std::string::npos);
        p = run(4, both);
        for (float v : p) CHECK(v == 0);
        pinLevel[pin] = HIGH; loop(); CHECK(!ampFault);
        run(8, both);
    }
    pinLevel[0] = LOW; loop();

    // Telemetry line keeps the original fields and order.
    Serial.out.clear();
    hostMillis += 300;
    loop();
    const std::regex telemetry(R"(codec=\d+ blocks=\d+ rate=\d+ rxErrors=\d+ bursts=\d+ overruns=\d+ shortBlocks=\d+ realigns=\d+ allocFail=\d+ displayI2C=\d+ efuseFlt=\d+ cpuMax=[\d.]+%\n)");
    CHECK(std::regex_match(Serial.out, telemetry));
    std::printf("telemetry: %s", Serial.out.c_str());
    std::printf("display:\n%s", display.shown.c_str());

    // Save, then reload from EEPROM as a reboot would.
    Serial.out.clear();
    command("$HELLO\n$TRIM 6 -4\n$LABEL 1 Kitchen\n$SAVE\n");
    CHECK(Serial.out.find("$OK SAVE\n") != std::string::npos && EEPROM.writes == 2);
    CHECK(Serial.out.find("saved=1") != std::string::npos);
    Settings stored;
    EEPROM.get(0, stored);
    Calibration storedCal; EEPROM.get(kCalibrationEepromAddress, storedCal);
    CHECK(calibrationValid(storedCal) && storedCal.gainPermille[0] == 880);
    CHECK(settingsValid(stored) && stored.trimDb[5] == -4 && !strcmp(stored.labels[0], "Kitchen"));
    std::printf("protocol output:\n%s", Serial.out.c_str());

    std::printf("%s (%d failures)\n", failures ? "FAILED" : "dsp_test passed", failures);
    return failures ? 1 : 0;
}

#endif // AMP_RELEASE_LEVEL
