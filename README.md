# Five-channel Class-D amplifier, designed by AI models

A one-off amplifier for a set of five passive ceiling speakers and a powered subwoofer: three TI TPA3116D2 bridge
amplifiers on a 4-layer board, a 24 V adapter with an eFuse, a PCM3168A codec and a Teensy 4.0 for DSP and control.

The schematic, layout, BOM and firmware were produced by AI models (Anthropic Claude, OpenAI Codex, Google Gemini).
The owner is not an electrical engineer. Everything here is published so that people who are can look at it and say
what is wrong.

**Status: not built.** No board has been fabricated, powered or measured. Nothing here has been checked for thermal
behaviour, EMC or safety, and no qualified engineer has signed it off. Please do not build it as a finished design.

## What is here

| Path | What |
|---|---|
| `hardware/rev-d/` | Current design: KiCad 10 schematic (12 sheets), 4-layer board, BOM, notes |
| `hardware/rev-c/` | The earlier revision, exactly as it was when three AI reviewers reviewed it blind |
| `hardware/rev-b/` | The first complete board (on fabrication hold), kept for the story |
| `hardware/rev-a/` | The first schematic study |
| `firmware/` | Teensy 4.0 bench firmware (line level only; it never enables the power stages) with host tests |
| `docs/DEVELOPMENT-PLAN.md` | Public goals, identified speaker set and owner’s music-peak rating |
| `docs/JOURNEY.md` | How it got here: a naive first attempt, review and redesign by a second model, then supervised refinement |
| `docs/REVIEW-SUMMARY.md` | What was reviewed, what was found, what was fixed, what is still open |
| `docs/FIX-PASS.md` | Every fix from Rev C to Rev D, with the arithmetic and datasheet references |
| `hardware/rev-d/LAYOUT-UPDATE.md` | Every layout change for Rev D, with before/after plots |

To look without installing anything:

- Schematic in the browser (KiCanvas):
  https://kicanvas.org/?github=https://github.com/BenedictSmith/ai-designed-amplifier/blob/main/hardware/rev-d/amplifier.kicad_sch
- Schematic as a PDF: `hardware/rev-d/Rev D schematic.pdf`
- Board, one PDF per layer (top, two inner planes, bottom, silkscreens): `hardware/rev-d/board-layers/`.
  The board file is in KiCad 10 format, which browser viewers may not read yet.

With KiCad 10, open `hardware/rev-d/amplifier.kicad_pro`.

## How it was checked, in short

- A blind review of Rev C by three models from different labs, with 11 faults planted to measure how well each
  reviewer finds things. Together they found all 11 and four real serious faults; each alone found only one to three
  of the four.
- Fixes by one model, re-checked by two others. The checks found new faults introduced by the fixes themselves.
- KiCad ERC and DRC (with schematic/board parity) after every change, plus **eecheck**, a set of deterministic
  design checks we built during this work (worst-case thresholds and gain chains, ratings, firmware pins, plane
  integrity, copper current along whole paths, and more), each tested blind against faults it had not seen. It found
  problems that ERC, DRC and three reviewers had passed: details in `docs/JOURNEY.md` and `docs/REVIEW-SUMMARY.md`.

Since 28 November, an assumption check, a single-source thermal check and an independent “passes the checks, fails in use” challenge exposed gaps in the thermal model and bench plan. The bench requirements were rewritten; model engineering decisions were then challenged across model families, changing 8 of 13. The Teensy firmware now builds, but has not run on hardware. The installed speakers were identified as Canton Movie 130/135; informal home readings were about 5.4 Vrms demand and 4.6–7.5 Ω. The owner kept a 5 × 20 W music-peak rating. See [review summary](docs/REVIEW-SUMMARY.md) and [current decisions](hardware/rev-d/DECISIONS.md).

None of that replaces a board on a bench or an engineer's judgement.

## Comments

Please critique the engineering choices in `hardware/rev-d/DECISIONS.md` in particular. Open an issue for anything you find, however small: a wrong value, a layout habit you would not accept, a
reason it will not pass EMC, a part you would not use. Saying which file and reference designator helps.

## Licence

Hardware (`hardware/`): CERN Open Hardware Licence v2, strongly reciprocal (CERN-OHL-S-2.0), see `LICENSE-HARDWARE`.
Firmware (`firmware/`): MIT, see `LICENSE-FIRMWARE`. Third-party 3D models keep their own licences (see each file's
header).
