# Review summary (to 2026-11-28)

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

## 5. Still open

- No board has been built: no bring-up, no measurements, no debugging.
- Thermal: three amplifier chips in a closed aluminium case, at full power; only estimated.
- EMC: the DC/DC converters used are rated EN 55032 Class A only; no pre-scan done.
- Layout practice beyond what was checked (decoupling placement, return paths, loop areas) has not had an
  experienced human review.
- Mechanical fit in the enclosure is checked against a 3D mockup only.
- The requirements were written by the models, not agreed with anyone who would own the product.
- No qualified engineer has reviewed or signed off any part of it.
