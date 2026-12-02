# Review summary (to 2026-12-02)

## 1. Blind review of Rev C

Three models from different labs (OpenAI Codex, Google Gemini, Anthropic Claude) each received the same package:
schematics, BOM, firmware, requirements and datasheets, with no git history and no earlier reviews. Eleven faults were
planted beforehand to measure each reviewer (seven hardware, four firmware).

| Reviewer | Planted faults found (of 11) |
|---|---|
| Codex | 9 (after a second pass) |
| Gemini | 11 |
| Claude | 11 |

Real serious faults after checking each claim against the datasheets: four.

1. eFuse current limit about 5.56 A minimum, below the 5.59 A full-power current at a sagging 22 V input, and the
   part cannot be set higher.
2. The TPA3116D2 power-limit divider capped clean output at roughly 12-17 W per channel, short of the 20 W target.
3. The eFuse power-good threshold pin was grounded, disabling its short-burst current allowance.
4. With the board-power jumper fitted, 5 V could feed back into a computer through the service USB cable.

Each was found by two reviewers except (3), found by one. Each reviewer alone found one to three of the four.

## 2. Fix pass (Rev C to Rev D)

One model made the fixes; two others re-checked them, and a third check covered the second round. The re-checks found
six major problems in the first round of fixes, including one the fix introduced: an over-voltage setting whose release
point sat below the adapter's maximum output, so a single trip could leave the board off until unplugged. Later rounds
found firmware reading an amplifier fault on the wrong pin and a speaker-identify tone that would have played at full
power. All are fixed; details and arithmetic in `FIX-PASS.md`.

The 20 W target is now stated at the nominal 24 V input, not at a sagging 22 V.

## 3. Layout (Rev D)

- The first layout draft routed two signal tracks through the inner 24 V plane (In2.Cu), cutting slots of about 16 mm
  and 8 mm next to the eFuse. DRC passed throughout; the agent's own notes said the plane was untouched. Rerouted.
  The draft is in the git history of the original project, not in this copy.
- The 24 V input path (connector, fuse, reverse-protection FET, eFuse) carried 5.24 A on 1.0 mm outer tracks, rated
  about 3.2 A at a 20 °C rise by the IPC-2221B rule. Widened and paralleled; each segment now about 7.2 A or more.
  None of the three schematic reviewers had flagged it.
- A floating ground-pour island on the bottom layer near the codec was stitched to ground. The first stitching via was
  placed in a solder-paste window of the codec's exposed pad and was moved out of it.
- Silkscreen revision text corrected to Rev D.

KiCad 10 DRC on Rev D: 0 violations, 0 unconnected items, 0 schematic/board parity issues.

## 4. Deterministic checks (eecheck)

During this work we built eecheck, a set of deterministic checks for KiCad designs and their firmware (see
`JOURNEY.md` section 4). Each check was tested blind against faults hidden from the model building it (5/7, 4/5 and
5/5 in three batches). On Rev D it found the undersized 24 V input copper and the floating ground island above, and
confirmed both fixes. It also showed the power-good falling threshold clears the eFuse's own under-voltage threshold by
only 0.17 V, so R628/R629 should not be substituted with looser-tolerance parts. eecheck itself is not published here.

## 5. Checks and decisions after 28 November

- **Assumption check:** Independent model passes revisited premises shared by the designer, reviewers and checks. They exposed the 0.15 mm study TIM versus 1.5–2.0 mm assembly-pad conflict, the limited basis for 5 × 20 W, supply/efficiency and sub-earth assumptions, and an unbuildable firmware revision. The revised heat-path model made the thick-pad options look untenable at full load; these are estimates, not measurements.
- **Single-source check:** A private thermal record now declares model inputs once and compares the study, assembly notes and bench limits to them. It exposed the open TIM contradiction and a 135 °C earliest-trip versus 150 °C model mismatch. It also checks stale derived results; later review found constants and mockup HTML that it still missed. The checker itself is not published here.
- **“Passes the checks, fails in use” challenge:** Two model families found eight new, consequential gaps in the thermal tests: (1) the case-temperature limit was absent from BR-H2; (2) face-mounted thermocouples could prop a thin TIM open; (3) unguarded heater loss could make a bad TIM appear good; (4) no 5 W/ch sustained test covered mid-level listening; (5) the saddle resistance assumption was too low against its geometry; (6) thermal test limits were fixed before speaker load and efficiency were known; (7) inductor and DC-connector temperatures were omitted; and (8) the single-source check missed formula constants and mockup HTML. [BENCH-REQUIREMENTS](../hardware/rev-d/BENCH-REQUIREMENTS.md) now uses embedded sensors/heat-flux accounting, 2.5 and 5 W/ch runs, part-temperature logging and measured inputs for the limits.
- **Decisions and cross-family challenge:** A model recorded thirteen engineering decisions and forecasts in [DECISIONS](../hardware/rev-d/DECISIONS.md). A different-family review found decision-changing flaws in eight of thirteen, including the thermal interface, case gate, sensor proxy, duty cycle, eFuse reserve, firmware fixture and mute tests, and over-voltage gate. The original decisions remain labelled historical; the revised decisions and [responses](../hardware/rev-d/RESPONSES.md) set the current bench gates. A passing estimate or clean DRC is not qualification.
- **Speakers, rating and firmware:** The set is a Canton Movie 130/135, probably 135, rather than the earlier Movie 260. An informal full-range home reading reached about 5.4 Vrms at the wanted loud music level; home impedance readings were about 4.6–7.5 Ω. The owner retained **5 × 20 W music-peak headroom**, with a 10 s sine check and music-like thermal run, not a continuous full-power sine claim. [Development plan](DEVELOPMENT-PLAN.md) records the context. Replacing the unavailable Teensy `__get_PRIMASK()` call allowed both pinned PlatformIO builds to pass and the signal-level HEX to be rebuilt; no hardware run is recorded.

## 6. Still open

- No board has been built: no bring-up, no measurements, no debugging.
- Thermal: three amplifier chips in a closed aluminium case, at full power; only estimated.
- EMC: the DC/DC converters used are rated EN 55032 Class A only; no pre-scan done.
- Layout practice beyond what was checked (decoupling placement, return paths, loop areas) has not had an
  experienced human review.
- Mechanical fit in the enclosure is checked against a 3D mockup only.
- Engineering thresholds remain model decisions or derived proposals; the owner chose the music-peak rating. The current bench gates still need physical validation.
- No qualified engineer has reviewed or signed off any part of it.
