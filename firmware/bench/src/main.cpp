// Line-level bring-up only. The bridge enable and sub relay stay inactive.
// Volume, trims, routing and input are controlled over USB serial by firmware/control.html
// (protocol in firmware/PROTOCOL.md). Every level stays below the fixed bench ceiling.
#include <Arduino.h>
#include <Audio.h>
#include <Wire.h>
#include <Encoder.h>
#include <Bounce.h>
#include <EEPROM.h>
#include <Adafruit_SSD1306.h>
#include "OpticalInput.h"
#include "Control.h"
#include <cmath>
#include <cstring>

static_assert(AUDIO_SAMPLE_RATE_EXACT == 48000.0f, "Build the core and Audio library for 48 kHz");
AudioInputTDM adc;
OpticalInput optical;

// Written by syncAudio() from loop(), read by the audio interrupt.
volatile Source selected = Source::quiet;
volatile bool codecReady = false;
volatile bool ampFault = false; // active-low FAULTZ on Teensy D2/D3/D4
volatile unsigned slot = 0;
#if defined(AMP_RELEASE_LEVEL)
// Signal-level test build only: AMP_EN remains low until a power-enabled image
// has been qualified with bounded fault recovery on the physical assembly.
constexpr float kBenchLevel = 1.0f;
constexpr bool kCalibrationActive = true;
#else
constexpr float kBenchLevel = 0.1f; // -20 dBFS diagnostic gain
constexpr bool kCalibrationActive = false;
#endif
volatile float calibratedGain[kSpeakers] = {0.550f, 0.550f, 0.550f, 0.550f, 0.550f}; // safe until EEPROM loads
volatile float levelTarget[kOutputs] = {kBenchLevel, kBenchLevel, kBenchLevel, kBenchLevel, kBenchLevel, kBenchLevel};
volatile bool stereoRouting = false;
volatile unsigned pairLeft = 3, pairRight = 4; // 0-based DAC indices
unsigned crossover = 120;
Encoder encoder(9, 10);
Bounce push(11, 15);
Adafruit_SSD1306 display(128, 32, &Wire1, -1, 100000, 100000);
bool displayReady = false;
bool displayConnected = false;
volatile uint32_t blocks = 0, allocationFailures = 0, opticalErrors = 0;
volatile unsigned qualifiedRate = 0;

