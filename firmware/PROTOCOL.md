# Serial control protocol (version 1)

The bench firmware (`bench/src/main.cpp`, `bench/src/Control.cpp`) and the web control panel (`control.html`) talk over the Teensy's USB serial port at 115200 baud. The protocol adds line commands without changing anything the original bench image did, so a person typing single keys in a serial monitor sees the same behaviour as before.

## Backwards compatibility

- **Single keys keep their bench meaning.** `1`–`6` identify a DAC, `a` RCA, `o` optical, `m` mute, `l`/`c`/`h` 60/120/200 Hz. The encoder and its push button work as before.
- **The telemetry line is unchanged.** Every 250 ms, while a host has the port open: `codec=… blocks=… rate=… rxErrors=… bursts=… overruns=… shortBlocks=… realigns=… allocFail=… displayI2C=… efuseFlt=… cpuMax=…%`.
- **Protocol lines start with `$`.** A `$` starts a line and `\n` or `\r` ends it. Characters inside a line are never treated as single keys. A partial line is dropped after 1 s, so a lost newline cannot swallow later keys.
- **The firmware sends `$` lines only when asked.** Replies follow each command. `$STATE` is pushed after every change, including changes from keys and the encoder, but only after the host has sent `$HELLO`.
- **Older firmware is detected safely.** `$HELLO` contains no bench key, so the old image ignores it. A host that sees telemetry but no `$HELLO` reply within 1.5 s is talking to the old image and must send only single keys. `control.html` does this and limits its controls to match. Hosts send keywords and values in upper case for the same reason, although the firmware accepts either case.

## Commands (host → amplifier)

| Command | Range | Effect |
| --- | --- | --- |
| `$HELLO` | | Reply `$HELLO proto=1 fw=rev-d-bench outputs=6`, then `$STATE` and six `$LABEL` lines. Enables pushed `$STATE`. |
| `$GET` | | `$STATE` and six `$LABEL` lines. |
| `$VOL <dB>` | −60…0, integer | Master volume. 0 dB is the bench ceiling (the original fixed −20 dBFS level). |
| `$MUTE <0\|1>` | | `1` silences all six outputs. `0` resumes the selected input; it also ends an identification tone. |
| `$IN <AUTO\|OPT\|RCA>` | | Select the input. Mute is left as it is. `AUTO` plays optical while a qualified PCM stream is present, otherwise RCA. |
| `$TRIM <ch> <dB>` | ch 1–6 (6 = sub), −30…0 | Per-output trim, applied after master volume. |
| `$LABEL <ch> <text>` | ch 1–6, up to 15 printable ASCII characters | Room label, stored with the settings. Empty text restores `SPK n` / `Sub`. Reply: `$LABEL <ch> <text>`. |
| `$CAL <permille>` or `$CAL <ch> <permille>` | 550…1000, integer; nominal valid-record default 762, uncalibrated fallback 550 | Set a common linear gain on speaker DAC1–5 with the one-argument form. `762` is gain 0.762 (−2.36 dB); `$SAVE` persists it in an independent calibration record. `$CAL <ch> <permille>` sets one speaker (1–5) at 0.001 gain resolution; `$STATE` reports all five comma-separated. DAC6 SUB OUT is unscaled. Calibrate with measured loads before power-enabled use. The diagnostic image remains capped at 0.1 FS. |
| `$XO <Hz>` | 60…200, multiple of 10 | LR4 crossover for the speaker high-passes and sub low-pass. The panel offers 100/120/140. |
| `$ROUTE <MONO\|STEREO>` | | `MONO`: every speaker plays the high-passed ½L + ½R mix. `STEREO`: the pair below plays high-passed L and R, the other three speakers keep the mono mix. The sub always gets the low-passed mono mix. |
| `$PAIR <l> <r>` | 1–5, different | Speakers carrying left and right in the stereo preset. Default 4 and 5. |
| `$ID <ch>` | 1–6 | 100 Hz identification tone on one output at the fixed bench level, ignoring volume and trims. Same as key `1`–`6`. |
| `$SAVE` | | Write the settings to EEPROM. Reply `$OK SAVE` or `$ERR SAVE write-failed`. |
| `$DEFAULTS` | | Restore ordinary settings in memory (0 dB, no trims, default labels, 120 Hz, mono, pair 4/5, auto). The five calibration gains and calibration status are retained. Not stored until `$SAVE`. |

