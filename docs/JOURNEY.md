# How this design came about

The owner wanted a one-off five-channel amplifier for a set of ceiling speakers and is not an electrical engineer. He
set only the top-level goals (five passive speakers plus a powered subwoofer, one enclosure, lowest practical cost, an
EU standards objective). Every engineering decision after that was made by AI models: the power rating, the parts, the
schematic, the board, the firmware and the acceptance tests. This is what happened, in order.

## 1. A naive first attempt (Rev A and Rev B)

OpenAI Codex (Astra 6.2, extra-high reasoning effort) produced the first design in one go: a schematic study (Rev A, kept in `hardware/rev-a/`
for history) and then a complete 4-layer board (`hardware/rev-b/`) with Gerbers, a BOM and assembly files. It looked
finished: KiCad DRC reported **0 errors and 0 unconnected pads**, and 650 of 650 netlist connections matched.

## 2. Checked and fixed by a second model (Rev B review, Rev C)

Google Gemini (Neon, high effort) reviewed Rev B against the datasheets and the brief (`docs/REVIEW-REV-B.md`). Its verdict:
**do not fabricate.** Six critical issues, among them an obsolete and pin-ambiguous optical receiver, a connector and
enclosure layout that could not be assembled, a cantilevered heat spreader, and no ESD or EMI protection on any external
port; five high, five medium. A clean DRC had said nothing about any of them.

Rev B was put on hold and redesigned as Rev C: new protection stack, new optical receiver, single-ended rear I/O,
dedicated analogue supply, test pads, bench firmware, and later a 4-layer layout. Gemini's second review
(`docs/REVIEW-REV-C.md`) called it a major step forward, approved it for bench bring-up, and listed five design items to
resolve.

## 3. Supervised refinement (Rev C review, Rev D)

From here Anthropic Claude (Opus 5.5, high effort) acted as supervisor: it wrote the briefs, ran other models as workers, checked
their work independently and decided what was accepted. It did not hand any judgement to the owner that he could not
make.

**Blind review with planted faults.** Three models from three labs (OpenAI Codex, Google Gemini, Anthropic Claude)
reviewed Rev C with no history and no earlier reviews. Eleven faults were planted first to measure the reviewers.
Together they found all eleven, plus four real serious faults that the earlier reviews had missed or only half-closed:
an eFuse current limit below the full-power current, a power-limit setting that capped output below 20 W, a grounded
power-good pin disabling the eFuse's burst-current allowance, and a USB back-feed path. Each reviewer alone found one
to three of the four.

**Fixes, checked by other models.** One model fixed the faults; two others recomputed every number. They found six
major problems in the fixes, one introduced by the fix itself (an over-voltage setting that could leave the board
latched off). Later rounds caught firmware reading a fault on the wrong pin and an identify tone that would have played
at full power. See `docs/FIX-PASS.md`.

**Layout.** The board was brought in line with the fixed schematic. The first draft ran two signal tracks through the
inner 24 V plane; DRC passed and the agent's notes said the plane was untouched. That was caught and rerouted.

Who did what in this phase (Claude Opus 5.5 supervising throughout):

| Step | Done by | Checked by |
|---|---|---|
| Blind review of Rev C (11 planted faults) | Codex (Sol), Gemini (4 Carbon), Claude (Sonnet 5.5), independently | Supervisor, against the datasheets |
| Fix pass, Rev C to Rev D schematic and firmware | Codex (Sol) | Claude (Sonnet 5.5) and Gemini (4 Carbon), then Claude (Sonnet 5.5) again |
| Layout update | Codex (Sol) | Supervisor (board diff, rendered layers) and the plane check |
| eecheck, first two phases | Claude (Sonnet 5.5) | Supervisor, with hidden fault cases |
| eecheck, playbook and later phases | Codex (Sol) | Supervisor, with hidden fault cases |
| 24 V input copper fix | Claude (Sonnet 5.5) | Supervisor and eecheck |
| Ground-island fix | Codex (Sol) | Supervisor and eecheck |

The model versions in sections 1 and 2 are from the owner's notes; the Rev B review document itself refers to the first
model as "Codex 5.1".

**Rev D.** The fixed design became Rev D (`hardware/rev-d/`); Rev C is kept exactly as reviewed.

## 4. Turning reviews into checks (eecheck)

Most of the faults that mattered were found by a reviewer reading carefully, not by any tool: ERC, DRC and the firmware
tests passed throughout. So during this work we built **eecheck**, a set of deterministic checks for KiCad designs and
the firmware that drives them, to turn those judgements into checks that give the same answer every time:

- self-consistency: firmware pins, boot states and bus addresses against the schematic, part numbers against labels,
  schematic notes against part values;
- manufacturing: plane integrity, ground-pour islands, fabrication class, part ratings against rail voltages;
- worst-case arithmetic: every threshold (rising and falling), divider (with its load), regulator and gain chain at
  its tolerance corners, against every limit that applies;
- simulation: the analogue chains in ngspice and the firmware crossover filters;
- layout physics: copper current along whole current paths, decoupling distance, rough thermal estimates;
- process: a guard against commits that loosen the rules that judge them.

Each check was tested against a corpus of known faults from this project, including cases kept hidden from the model
building it and run blind afterwards: 5 of 7 caught in the first batch, 4 of 5 in the second, 5 of 5 in the third.