struct Biquad {
    float b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Two cascaded second-order Butterworth sections per LR4 branch: the mono high-pass,
// the stereo preset's left and right high-passes and the mono sub low-pass.
Biquad low[2], high[2], highLeft[2], highRight[2];
Biquad oldLow[2], oldHigh[2], oldHighLeft[2], oldHighRight[2];
constexpr float kIdentificationLevel = 0.05f; // -26.02 dBFS after speaker calibration
constexpr unsigned kCrossoverFadeSamples = 2400; // 50 ms at 48 kHz
unsigned crossoverFadeRemaining = 0;
unsigned queuedCrossover = 0;
float processPair(Biquad *pair, float x) { return pair[1].process(pair[0].process(x)); }
float processBranch(Biquad *current, Biquad *previous, float x) {
    const float next = processPair(current, x);
    if (!crossoverFadeRemaining) return next;
    const float prior = processPair(previous, x);
    const float fraction = 1.0f - float(crossoverFadeRemaining) / kCrossoverFadeSamples;
    return prior + fraction * (next - prior);
}
void setCrossover(unsigned hz) {
    AudioNoInterrupts();
    if (crossoverFadeRemaining) {
        queuedCrossover = hz == crossover ? 0 : hz;
        AudioInterrupts();
        return;
    }
    queuedCrossover = 0;
    crossover = hz;
    AudioInterrupts();
    const float k = tanf(PI * hz / AUDIO_SAMPLE_RATE_EXACT);
    const float norm = 1 / (1 + sqrtf(2) * k + k * k);
    const float a1 = 2 * (k * k - 1) * norm;
    const float a2 = (1 - sqrtf(2) * k + k * k) * norm;
    const float lp = k * k * norm;
    AudioNoInterrupts();
    for (unsigned i = 0; i < 2; ++i) {
        oldLow[i] = low[i]; oldHigh[i] = high[i];
        oldHighLeft[i] = highLeft[i]; oldHighRight[i] = highRight[i];
        // Keep delay states when changing frequency; zeroing them during audio causes a step.
        low[i].b0 = lp; low[i].b1 = 2 * lp; low[i].b2 = lp; low[i].a1 = a1; low[i].a2 = a2;
        for (auto *b : {&high[i], &highLeft[i], &highRight[i]}) {
            b->b0 = norm; b->b1 = -2 * norm; b->b2 = norm; b->a1 = a1; b->a2 = a2;
        }
    }
    crossoverFadeRemaining = kCrossoverFadeSamples;
    AudioInterrupts();
}

void serviceCrossover() {
    AudioNoInterrupts();
    const unsigned queued = crossoverFadeRemaining ? 0 : queuedCrossover;
    if (queued) queuedCrossover = 0;
    AudioInterrupts();
    if (queued) setCrossover(queued);
}

bool linearPcm() {
    constexpr uint32_t errors = SPDIF_SIS_VALNOGOOD | SPDIF_SIS_SYMERR | SPDIF_SIS_BITERR |
        SPDIF_SIS_RXFIFOUNOV | SPDIF_SIS_RXFIFORESYN | SPDIF_SIS_LOCKLOSS;
    static uint32_t lastStatus = 0;
    static unsigned good = 0, priorRate = 0;
    static uint32_t priorBursts = 0, lastBurstBlock = 0;
    static bool rejectingBurst = false;
    const uint32_t bursts = optical.bursts;
    if (bursts != priorBursts) {
        priorBursts = bursts;
        lastBurstBlock = blocks;
        rejectingBurst = true; // reject the queued stream for 256 ms after each burst
    }
    const uint32_t flags = SPDIF_SIS;
    const uint32_t status = SPDIF_SRCSH;
    SPDIF_SIC = flags & (errors | SPDIF_SIS_CNEW);
    const double hz = optical.getInputFrequency();
    const unsigned rate = fabs(hz - 44100) < 440 ? 44100 : (fabs(hz - 48000) < 480 ? 48000 : 0);
    if (flags & errors) ++opticalErrors;
    // IEC channel-status bit 1 is received in bit 22 of Rx C-channel high.
    if (rejectingBurst && blocks - lastBurstBlock >= 96) rejectingBurst = false;
    if (rejectingBurst || !rate || rate != priorRate || !optical.isLocked() || (flags & errors) || (status & (1u << 22))) {
        good = 0;
    } else if (flags & SPDIF_SIS_CNEW) {
        if (good < 8) ++good;
        lastStatus = blocks;
    }
    priorRate = rate;
    if (blocks - lastStatus > 8) good = 0;
    qualifiedRate = good >= 8 ? rate : 0;
    return qualifiedRate != 0;
}

class BenchAudio : public AudioStream {
public:
    BenchAudio() : AudioStream(8, inputs) {}
    void update() override {
        ++blocks;
        audio_block_t *in[8], *out[12] = {};
        for (unsigned i = 0; i < 8; ++i) in[i] = receiveReadOnly(i);
        const bool valid = linearPcm();
        const bool opticalReady = valid && in[4] && in[5] && in[6] && in[7];
        // Auto plays qualified optical PCM when present, otherwise RCA.
        const Source chosen = selected;
        const Source mode = chosen == Source::automatic ? (opticalReady ? Source::toslink : Source::rca) : chosen;
        const bool stereo = stereoRouting;
        const unsigned left = pairLeft, right = pairRight;
        float target[kOutputs];
        for (unsigned ch = 0; ch < kOutputs; ++ch) target[ch] = levelTarget[ch];
        if (!opticalReady || mode != Source::toslink) delayedBlocks = 0;
        const bool canPlay = codecReady && !ampFault && (mode == Source::identification ||
            (mode == Source::rca && in[0] && in[1] && in[2] && in[3]) ||
            (mode == Source::toslink && opticalReady && delayedBlocks == delayLength));
        if (!canPlay || mode != priorMode || stereo != priorStereo ||
            (mode == Source::identification && slot != priorSlot)) {
            fade = 0;
            for (unsigned ch = 0; ch < kOutputs; ++ch) level[ch] = target[ch];
            for (auto *branch : {high, highLeft, highRight, low, oldHigh, oldHighLeft, oldHighRight, oldLow})
                for (unsigned s = 0; s < 2; ++s) branch[s].z1 = branch[s].z2 = 0;
        }
        priorMode = mode;
        priorSlot = slot;
        priorStereo = stereo;
        bool haveOutputs = true;
        for (auto &b : out) {
            b = allocate();
            if (!b) { haveOutputs = false; ++allocationFailures; break; }
        }
        if (haveOutputs) {
            for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
                float l = 0, r = 0;
                if (mode == Source::rca && canPlay) {
                    l = adcSample(in[0], in[1], i);
                    r = adcSample(in[2], in[3], i);
                }
                if (mode == Source::toslink && opticalReady) {
                    if (canPlay) { l = pendingLeft[delayIndex][i]; r = pendingRight[delayIndex][i]; }
                    pendingLeft[delayIndex][i] = adcSample(in[4], in[5], i);
                    pendingRight[delayIndex][i] = adcSample(in[6], in[7], i);
                }
                const float mono = 0.5f * (l + r);
                const float satellite = processBranch(high, oldHigh, mono);
                const float sub = processBranch(low, oldLow, mono);
                const float satLeft = processBranch(highLeft, oldHighLeft, l);
                const float satRight = processBranch(highRight, oldHighRight, r);
                const float tone = mode == Source::identification ? sinf(2 * PI * phase / 480) : 0;
                phase = (phase + 1) % 480; // 100 Hz at 48 kHz
                if (crossoverFadeRemaining) --crossoverFadeRemaining;
                if (canPlay) fade = fminf(1.0f, fade + 1.0f / 480);
                for (unsigned ch = 0; ch < 6; ++ch) {
                    // Volume and trim changes slew at most one bench level per 10 ms.
                    level[ch] += fmaxf(-kBenchLevel / 480, fminf(kBenchLevel / 480, target[ch] - level[ch]));
                    float sample = ch == 5 ? sub : satellite;
                    if (stereo && ch == left) sample = satLeft;
                    if (stereo && ch == right) sample = satRight;
                    float gain = level[ch];
                    if (mode == Source::identification) {
                        sample = ch == slot ? tone : 0;
                        gain = kIdentificationLevel; // quiet identification, ignores owner volume and trims
                    }
                    // Calibrate only speaker DACs. Keep the sub line output unscaled.
                    // Final saturation protects the 24-bit conversion from IIR overshoot.
                    const float scaled = fade * gain * sample * (kCalibrationActive && ch < 5 && mode != Source::identification ? calibratedGain[ch] : 1.0f);
                    const float limited = canPlay ? fmaxf(-1.0f, fminf(1.0f, scaled)) : 0;
                    const int32_t word = lrintf(limited * 8388607.0f);
                    out[2 * ch]->data[i] = static_cast<uint32_t>(word) >> 8;
                    out[2 * ch + 1]->data[i] = static_cast<uint32_t>(word) << 8;
                }
            }
            for (unsigned i = 0; i < 12; ++i) transmit(out[i], i);
            if (mode == Source::toslink && opticalReady) {
                delayIndex = (delayIndex + 1) % delayLength;
                if (delayedBlocks < delayLength) ++delayedBlocks;
            }
        }
        for (auto *b : out) if (b) release(b);
        for (auto *b : in) if (b) release(b);
    }
private:
    float fade = 0, level[kOutputs] = {};
    Source priorMode = Source::quiet;
    unsigned priorSlot = 0;
    bool priorStereo = false;
    audio_block_t *inputs[8];
    static constexpr unsigned delayLength = 4;
    float pendingLeft[delayLength][AUDIO_BLOCK_SAMPLES] = {};
    float pendingRight[delayLength][AUDIO_BLOCK_SAMPLES] = {};
    unsigned delayedBlocks = 0, delayIndex = 0, phase = 0;
    static float adcSample(audio_block_t *msb, audio_block_t *lsb, unsigned i) {
        const int32_t sample = int32_t(msb->data[i]) * 256 + (uint16_t(lsb->data[i]) >> 8);
        return sample / 8388608.0f;
    }
} processing;
AudioOutputTDM dac;

