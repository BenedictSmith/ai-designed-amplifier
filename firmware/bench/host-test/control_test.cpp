// Host test for the serial control protocol (firmware/PROTOCOL.md).
// Build and run: firmware/bench/host-test/run.sh
#include "../src/Control.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static std::vector<std::string> out;
static void capture(const char *line) { out.push_back(line); }
static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static uint32_t now = 0;
static void send(Controller &c, const char *text) { for (const char *p = text; *p; ++p) c.receive(*p, now); c.poll(); }
static bool has(const std::string &line) { for (auto &l : out) if (l == line) return true; return false; }
static std::string lastState() { for (auto it = out.rbegin(); it != out.rend(); ++it) if (it->rfind("$STATE", 0) == 0) return *it; return ""; }
static bool stateHas(const char *kv) { std::string s = lastState() + " "; return s.find(std::string(" ") + kv + " ") != std::string::npos; }

int main() {
    Settings blank{};
    Controller c(capture);
    c.load(blank); // invalid EEPROM -> defaults, muted
    c.loadCalibration(Calibration{}); // absent record -> safe minimum, visibly uncalibrated
    CHECK(c.source == Source::quiet);
    CHECK(c.settings.crossover == 120 && c.settings.volumeDb == 0 && !c.saved());
    CHECK(!strcmp(c.settings.labels[5], "Sub"));

    // Legacy single characters, no output before $HELLO.
    send(c, "a"); CHECK(c.source == Source::rca && c.settings.input == uint8_t(Source::rca));
    send(c, "o"); CHECK(c.source == Source::toslink);
    send(c, "3"); CHECK(c.source == Source::identification && c.slot == 2);
    send(c, "l"); CHECK(c.settings.crossover == 60);
    send(c, "h"); CHECK(c.settings.crossover == 200);
    send(c, "c"); CHECK(c.settings.crossover == 120);
    send(c, "m\r\n"); CHECK(c.source == Source::quiet);
    CHECK(out.empty());

    // A command without $HELLO still gets its reply but no pushed state.
    send(c, "$VOL -20\n"); CHECK(has("$OK VOL -20") && c.settings.volumeDb == -20);
    CHECK(lastState().empty());

    send(c, "$HELLO\n");
    CHECK(has("$HELLO proto=1 fw=rev-d-bench outputs=6"));
    CHECK(stateHas("src=mute") && stateHas("in=opt") && stateHas("vol=-20") && stateHas("mute=1"));
    CHECK(has("$LABEL 6 Sub"));

    out.clear();
    send(c, "$vol -61\n"); CHECK(has("$ERR VOL range") && c.settings.volumeDb == -20);
    send(c, "$VOL 1\n"); CHECK(has("$ERR VOL range"));
    send(c, "$VOL x\n"); CHECK(c.settings.volumeDb == -20);
    send(c, "$VOL -60\r\n"); CHECK(c.settings.volumeDb == -60 && stateHas("vol=-60"));

    send(c, "$TRIM 3 -6\n"); CHECK(c.settings.trimDb[2] == -6 && stateHas("trim=0,0,-6,0,0,0"));
    send(c, "$TRIM 7 0\n"); CHECK(has("$ERR TRIM channel"));
    send(c, "$TRIM 1 1\n"); CHECK(has("$ERR TRIM range"));
    send(c, "$TRIM 6 -30\n"); CHECK(c.settings.trimDb[5] == -30);

    send(c, "$LABEL 1 Kitchen\n"); CHECK(has("$LABEL 1 Kitchen"));
    send(c, "$LABEL 2   Lounge L  \n"); CHECK(!strcmp(c.settings.labels[1], "Lounge L"));
    send(c, "$LABEL 3 0123456789abcdef\n"); CHECK(has("$ERR LABEL too-long"));
    send(c, "$LABEL 3 0123456789abcde\n"); CHECK(!strcmp(c.settings.labels[2], "0123456789abcde"));
    send(c, "$LABEL 3\n"); CHECK(!strcmp(c.settings.labels[2], "SPK 3"));
    send(c, "$LABEL 4 Caf\xc3\xa9\n"); CHECK(has("$ERR LABEL characters"));

    CHECK(c.calibrationPermille[0] == 550 && !c.calibrated && stateHas("calibrated=0"));
    send(c, "$CAL 880\n"); CHECK(c.calibrationPermille[0] == 880 && stateHas("cal=880,880,880,880,880"));
    send(c, "$CAL 549\n"); CHECK(has("$ERR CAL range") && c.calibrationPermille[0] == 880);
    send(c, "$CAL 1001\n"); CHECK(c.calibrationPermille[0] == 880);
    send(c, "$CAL 1000\n"); CHECK(c.calibrationPermille[0] == 1000);
    send(c, "$CAL 3 777\n"); CHECK(c.calibrationPermille[2] == 777 && stateHas("cal=1000,1000,777,1000,1000"));
    send(c, "$CAL 6 800\n"); CHECK(has("$ERR CAL channel") && c.calibrationPermille[2] == 777);
    send(c, "$CAL 2 549\n"); CHECK(has("$ERR CAL range") && c.calibrationPermille[1] == 1000);
    send(c, "$XO 100\n"); CHECK(c.settings.crossover == 100 && stateHas("xo=100"));
    send(c, "$XO 140\n"); CHECK(c.settings.crossover == 140);
    send(c, "$XO 105\n"); CHECK(has("$ERR XO range") && c.settings.crossover == 140);
    send(c, "$XO 250\n"); CHECK(c.settings.crossover == 140);

    send(c, "$ROUTE stereo\n"); CHECK(stateHas("route=stereo"));
    send(c, "$PAIR 2 3\n"); CHECK(stateHas("pair=2,3"));
    send(c, "$PAIR 3 3\n"); CHECK(has("$ERR PAIR range"));
    send(c, "$PAIR 6 1\n"); CHECK(stateHas("pair=2,3"));
    send(c, "$ROUTE surround\n"); CHECK(has("$ERR ROUTE value"));

    // Input selection keeps mute; unmute restores the selected input.
    send(c, "$IN rca\n"); CHECK(c.source == Source::quiet && stateHas("in=rca") && stateHas("mute=1"));
    send(c, "$MUTE 0\n"); CHECK(c.source == Source::rca && stateHas("src=rca") && stateHas("mute=0"));
    send(c, "$IN auto\n"); CHECK(c.source == Source::automatic && stateHas("src=auto"));
    send(c, "$ID 6\n"); CHECK(stateHas("src=id") && stateHas("id=6"));
    send(c, "$MUTE 0\n"); CHECK(c.source == Source::automatic);
    send(c, "$MUTE 1\n"); CHECK(c.source == Source::quiet);
    send(c, "$MUTE 2\n"); CHECK(has("$ERR MUTE range"));
    send(c, "$IN dab\n"); CHECK(has("$ERR IN value"));
    send(c, "$FOO\n"); CHECK(has("$ERR FOO unknown"));
    send(c, "$\n"); CHECK(has("$ERR LINE empty"));

    // Save round trip.
    CHECK(!c.saved());
    send(c, "$SAVE\n"); CHECK(c.saveRequested);
    c.markSaved(true); c.poll(); CHECK(has("$OK SAVE") && stateHas("saved=1") && stateHas("calibrated=1") && c.saved());
    send(c, "$CAL 760\n"); CHECK(stateHas("saved=0"));
    send(c, "$SAVE\n"); c.markSaved(true); c.poll(); CHECK(stateHas("saved=1"));
    send(c, "$CAL 1000\n"); CHECK(stateHas("saved=0"));
    send(c, "$SAVE\n"); c.markSaved(true); c.poll(); CHECK(stateHas("saved=1"));
    send(c, "$TRIM 1 -1\n"); CHECK(stateHas("saved=0"));
    send(c, "$TRIM 1 0\n"); CHECK(stateHas("saved=1"));

    // Stored settings survive a reload and boot muted.
    Settings stored = c.settings;
    stored.checksum = settingsChecksum(stored);
    CHECK(settingsValid(stored));
    Controller d(capture);
    d.load(stored); d.loadCalibration(makeCalibration(c.calibrationPermille));
    CHECK(d.source == Source::quiet && d.saved() && d.calibrationPermille[0] == 1000 && d.calibrationPermille[2] == 1000 && d.settings.crossover == 140 && !strcmp(d.settings.labels[0], "Kitchen"));
    Settings corrupt = stored; corrupt.volumeDb = -10; // checksum now wrong
    Controller e(capture); e.load(corrupt); CHECK(e.settings.volumeDb == 0 && !e.saved());
    corrupt = stored; corrupt.version++; corrupt.checksum = settingsChecksum(corrupt);
    Controller f(capture); f.load(corrupt); f.loadCalibration(makeCalibration(810));
    CHECK(f.calibrationPermille[0] == 810 && !f.saved());
    Calibration badCal = makeCalibration(810); badCal.checksum ^= 1;
    f.loadCalibration(badCal); CHECK(f.calibrationPermille[0] == 550 && !f.calibrated && !f.saved());
    badCal = makeCalibration(810); badCal.gainPermille[3] = 1100;
    badCal.checksum = makeCalibration(badCal.gainPermille).checksum;
    f.loadCalibration(badCal); CHECK(f.calibrationPermille[3] == 550 && !f.calibrated && !f.saved());
    f.loadCalibration(makeCalibration(810));
    send(f, "$DEFAULTS\n"); CHECK(f.calibrationPermille[0] == 810);
    Settings future = stored; future.volumeDb = -17; future.version++; future.checksum = settingsChecksum(future);
    Controller g(capture); g.load(future); g.loadCalibration(makeCalibration(810));
    CHECK(g.calibrationPermille[0] == 810 && g.calibrated && g.settings.volumeDb == 0 && future.volumeDb == -17);
    send(g, "$CAL 2 740\n"); CHECK(g.calibrationPermille[1] == 740 && g.calibrationPermille[0] == 810);
    send(g, "$DEFAULTS\n"); CHECK(g.calibrationPermille[1] == 740);
    Calibration perChannel = makeCalibration(g.calibrationPermille);
    Controller h(capture); h.load(blank); h.loadCalibration(perChannel);
    CHECK(h.calibrationPermille[1] == 740 && h.calibrationPermille[0] == 810);

    // A stalled partial line is abandoned after 1 s so legacy keys work again.
    out.clear();
    send(c, "$VO"); now += 1500; send(c, "a"); CHECK(c.source == Source::rca);
    // '$' restarts a line; overflow reports an error.
    send(c, "$VOL -5$VOL -7\n"); CHECK(c.settings.volumeDb == -7);
    send(c, ("$LABEL 1 " + std::string(100, 'x') + "\n").c_str()); CHECK(has("$ERR LINE too-long"));
    // Characters inside a protocol line never act as legacy commands.
    send(c, "$IN opt\n"); CHECK(c.source == Source::toslink); // 'o' inside "opt" did nothing extra

    // Encoder and push button.
    c.settings.crossover = 200; c.encoderStep(1); CHECK(c.settings.crossover == 200);
    c.encoderStep(-1); CHECK(c.settings.crossover == 190);
    c.source = Source::quiet; c.pushButton(); CHECK(c.source == Source::identification);
    c.slot = 0; c.encoderStep(-1); CHECK(c.slot == 5);
    c.pushButton(); CHECK(c.source == Source::rca);
    c.pushButton(); CHECK(c.source == Source::toslink);
    c.pushButton(); CHECK(c.source == Source::quiet);
    c.source = Source::automatic; c.pushButton(); CHECK(c.source == Source::quiet);

    send(c, "$IN auto\n$MUTE 0\n$DEFAULTS\n");
    CHECK(c.settings.volumeDb == 0 && c.settings.trimDb[2] == 0 && has("$LABEL 1 SPK 1") && c.source == Source::automatic);
    CHECK(c.calibrationPermille[0] == 1000);
    c.setFault(true); c.emitState(); CHECK(stateHas("fault=1"));
    c.setFault(false); c.emitState(); CHECK(stateHas("fault=0"));

    std::printf("%s (%d failures)\n", failures ? "FAILED" : "control_test passed", failures);
    return failures ? 1 : 0;
}