On Rev D it then found what three reviewers had not: the 24 V input path carrying 5.24 A on tracks rated for about
3.2 A, and a floating ground-pour island. Both were fixed with the checks inside the loop; the copper fix took two
commits and one review, where earlier layout work had taken four.

## 5. What this shows, and what it does not

- A clean DRC meant little at every stage: Rev B, the first Rev D layout draft and the input copper all passed it.
- Different model families find different faults; no single reviewer was enough, and the overlap between them was the
  best guide to when to stop reviewing.
- Fixes need their own checks. The fix rounds introduced new faults more than once.
- Turning a reviewer's finding into a check that runs every time was worth more than another review round.

It does not show that the amplifier works. No board has been built, measured, heat-tested or EMC-tested, the
requirements were written by the models, and no qualified engineer has signed it off. That is why it is published.

## 6. From checks to use conditions (29 November–2 December)

**29 November: question the premises.** A LinkedIn commenter suggested looking for assumptions that could overturn the design. The resulting check found that the heat study assumed a 0.15 mm interface between each amplifier chip and its saddle, while the assembly instructions called for 1.5–2.0 mm gap pads. Those are different heat paths, not a rounding error. At continuous 5 × 20 W the model put the hottest chips below shutdown with the thin interface, but far above it with the thick pads. At ordinary lower average power both looked much cooler. The model still assumed contact, material and case cooling that no built unit had demonstrated.

The same pass reopened the 20 W target and the supply margin. The owner had asked for an amplifier, not specified 20 W per channel; a model had chosen that number. It also exposed a more basic firmware problem: the current bench program had not compiled, though an earlier version had. A separate model missed that fault even after reading the firmware. The build error was fixed, both firmware environments built, and the signal-level HEX was rebuilt. A compiled image says nothing yet about optical clock recovery, audio output or the physical board.

**29 November–1 December: make the thermal inputs traceable, then challenge the tests.** One record now holds the thermal inputs and their sources. The checker reads it, flags the thin-versus-thick interface disagreement, and reports when results or documents go stale after an input changes. That prevents two copies of a number from quietly drifting apart; it cannot tell which physical interface will work.

Borrowing a question from work on automated mathematical proofs, two other model families asked: how could this amplifier pass every written check and still fail in use? They found eight consequential gaps, all in the checks or their setup. The empty-case test could accept a case around **83 °C** because it checked chip temperature but omitted the case-temperature limit. Thermocouples placed on a 0.15 mm interface would hold it open and could reject a good one; heat leaking from an unguarded fixture could make a bad pad appear good. The plan tested low average power and a short full-power burst, but missed sustained levels between them. The saddle's estimated resistance, test order and component temperature coverage also needed work. Even the new single-source checker missed constants in a formula and thermal dimensions in the mechanical mockup.

The bench plan was revised: measure the heat path without propping it open, account for fixture losses, check the case as well as the chips, add an intermediate 5 W-per-channel run, and settle the load and efficiency inputs before applying thermal limits. These are better proposed tests, not passing test results. The thermal model still has unmeasured geometry and contact assumptions.

**2 December: find the actual speakers and choose the duty.** For a week the models had worked from a Canton Movie 260 identification. The owner's tape measure and driver count contradicted it; a photo of the subwoofer's type plate identified a Movie 130/135 set with Plus MX.3 satellites. In an informal home check, the owner measured voltage with a multimeter and current with a clamp meter while music and tones played through the existing amplifier. The satellite read about **7.3–7.5 Ω at 150–250 Hz** and **4.6 Ω at 500 Hz**. A rising DC ohms reading pointed to a built-in bass capacitor. The loudest level tried suggested about **5.4 Vrms** short-term demand. One room, one song and a few frequencies do not establish the lowest speaker impedance or final listening level. The owner kept **5 × 20 W as music peaks**, rather than a promise of hours of continuous sine-wave output.

The owner also made clear that the models should make the engineering calls; he could choose the listening goal and budget, but could not act as the circuit engineer. Codex recorded thirteen decisions, with forecasts and conditions that would change them, in `hardware/rev-d/DECISIONS.md`. A Gemini challenge found eight decision-changing flaws. Two show why the challenge mattered: an over-voltage target could not be met by any resistor choice across the specified supply range, and the eFuse datasheet had been read incorrectly. The supervisor checked the objections; all eight decisions were revised, with the original reasoning retained. The corrected decisions still depend on bench evidence.

**The cost changes the next step.** An estimate for one assembled first article delivered to Germany was roughly **€870–2,560**, with about **€1,500** in the middle, before any failed-board respin. That was far beyond what the owner wanted to spend. The next step became asking experienced builders on diyAudio and reviewers on GitHub to inspect the design and decisions, before committing to a physical build.

### What this suggests so far

- Checks inherit their inputs and test setups. A single source catches disagreements; a fresh reviewer can still find a wrong premise or a misleading measurement.
- The human supplied facts the models had missed: which speakers were installed, how loud they were used, what the build could cost, and who should make engineering decisions.
- Cross-family review changed eight of thirteen recorded decisions. Keeping the originals makes the corrections inspectable.
- Firmware that builds and thermal arithmetic that agrees are narrower claims than an amplifier that works safely in its enclosure.

The story now goes to public technical review, then to physical measurements if the design and budget make a first build possible.