// Each physical 32-clock slot is exposed by PJRC as two 16-bit streams.
void connectStreams() {
    for (unsigned lane = 0; lane < 4; ++lane) new AudioConnection(adc, lane, processing, lane);
    for (unsigned ch = 0; ch < 4; ++ch) new AudioConnection(optical, ch, processing, ch + 4);
    for (unsigned lane = 0; lane < 12; ++lane) new AudioConnection(processing, lane, dac, lane);
}

void emitLine(const char *line) {
    if (!Serial) return;
    Serial.print(line);
    Serial.print('\n');
}
Controller control(emitLine);
uint32_t syncedChanges = ~0u;

// Copy the controller's state to the audio interrupt.
void syncAudio() {
    syncedChanges = control.changes;
    const Settings &s = control.settings;
    const float master = powf(10, s.volumeDb / 20.0f);
    float targets[kOutputs];
    for (unsigned ch = 0; ch < kOutputs; ++ch)
        targets[ch] = fminf(kBenchLevel, kBenchLevel * master * powf(10, s.trimDb[ch] / 20.0f));
    if (s.crossover != crossover || queuedCrossover) setCrossover(s.crossover);
    AudioNoInterrupts();
    for (unsigned ch = 0; ch < kOutputs; ++ch) levelTarget[ch] = targets[ch];
    for (unsigned ch = 0; ch < kSpeakers; ++ch)
        calibratedGain[ch] = constrain(control.calibrationPermille[ch] / 1000.0f,
            kCeilingMinPermille / 1000.0f, kCeilingMaxPermille / 1000.0f);
    stereoRouting = s.routing == uint8_t(Routing::stereo);
    pairLeft = s.pairLeft - 1;
    pairRight = s.pairRight - 1;
    slot = control.slot;
    selected = control.source;
    AudioInterrupts();
}

