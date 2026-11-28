#include "Control.h"
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
const char *const kDefaultLabels[kOutputs] = {"SPK 1", "SPK 2", "SPK 3", "SPK 4", "SPK 5", "Sub"};

bool parseInt(const char *text, long &value) {
    if (!text || !*text) return false;
    char *end = nullptr;
    value = strtol(text, &end, 10);
    return end && *end == '\0';
}

bool printable(const char *text) {
    for (; *text; ++text) if (*text < 0x20 || *text > 0x7e) return false;
    return true;
}

bool crossoverValid(long hz) {
    return hz >= long(kCrossoverMin) && hz <= long(kCrossoverMax) && hz % kCrossoverStep == 0;
}

bool playable(Source s) {
    return s == Source::rca || s == Source::toslink || s == Source::automatic;
}

void setLabel(Settings &s, unsigned i, const char *text) {
    memset(s.labels[i], 0, kLabelSize);
    strncpy(s.labels[i], *text ? text : kDefaultLabels[i], kLabelSize - 1);
}

bool sameSettings(const Settings &a, const Settings &b) {
    if (a.volumeDb != b.volumeDb || a.routing != b.routing || a.pairLeft != b.pairLeft ||
        a.pairRight != b.pairRight || a.input != b.input || a.crossover != b.crossover) return false;
    for (unsigned i = 0; i < kOutputs; ++i)
        if (a.trimDb[i] != b.trimDb[i] || strncmp(a.labels[i], b.labels[i], kLabelSize) != 0) return false;
    return true;
}
} // namespace

const char *sourceName(Source s) {
    switch (s) {
    case Source::quiet: return "mute";
    case Source::identification: return "id";
    case Source::rca: return "rca";
    case Source::toslink: return "opt";
    case Source::automatic: return "auto";
    }
    return "?";
}

void defaultSettings(Settings &s) {
    memset(&s, 0, sizeof s);
    s.magic = kSettingsMagic;
    s.version = kSettingsVersion;
    s.volumeDb = 0;
    s.routing = uint8_t(Routing::mono);
    s.pairLeft = 4;
    s.pairRight = 5;
    s.input = uint8_t(Source::automatic);
    s.crossover = 120;
    for (unsigned i = 0; i < kOutputs; ++i) setLabel(s, i, "");
    s.checksum = settingsChecksum(s);
}

