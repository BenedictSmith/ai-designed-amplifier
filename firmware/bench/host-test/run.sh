#!/bin/sh
# Host checks for the bench firmware's control protocol and audio routing.
# These do not replace a PlatformIO build for the Teensy (pio run -d firmware/bench).
set -e
cd "$(dirname "$0")"
out="${TMPDIR:-/tmp}/amp-host-test"
mkdir -p "$out"
g++ -std=c++17 -Wall -Wextra -O1 control_test.cpp ../src/Control.cpp -o "$out/control_test"
"$out/control_test"
g++ -std=gnu++17 -Wall -O1 -Istubs -DAUDIO_SAMPLE_RATE_EXACT=48000.0f -Wno-format dsp_test.cpp ../src/Control.cpp -o "$out/dsp_test"
"$out/dsp_test"
g++ -std=gnu++17 -Wall -O1 -Istubs -DAMP_RELEASE_LEVEL -DAUDIO_SAMPLE_RATE_EXACT=48000.0f -Wno-format dsp_test.cpp ../src/Control.cpp -o "$out/release_test"
"$out/release_test"
g++ -std=c++17 -Wall -Wextra -O1 protocol_echo.cpp ../src/Control.cpp -o "$out/protocol_echo"
if command -v node >/dev/null; then
  node demo_test.js --input > "$out/demo-input.txt"
  "$out/protocol_echo" < "$out/demo-input.txt" > "$out/demo-output.txt"
  node demo_test.js "$out/demo-output.txt"
else echo "node not found: skipped demo_test.js"; fi