void saveSettings() {
    Settings s = control.settings;
    s.checksum = settingsChecksum(s);
    const Calibration cal = makeCalibration(control.calibrationPermille);
    EEPROM.put(0, s);
    if (control.shouldPersistCalibration()) EEPROM.put(kCalibrationEepromAddress, cal);
    Settings check;
    EEPROM.get(0, check);
    control.settings.checksum = s.checksum;
    Calibration calCheck;
    if (control.shouldPersistCalibration()) EEPROM.get(kCalibrationEepromAddress, calCheck);
    control.markSaved(memcmp(&check, &s, sizeof s) == 0 &&
        (!control.shouldPersistCalibration() || memcmp(&calCheck, &cal, sizeof cal) == 0));
}

bool configureCodec() {
    constexpr uint8_t address = 0x44;
    constexpr uint8_t regs[][2] = {
        {0x40, 0xc1}, {0x41, 0x06}, {0x42, 0x80}, // single rate, I2S TDM slave, DAC7/8 off
        {0x50, 0x01}, {0x51, 0x06}, {0x52, 0x60}, {0x53, 0x3f} // ADC1/2 single-ended
    };
    for (const auto &reg : regs) {
        Wire.beginTransmission(address);
        Wire.write(reg, 2);
        if (Wire.endTransmission()) return false;
        Wire.beginTransmission(address);
        Wire.write(reg[0]);
        if (Wire.endTransmission(false) || Wire.requestFrom(address, uint8_t(1)) != 1 ||
            Wire.read() != reg[1]) return false;
    }
    return true;
}