uint32_t settingsChecksum(const Settings &s) {
    const auto *bytes = reinterpret_cast<const uint8_t *>(&s);
    uint32_t hash = 2166136261u; // FNV-1a over every byte before the checksum
    for (size_t i = 0; i < offsetof(Settings, checksum); ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

Calibration makeCalibration(const uint16_t gains[kSpeakers]) {
    Calibration c{};
    c.magic = kCalibrationMagic; c.version = kCalibrationVersion;
    for (unsigned i = 0; i < kSpeakers; ++i) c.gainPermille[i] = gains[i];
    const auto *bytes = reinterpret_cast<const uint8_t *>(&c);
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < offsetof(Calibration, checksum); ++i) hash = (hash ^ bytes[i]) * 16777619u;
    c.checksum = hash;
    return c;
}

Calibration makeCalibration(unsigned gainPermille) {
    const uint16_t gains[kSpeakers] = {uint16_t(gainPermille), uint16_t(gainPermille), uint16_t(gainPermille), uint16_t(gainPermille), uint16_t(gainPermille)};
    return makeCalibration(gains);
}

bool calibrationValid(const Calibration &c) {
    if (c.magic != kCalibrationMagic || c.version != kCalibrationVersion) return false;
    for (unsigned i = 0; i < kSpeakers; ++i)
        if (c.gainPermille[i] < kCeilingMinPermille || c.gainPermille[i] > kCeilingMaxPermille) return false;
    return c.checksum == makeCalibration(c.gainPermille).checksum;
}

bool settingsValid(const Settings &s) {
    if (s.magic != kSettingsMagic || s.version != kSettingsVersion || s.checksum != settingsChecksum(s)) return false;
    if (s.volumeDb < kVolumeMinDb || s.volumeDb > kVolumeMaxDb) return false;
    for (auto t : s.trimDb) if (t < kTrimMinDb || t > kTrimMaxDb) return false;
    if (s.routing > uint8_t(Routing::stereo)) return false;
    if (s.pairLeft < 1 || s.pairLeft > 5 || s.pairRight < 1 || s.pairRight > 5 || s.pairLeft == s.pairRight) return false;
    if (!playable(Source(s.input))) return false;
    if (!crossoverValid(s.crossover)) return false;
    for (const auto &label : s.labels)
        if (memchr(label, 0, kLabelSize) == nullptr || !printable(label)) return false;
    return true;
}

Controller::Controller(EmitFn emit) : emit_(emit) {
    defaultSettings(settings);
    stored_ = settings;
    stored_.volumeDb = 1; // nothing stored yet: report saved=0 until load() or a save
}

void Controller::load(const Settings &stored) {
    if (settingsValid(stored)) {
        settings = stored;
        stored_ = stored;
    } else {
        defaultSettings(settings);
    }
    source = Source::quiet; // always boot muted
    touch();
}

void Controller::loadCalibration(const Calibration &stored) {
    const bool valid = calibrationValid(stored);
    calibrated = valid;
    calibrationEdited_ = false;
    for (unsigned i = 0; i < kSpeakers; ++i) {
        calibrationPermille[i] = valid ? stored.gainPermille[i] : kCeilingMinPermille;
        storedCalibration_[i] = valid ? stored.gainPermille[i] : 0;
    }
    touch();
}

void Controller::setFault(bool asserted) {
    if (fault != asserted) { fault = asserted; touch(); }
}

void Controller::markSaved(bool ok) {
    saveRequested = false;
    if (ok) {
        stored_ = settings;
        calibrated = shouldPersistCalibration();
        calibrationEdited_ = false;
        for (unsigned i = 0; i < kSpeakers; ++i) storedCalibration_[i] = calibrationPermille[i];
        reply("$OK SAVE");
    } else {
        reply("$ERR SAVE write-failed");
    }
    touch();
}

bool Controller::saved() const {
    if (!sameSettings(settings, stored_)) return false;
    for (unsigned i = 0; i < kSpeakers; ++i)
        if (calibrationPermille[i] != storedCalibration_[i]) return false;
    return true;
}

void Controller::reply(const char *fmt, ...) {
    char text[224];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    if (emit_) emit_(text);
}

void Controller::emitState() {
    const auto &s = settings;
    reply("$STATE src=%s in=%s mute=%u id=%u vol=%d xo=%u route=%s pair=%u,%u trim=%d,%d,%d,%d,%d,%d cal=%u,%u,%u,%u,%u calibrated=%u fault=%u saved=%u",
        sourceName(source), sourceName(Source(s.input)), unsigned(source == Source::quiet),
        source == Source::identification ? slot + 1 : 0u, int(s.volumeDb), unsigned(s.crossover),
        s.routing == uint8_t(Routing::stereo) ? "stereo" : "mono", unsigned(s.pairLeft), unsigned(s.pairRight),
        int(s.trimDb[0]), int(s.trimDb[1]), int(s.trimDb[2]), int(s.trimDb[3]), int(s.trimDb[4]), int(s.trimDb[5]), unsigned(calibrationPermille[0]), unsigned(calibrationPermille[1]), unsigned(calibrationPermille[2]), unsigned(calibrationPermille[3]), unsigned(calibrationPermille[4]), unsigned(calibrated), unsigned(fault),
        unsigned(saved()));
    emittedChanges_ = changes;
}

void Controller::emitLabels() {
    for (unsigned i = 0; i < kOutputs; ++i) reply("$LABEL %u %s", i + 1, settings.labels[i]);
}

void Controller::poll() {
    if (hostActive_ && changes != emittedChanges_) emitState();
}

void Controller::receive(char c, uint32_t nowMs) {
    if (inLine_ && nowMs - lineStartMs_ > 1000) inLine_ = false; // abandon a stalled partial line
    if (c == '$') { // (re)start a protocol line
        inLine_ = true;
        overflow_ = false;
        length_ = 0;
        lineStartMs_ = nowMs;
        return;
    }
    if (!inLine_) { legacy(c); return; }
    if (c == '\r' || c == '\n') {
        inLine_ = false;
        line_[length_] = '\0';
        if (overflow_) reply("$ERR LINE too-long");
        else handleLine(line_);
        return;
    }
    if (length_ + 1 < sizeof line_) line_[length_++] = c;
    else overflow_ = true;
}

void Controller::selectInput(Source s) {
    settings.input = uint8_t(s);
    source = s;
    touch();
}

void Controller::setCrossover(unsigned hz) {
    settings.crossover = uint16_t(hz);
    touch();
}

void Controller::legacy(char c) {
    if (c >= '1' && c <= '6') {
        slot = unsigned(c - '1');
        source = Source::identification;
        touch();
    }
    if (c == 'a') selectInput(Source::rca);
    if (c == 'o') selectInput(Source::toslink);
    if (c == 'm') { source = Source::quiet; touch(); }
    if (c == 'l' || c == 'c' || c == 'h') setCrossover(c == 'l' ? 60 : (c == 'h' ? 200 : 120));
}

void Controller::encoderStep(int direction) {
    direction = direction > 0 ? 1 : -1;
    if (source == Source::identification) {
        slot = unsigned((int(slot) + direction + 6) % 6);
        touch();
    } else {
        long hz = long(settings.crossover) + long(kCrossoverStep) * direction;
        if (hz < long(kCrossoverMin)) hz = kCrossoverMin;
        if (hz > long(kCrossoverMax)) hz = kCrossoverMax;
        setCrossover(unsigned(hz));
    }
}

void Controller::pushButton() {
    // Cycles mute, identification, RCA and optical, as on the original bench image.
    switch (source) {
    case Source::quiet: source = Source::identification; touch(); break;
    case Source::identification: selectInput(Source::rca); break;
    case Source::rca: selectInput(Source::toslink); break;
    case Source::toslink:
    case Source::automatic: source = Source::quiet; touch(); break;
    }
}

void Controller::handleLine(char *line) {
    // Tokenise: COMMAND [arg1] [rest-of-line]
    while (*line == ' ') ++line;
    char *cmd = line;
    while (*line && *line != ' ') { *line = char(toupper(static_cast<unsigned char>(*line))); ++line; }
    if (*line) *line++ = '\0';
    while (*line == ' ') ++line;
    char *arg1 = line;
    while (*line && *line != ' ') ++line;
    char *arg2 = line;              // remainder of the line (a LABEL may contain spaces)
    if (*arg2) { *arg2++ = '\0'; while (*arg2 == ' ') ++arg2; }
    // Trim trailing spaces from arg2.
    for (size_t n = strlen(arg2); n && arg2[n - 1] == ' '; --n) arg2[n - 1] = '\0';
    long a = 0, b = 0;

    if (!*cmd) { reply("$ERR LINE empty"); return; }
    if (!strcmp(cmd, "HELLO")) {
        hostActive_ = true;
        reply("$HELLO proto=%u fw=rev-d-bench outputs=%u", kProtocolVersion, kOutputs);
        emitState();
        emitLabels();
        return;
    }
    if (!strcmp(cmd, "GET")) { emitState(); emitLabels(); return; }
    if (!strcmp(cmd, "VOL")) {
        if (!parseInt(arg1, a) || a < kVolumeMinDb || a > kVolumeMaxDb) { reply("$ERR VOL range"); return; }
        settings.volumeDb = int8_t(a);
        touch();
        reply("$OK VOL %ld", a);
        return;
    }
    if (!strcmp(cmd, "MUTE")) {
        if (!parseInt(arg1, a) || (a != 0 && a != 1)) { reply("$ERR MUTE range"); return; }
        if (a) source = Source::quiet;
        else if (!playable(source)) source = Source(settings.input);
        touch();
        reply("$OK MUTE %ld", a);
        return;
    }
    if (!strcmp(cmd, "TRIM")) {
        if (!parseInt(arg1, a) || a < 1 || a > long(kOutputs)) { reply("$ERR TRIM channel"); return; }
        if (!parseInt(arg2, b) || b < kTrimMinDb || b > kTrimMaxDb) { reply("$ERR TRIM range"); return; }
        settings.trimDb[a - 1] = int8_t(b);
        touch();
        reply("$OK TRIM %ld %ld", a, b);
        return;
    }
    if (!strcmp(cmd, "LABEL")) {
        if (!parseInt(arg1, a) || a < 1 || a > long(kOutputs)) { reply("$ERR LABEL channel"); return; }
        if (strlen(arg2) >= kLabelSize) { reply("$ERR LABEL too-long"); return; }
        if (!printable(arg2)) { reply("$ERR LABEL characters"); return; }
        setLabel(settings, unsigned(a - 1), arg2);
        touch();
        reply("$LABEL %ld %s", a, settings.labels[a - 1]);
        return;
    }
    if (!strcmp(cmd, "CAL")) {
        if (*arg2) {
            if (!parseInt(arg1, a) || a < 1 || a > long(kSpeakers)) { reply("$ERR CAL channel"); return; }
            if (!parseInt(arg2, b) || b < long(kCeilingMinPermille) || b > long(kCeilingMaxPermille)) { reply("$ERR CAL range"); return; }
            calibrationPermille[a - 1] = uint16_t(b);
            calibrationEdited_ = true;
            touch(); reply("$OK CAL %ld %ld", a, b);
        } else {
            if (!parseInt(arg1, a) || a < long(kCeilingMinPermille) || a > long(kCeilingMaxPermille)) { reply("$ERR CAL range"); return; }
            for (auto &gain : calibrationPermille) gain = uint16_t(a);
            calibrationEdited_ = true;
            touch(); reply("$OK CAL %ld", a);
        }
        return;
    }
    if (!strcmp(cmd, "XO")) {
        if (!parseInt(arg1, a) || !crossoverValid(a)) { reply("$ERR XO range"); return; }
        setCrossover(unsigned(a));
        reply("$OK XO %ld", a);
        return;
    }
    if (!strcmp(cmd, "ROUTE")) {
        for (char *p = arg1; *p; ++p) *p = char(tolower(static_cast<unsigned char>(*p)));
        if (!strcmp(arg1, "mono")) settings.routing = uint8_t(Routing::mono);
        else if (!strcmp(arg1, "stereo")) settings.routing = uint8_t(Routing::stereo);
        else { reply("$ERR ROUTE value"); return; }
        touch();
        reply("$OK ROUTE %s", arg1);
        return;
    }
    if (!strcmp(cmd, "PAIR")) {
        if (!parseInt(arg1, a) || !parseInt(arg2, b) || a < 1 || a > 5 || b < 1 || b > 5 || a == b) {
            reply("$ERR PAIR range");
            return;
        }
        settings.pairLeft = uint8_t(a);
        settings.pairRight = uint8_t(b);
        touch();
        reply("$OK PAIR %ld %ld", a, b);
        return;
    }
    if (!strcmp(cmd, "IN")) {
        for (char *p = arg1; *p; ++p) *p = char(tolower(static_cast<unsigned char>(*p)));
        Source s;
        if (!strcmp(arg1, "auto")) s = Source::automatic;
        else if (!strcmp(arg1, "rca")) s = Source::rca;
        else if (!strcmp(arg1, "opt")) s = Source::toslink;
        else { reply("$ERR IN value"); return; }
        settings.input = uint8_t(s);
        if (source != Source::quiet) source = s; // selecting an input keeps mute as it is
        touch();
        reply("$OK IN %s", arg1);
        return;
    }
    if (!strcmp(cmd, "ID")) {
        if (!parseInt(arg1, a) || a < 1 || a > long(kOutputs)) { reply("$ERR ID channel"); return; }
        slot = unsigned(a - 1);
        source = Source::identification;
        touch();
        reply("$OK ID %ld", a);
        return;
    }
    if (!strcmp(cmd, "SAVE")) { saveRequested = true; return; } // main writes EEPROM, then markSaved()
    if (!strcmp(cmd, "DEFAULTS")) {
        defaultSettings(settings);
        if (playable(source)) source = Source(settings.input);
        touch();
        reply("$OK DEFAULTS");
        emitLabels();
        return;
    }
    reply("$ERR %s unknown", cmd);
}
