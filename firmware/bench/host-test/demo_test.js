// Checks that the demo emulator inside firmware/control.html answers exactly like the firmware.
// Usage: node demo_test.js [path to protocol_echo binary]   (run.sh builds it)
"use strict";
const fs = require("fs");
const path = require("path");
const vm = require("vm");


const html = fs.readFileSync(path.join(__dirname, "../../control.html"), "utf8");
const match = html.match(/<script id="amp-emulator">([\s\S]*?)<\/script>/);
if (!match) throw new Error("emulator script not found in control.html");
const sandbox = { module: { exports: {} }, TextEncoder };
vm.runInNewContext(match[1], sandbox);
const { AmpEmulator } = sandbox.module.exports;

const script = [
  "a", "o", "3", "l", "h", "c", "m",
  "$VOL -20", "$HELLO", "$vol -61", "$VOL 1", "$VOL x", "$VOL -60", "$VOL +0", "$VOL",
  "$TRIM 3 -6", "$TRIM 7 0", "$TRIM 1 1", "$TRIM 6 -30", "$TRIM 2", "$TRIM 0 -1",
  "$LABEL 1 Kitchen", "$LABEL 2   Lounge L  ", "$LABEL 3 0123456789abcdef", "$LABEL 3 0123456789abcde",
  "$LABEL 3", "$LABEL 4 Café", "$LABEL 9 x", "$label 5 hall",
  "$CAL 880", "$CAL 3 777", "$CAL 6 800", "$CAL 2 549", "$CAL 549", "$CAL 1001", "$CAL 1000", "$XO 100", "$XO 140", "$XO 105", "$XO 250", "$XO 60", "$XO 200", "$XO 130", "$XO 90", "$XO 50", "$XO 210", "$XO 120",
  "$ROUTE STEREO", "$PAIR 2 3", "$PAIR 3 3", "$PAIR 6 1", "$ROUTE surround", "$PAIR 4 5",
  "$IN RCA", "$MUTE 0", "$IN AUTO", "$ID 6", "$MUTE 0", "$MUTE 1", "$MUTE 2", "$IN dab", "$IN OPT",
  "$FOO", "$", "$   ", "  $GET",
  "$SAVE", "$CAL 760", "$SAVE", "$CAL 1000", "$SAVE", "$TRIM 1 -1", "$TRIM 1 0", "2", "$MUTE 0",
  "$VOL -5$VOL -7", "$LABEL 1 " + "x".repeat(100), "$DEFAULTS", "$GET", "$SAVE",
];

function emulate() {
  const out = [];
  const emu = new AmpEmulator(line => out.push(line), null);
  for (const line of script) emu.receive(line + "\n");
  return out;
}

if (process.argv[2] === "--input") { process.stdout.write(script.join("\n") + "\n"); process.exit(0); }
const firmware = fs.readFileSync(process.argv[2], "utf8").split("\n").filter(Boolean);
const emulated = emulate();
let diffs = 0;
for (let i = 0; i < Math.max(firmware.length, emulated.length); i++) {
  if (firmware[i] !== emulated[i]) {
    if (diffs++ < 10) console.log(`line ${i}:\n  firmware: ${firmware[i]}\n  emulator: ${emulated[i]}`);
  }
}
console.log(diffs ? `demo_test FAILED (${diffs} differing lines)` : `demo_test passed (${firmware.length} identical reply lines)`);
process.exit(diffs ? 1 : 0);