void setup() {
    // Set the GPIO latches before enabling the output drivers.
    digitalWriteFast(0, LOW);
    digitalWriteFast(1, HIGH);
    digitalWriteFast(5, LOW);
    digitalWriteFast(6, LOW);
    for (const auto pin : {0, 1, 5, 6}) pinMode(pin, OUTPUT);
    pinMode(11, INPUT_PULLUP);
    for (const auto pin : {2, 3, 4}) pinMode(pin, INPUT_PULLUP); // U1/U2/U3 FAULTZ
    pinMode(12, INPUT_PULLUP); // TPS26631 active-low FLT (EFUSE_FLT)
    Serial.begin(115200);
    AudioMemory(96);
    connectStreams();
    Settings stored;
    EEPROM.get(0, stored);
    control.load(stored); // saved trims, labels, crossover and routing; boots muted
    Calibration storedCal;
    EEPROM.get(kCalibrationEepromAddress, storedCal);
    control.loadCalibration(storedCal);
    setCrossover(control.settings.crossover);
    syncAudio();
    Wire.begin();
    Wire1.begin(); // front panel SDA1=D17, SCL1=D16
    Wire1.setClock(100000);
    delay(10);
    digitalWrite(6, HIGH);
    delay(10);
    codecReady = configureCodec();
    Wire1.beginTransmission(0x3c);
    if (Wire1.endTransmission() == 0) {
        displayReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3c, false, false);
        displayConnected = displayReady;
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
    }
}

void loop() {
    // Bench SDZ is held low; FAULTZ is undefined in that condition and must not mute line tests.
    ampFault = digitalReadFast(0) == HIGH &&
        (digitalReadFast(2) == LOW || digitalReadFast(3) == LOW || digitalReadFast(4) == LOW);
    control.setFault(ampFault);
    if (push.update() && push.fallingEdge()) control.pushButton();
    static long priorPosition = 0;
    const long position = encoder.read() / 4;
    if (position != priorPosition) {
        control.encoderStep(position > priorPosition ? 1 : -1);
        priorPosition = position;
    }
    // Single characters keep their bench meaning; '$' starts a protocol line.
    while (Serial.available()) control.receive(char(Serial.read()), millis());
    if (control.saveRequested) saveSettings();
    if (control.changes != syncedChanges) syncAudio();
    serviceCrossover();
    control.poll();
    static elapsedMillis interval;
    if (interval >= 250) {
        interval = 0;
        Wire1.beginTransmission(0x3c);
        const unsigned displayStatus = Wire1.endTransmission();
        if (displayStatus != 0) {
            displayConnected = false;
        } else {
            if (!displayConnected) {
                displayReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3c, false, false);
                displayConnected = displayReady;
                display.setTextSize(1);
                display.setTextColor(SSD1306_WHITE);
            }
            if (displayReady) {
                const char *modes[] = {"Mute", "Identify DAC", "Stereo RCA", "Optical PCM", nullptr};
                const Settings &s = control.settings;
                display.clearDisplay();
                display.setCursor(0, 0);
                if (selected == Source::automatic) display.println(qualifiedRate ? "Auto: Optical PCM" : "Auto: Stereo RCA");
                else display.println(modes[static_cast<unsigned>(selected)]);
                display.printf("DAC %u     LR4 %u Hz\n", slot + 1, crossover);
                display.printf("PCM %u  %s\n", qualifiedRate,
                    ampFault ? "FAULT" : (!control.calibrated ? "UNCAL" : (codecReady ? "codec OK" : "ERROR")));
                if (s.routing == uint8_t(Routing::stereo))
                    display.printf("Vol %d dB  St %u/%u%s\n", int(s.volumeDb), unsigned(s.pairLeft), unsigned(s.pairRight), control.saved() ? "" : " *");
                else
                    display.printf("Vol %d dB  Mono%s\n", int(s.volumeDb), control.saved() ? "" : " *");
                display.display();
            }
        }
        const unsigned efuseFlt = digitalReadFast(12) == LOW ? 1u : 0u;
        if (Serial) Serial.printf("codec=%u blocks=%lu rate=%u rxErrors=%lu bursts=%lu overruns=%lu shortBlocks=%lu realigns=%lu allocFail=%lu displayI2C=%u efuseFlt=%u cpuMax=%.1f%%\n",
            unsigned(codecReady), blocks, qualifiedRate, opticalErrors, optical.bursts, optical.overruns, optical.shortBlocks, optical.realignments, allocationFailures,
            displayStatus, efuseFlt, AudioProcessorUsageMax());
    }
}