Saved ordinary settings are volume, trims, labels, crossover, routing, pair and input (EEPROM version 3). Five speaker calibration gains are a separate magic/version/checksum record (version 2) at address 256, retained across `$DEFAULTS` and ordinary settings-version changes. Earlier ordinary settings records load defaults. The amplifier always boots muted, as the bench procedure requires. `$MUTE 0` then plays the saved input.

## Replies (amplifier → host)

- `$OK <command> [values]` after a successful change, for example `$OK VOL -20`.
- `$ERR <command> <reason>` when a command is refused; nothing changes. Reasons: `range`, `channel`, `value`, `too-long`, `characters`, `unknown`, `empty`, `write-failed`.
- `$STATE src=<mute|id|rca|opt|auto> in=<auto|rca|opt> mute=<0|1> id=<0-6> vol=<dB> xo=<Hz> route=<mono|stereo> pair=<l>,<r> trim=<6 values> cal=<five comma-separated 550-1000 values> calibrated=<0|1> fault=<0|1> saved=<0|1>`
  - `src` is what the amplifier is doing now. `in` is the selected input that `$MUTE 0` resumes.
  - `id` is the identified output while `src=id`, otherwise 0.
  - `calibrated=1` means a valid calibration record was loaded or technician `$CAL` changes were saved. A missing or invalid record loads 550 on every speaker and reports `calibrated=0`; saving unrelated settings does not create a calibration record.
  - `saved=1` when the settings in use match those in EEPROM.
- `$LABEL <ch> <text>`.

Lines end with `\n`. Lines that start with neither `$` nor `codec=` should be logged and ignored.

## Signal path and limits

In a power-enabled release image, the five per-channel calibration gains multiply speaker DAC1–5 after mixing; DAC6 remains at unity gain for SUB OUT. A final ±1.0 FS saturation before 24-bit conversion catches LR4 overshoot. In this diagnostic image, the calibration is inactive, all output levels stay at or below 0.1 FS, and AMP_EN remains low. Each output is `fade × level × sample`; `level` is 0.1 × master × trim and moves at most one bench level per 10 ms. `fade` ramps over 10 ms after source, routing or identification changes. An asserted FAULTZ is reported as `fault=1` and mutes streams only while AMP_EN (D0) is high; with the bridge disabled its undefined FAULTZ state is ignored. Fault recovery by cycling SDZ is open for the power-enabled image. An EEPROM write may briefly interrupt audio and happens only on `$SAVE`.

## Example session

```
→ $HELLO
← $HELLO proto=1 fw=rev-d-bench outputs=6
← $STATE src=mute in=auto mute=1 id=0 vol=0 xo=120 route=mono pair=4,5 trim=0,0,0,0,0,0 saved=1
← $LABEL 1 SPK 1
  … $LABEL 2–6 …
→ $LABEL 1 Kitchen
← $LABEL 1 Kitchen
← $STATE … saved=0
→ $MUTE 0
← $OK MUTE 0
← $STATE src=auto in=auto mute=0 …
← codec=1 blocks=93750 rate=48000 rxErrors=0 bursts=0 overruns=0 shortBlocks=0 realigns=0 allocFail=0 displayI2C=0 efuseFlt=0 cpuMax=7.9%
→ $SAVE
← $OK SAVE
← $STATE … saved=1
```

## Tests

`bench/host-test/run.sh` builds and runs three host checks with `g++` and Node:

- `control_test.cpp` covers the command parser, legacy keys, encoder, ranges, saving and reloading.
- `dsp_test.cpp` compiles `main.cpp` against stand-in headers and runs its audio `update()`. It checks levels, trims, both routing presets, the auto input, identification, mute, the output bound and the unchanged telemetry format.
- `demo_test.js` sends the same script to the firmware parser and to the emulator inside `control.html` and requires identical replies.

They do not replace a Teensy build (`pio run -d firmware/bench`) or a bench run: timing, the real optical receiver, EEPROM wear and USB behaviour are untested.
