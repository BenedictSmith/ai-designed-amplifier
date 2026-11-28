// Control state and the line-based serial protocol shared with firmware/control.html.
// Pure C++ (no Arduino headers) so the same code builds on the host for tests.
// The protocol is specified in firmware/PROTOCOL.md.
#pragma once
#include <cstddef>
#include <cstdint>

enum class Source : uint8_t { quiet, identification, rca, toslink, automatic };

constexpr unsigned kOutputs = 6;
constexpr unsigned kSpeakers = 5;      // SPK 1-5 and Sub
constexpr unsigned kLabelSize = 16;   // 15 characters plus terminator
constexpr int kVolumeMinDb = -60, kVolumeMaxDb = 0;
constexpr int kTrimMinDb = -30, kTrimMaxDb = 0;
constexpr unsigned kCrossoverMin = 60, kCrossoverMax = 200, kCrossoverStep = 10;
constexpr unsigned kProtocolVersion = 1;
constexpr unsigned kCeilingMinPermille = 550, kCeilingDefaultPermille = 762, kCeilingMaxPermille = 1000;

enum class Routing : uint8_t { mono, stereo };

// Stored in EEPROM by $SAVE. Bump kSettingsVersion if the layout changes.
struct Settings {
    uint32_t magic;
    uint16_t version;
    int8_t volumeDb;            // 0 dB = the bench ceiling (-20 dBFS)
    int8_t trimDb[kOutputs];
    uint8_t routing;            // Routing
    uint8_t pairLeft, pairRight; // 1-5, speakers carrying L/R in the stereo preset
    uint8_t input;              // Source::automatic, ::rca or ::toslink
    uint16_t crossover;         // Hz
    char labels[kOutputs][kLabelSize];
    uint32_t checksum;
};

constexpr uint32_t kSettingsMagic = 0x43414d50; // "CAMP"
constexpr uint16_t kSettingsVersion = 3;

// Independent calibration EEPROM record at a fixed address, retained across settings version bumps.
struct Calibration {
    uint32_t magic;
    uint16_t version;
    uint16_t gainPermille[kSpeakers];
    uint32_t checksum;
};
constexpr int kCalibrationEepromAddress = 256;
constexpr uint32_t kCalibrationMagic = 0x43414c31; // CAL1
constexpr uint16_t kCalibrationVersion = 2;
Calibration makeCalibration(unsigned gainPermille);
Calibration makeCalibration(const uint16_t gains[kSpeakers]);
bool calibrationValid(const Calibration &c);

void defaultSettings(Settings &s);
uint32_t settingsChecksum(const Settings &s);
bool settingsValid(const Settings &s);   // magic, version, checksum and ranges

// Receives each complete output line, without the newline.
using EmitFn = void (*)(const char *line);

class Controller {
public:
    explicit Controller(EmitFn emit);

    // Feed one received byte. Bytes outside a '$' line keep their legacy meaning.
    void receive(char c, uint32_t nowMs);
    void encoderStep(int direction);
    void pushButton();
    // Call from loop(): emits $STATE after any change once a host has sent $HELLO.
    void poll();

    void load(const Settings &stored);
    void loadCalibration(const Calibration &stored);      // boot: apply stored settings, stay muted
    void markSaved(bool ok);
    void setFault(bool asserted);                // after the EEPROM write requested by $SAVE

    Settings settings{};
    Source source = Source::quiet;
    unsigned slot = 0;                      // identification DAC, 0-5
    bool saveRequested = false;
    bool fault = false;
    bool calibrated = false;               // valid saved technician calibration
    uint16_t calibrationPermille[kSpeakers] = {kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille};
    uint32_t changes = 0;                   // increments on every state change

    bool saved() const;
    bool shouldPersistCalibration() const { return calibrated || calibrationEdited_; }
    void emitState();
    void emitLabels();

private:
    void legacy(char c);
    void handleLine(char *line);
    void selectInput(Source s);
    void setCrossover(unsigned hz);
    void touch() { ++changes; }
    void reply(const char *fmt, ...);
    EmitFn emit_;
    char line_[72] = {};
    size_t length_ = 0;
    bool inLine_ = false, overflow_ = false;
    uint32_t lineStartMs_ = 0;
    bool hostActive_ = false;
    uint32_t emittedChanges_ = 0;
    Settings stored_{};
    uint16_t storedCalibration_[kSpeakers] = {kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille, kCeilingDefaultPermille};
    bool calibrationEdited_ = false;
};

const char *sourceName(Source s);
