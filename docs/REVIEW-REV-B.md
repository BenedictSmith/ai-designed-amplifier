# Critical Engineering Review — Codex 5.1/5-Channel Amplifier PCB Effort (Rev B)

**Date:** 2026-11-26  
**Scope reviewed:** `PROVISIONAL-SPEC.md` (not published), `PROTOTYPE-BRIEF.md` (not published), `DEVELOPMENT-PLAN.md` (not published), `bench.md` (not published), [`hardware/rev-b/`](../hardware/rev-b/) (KiCad 7 schematics, symbols, footprints, PCB layout), and [`hardware/rev-b/release/`](../hardware/rev-b/release/) (Gerbers, drills, BOM, CPL, PDFs, build notes, verification logs).

---

## Executive Verdict: **DO NOT FABRICATE AS-IS**

The Codex Rev B effort represents a surprisingly thorough automated CAD pipeline: it produces a 4-layer KiCad 7 project with **0 DRC errors**, **0 unconnected pads**, 650/650 verified netlist matches, a coherent fabrication archive, and a sensible high-level scope pivot (moving from an over-ambitious 48 V / 5 × 60 W / TPA3255 brief to a pragmatic 24 V / 5 × 20 W / 3 × TPA3116D2 distributed-mono architecture tailored to the Canton Movie 260 ceiling installation).

**However, the board is not ready to order.** Passing KiCad DRC and netlist checks only proves that copper does not violate geometric minimums and matches a generated netlist—it does not prove that the board will work electrically, assemble cleanly, fit an enclosure, stay cool, or approach EU EMC/safety objectives. Closer inspection of the native CAD files reveals **critical electrical, mechanical, thermal, EMC, firmware-risk, and DFM defects**—many of them direct consequences of programmatic/scripted schematic and PCB generation combined with skipping the staged bench prototype that the project's own brief required.

### Issue Summary

| Severity | Count | Headline Blockers / Risks |
| --- | ---: | --- |
| **Critical (Stop-Fab)** | 6 | Obsolete & pinout-ambiguous optical receiver (`U5`); unmountable 3-edge connector/enclosure layout; cantilevered heat spreader with `PV24`/`PWM_SYNC` copper under screw heads; poor Class-D switching-loop & staircase autorouting; unvalidated Teensy 4.0 TDM + Async S/PDIF firmware bet; missing input surge/TVS protection & under-margined fast-acting 1206 fuse (`F1`). |
| **High (Electrical / Audio / EMC)** | 5 | Zero ESD/EMI protection on external ports (incl. finger-touched front panel & 5 long speaker cables); `In2.Cu` plane split crossed by analog/digital `B.Cu` traces; codec analog `A5V` fed from noisy switching buck (`U7`) instead of LDO; `TPA3116D2` missing `AVCC` RC filter, miscalibrated `PLIMIT` (~45–49 W/ch), and active unused `U3` half-bridge; X7R ceramics under DC bias in audio path. |
| **Medium (DFM / Bring-up / Maintainability)** | 5 | Zero component reference designators on silkscreen (`0/232`); 49 bottom-side passives forcing double-sided PCBA on a mostly empty board; zero test points or status LEDs; unreadable "floating net-label" schematics; 81% of fitted BOM parts lack MPNs. |
| **Process & Documentation** | 3 | Premature jump to Gerbers without bench/firmware validation; contradictory/stale specs across root docs; leftover Rev A files in `hardware/`. |

---

## 1. What the Effort Got Right (Preserve in Rev C)

Before detailing defects, credit is due where the underlying engineering is sound:

- **Pragmatic scope pivot:** Moving from 48 V / 5 × 60 W (`3 × TPA3255`) to 24 V / 5 × 20 W (`3 × TPA3116D2`) with distributed mono (`0.5L + 0.5R`) for ceiling-mounted Canton Movie 260 satellites matches the actual room acoustics, speaker capabilities, and budget much better than the original provisional spec.
- **Core TPA3116D2 configuration:** Master/Slave synchronization is wired correctly (`U1` = 20 dB Master with `5.6 kΩ`/open; `U2`/`U3` = 20 dB Slave with `51 kΩ`/`51 kΩ`; shared `PWM_SYNC` net), `MODSEL = PGND` (BD modulation), `AM0–AM2 = PGND` (400 kHz), and `SDZ`/`MUTE` boot in fail-safe states (`AMP_EN` pulled low, `AMP_MUTE` pulled high) with valid 3.3 V logic margins ($V_{IH} \ge 2.0\text{ V}$, $V_{IL} \le 0.8\text{ V}$).
- **Reverse-polarity MOSFET topology:** `Q1` (`AOD4185`, TO-252-2) is oriented properly for high-side P-channel reverse-input protection (`Drain`/tab = `FUSED24`, `Source` = `PV24`, `BZT52C12` cathode to `PV24` / anode to `REV_GATE`, `47 kΩ` gate pull-down).
- **Subwoofer differential receiver and mute relay:** `U9` (`TLV9352ID`, 40 V rated, on 12 V rail) with 0.1%-matched `20 kΩ`/`14 kΩ` resistors (`0.70×` gain → ~1.98 Vrms at DAC full scale, ~52 kHz LPF), buffered 6 V `VBIAS`, and `K1` (`G5V-1-DC5`) shorting `SUB_RCA` to `PGND` when de-energized (with `1N4148W` flyback diode `D2` and saturated `MMBT3904` driver `Q2`) is clean circuit design.
- **Output inductor selection:** Bourns `SRP1245A-100M` (10 µH shielded carbonyl powder, $I_{rms}=9\text{ A}$, $I_{sat}=16\text{ A}$, $DCR=21.4\text{ m}\Omega$) has generous saturation and thermal margin for 20 W/ch into 4 Ω ($I_{peak} \approx 3.16\text{ A}$).
- **Solid L2 `PGND` plane & CAD hygiene:** Inner layer 1 (`In1.Cu`) is an unbroken `PGND` plane with zero signal traces; BOM, CPL, Gerbers, and drill files are internally consistent with 0 KiCad DRC errors; `Build notes.txt` is commendably candid about unvalidated firmware, thermal, and EU compliance status.

---

## 2. Critical Blockers (Must Fix Before Fabrication)

### C1. Optical Receiver `U5` (`TORX1350A(F)`): Obsolete Part + Unverified/Conflicting Custom Pinout

- **Evidence:** [`Amp.kicad_sym`](../hardware/rev-b/Amp.kicad_sym) (lines 203–212), [`TORX1350AF.kicad_mod`](../hardware/rev-b/Amp.pretty/TORX1350AF.kicad_mod), [`processor-and-controls.kicad_sch`](../hardware/rev-b/processor-and-controls.kicad_sch).
- **Findings:**
  1. **EOL/Obsolete component:** Toshiba `TORX1350A(F)` is discontinued/NRND with spotty or zero regular distributor stock (Mouser/DigiKey/Farnell/LCSC). Designing a new PCB around a legacy 5 V discontinued optical module creates immediate procurement risk.
  2. **High-risk custom footprint / Pin 1 vs Pin 3 ambiguity:** The hand-authored symbol and footprint map Pin 1 (`x = -2.54 mm`, left side viewed from top with aperture facing the `-Y` board edge) to `OPT_RAW` (`OUT`), Pin 2 (`x = 0`) to `PGND`, and Pin 3 (`x = +2.54 mm`) to `OPT5` (`+5 V`). Toshiba TOSLINK modules are notorious for top-view vs bottom-view mirroring errors and series-to-series pinout reversals (`1=VCC, 2=GND, 3=OUT` vs `1=OUT, 2=GND, 3=VCC`). If Pin 1 and Pin 3 are swapped relative to the physical part, `+5 V` is applied directly to the receiver's output stage and `OPT_RAW` drives `U6` from the rail, destroying `U5` at first power-up.
  3. **Unnecessary 5 V level-shifting complexity:** Choosing a 5 V legacy module forces adding `L11` (47 µH), `C501`, and `U6` (`SN74LVC1G17DBV`) just to level-shift to Teensy's 3.3 V `SPDIF_IN`.
- **Fix:** Replace `U5` with an active, in-stock **3.3 V TOSLINK receiver** (e.g., Everlight `PLR135/T10` or `DLR1160`, or Cliff `ORJ-5`/`FCR684205R`), verify the exact datasheet mechanical drawing and top-view pinout against a physical sample, and eliminate `L11` + `U6` (or retain a simple 3.3 V Schmitt buffer if desired for cable-disconnect cleanliness).

### C2. Unmountable Mechanical & Enclosure I/O Layout

- **Evidence:** [`Component positions.csv`](../hardware/rev-b/release/Component%20positions.csv), [`PCB layout.pdf`](../hardware/rev-b/release/PCB%20layout.pdf) (pages 1 & 6).
- **Findings:**
  1. **Rear-panel connectors scattered across three different board edges:**
     - **North edge (`y = 0.65`):** `U5` (TOSLINK optical — fixed PCB-mount aperture!) and `A1` (Teensy 4.0 USB micro-B, **buried 12.7 mm inside the board edge**).
     - **East edge (`x = 178`):** `J1–J5` (5× speaker terminals) and `J6` (24 V DC Molex Mini-Fit Jr, recessed 1.1 mm inside the board edge).
     - **West edge (`x = 9–12`):** `J7` (RCA L/R input), `J8` (front-panel encoder/display), and `J9` (subwoofer RCA out).
     You **cannot** align fixed-PCB `U5` (North edge) and fixed-PCB `J6`/`J1–J5` (East edge) on the same rear panel of an enclosure, and `J8` (front panel) is sandwiched on the same West edge as the rear-panel analog RCA headers (`J7`, `J9`).
  2. **Fixed top-access screw terminals (`MKDS 1,5/2-5,08`) inside a closed enclosure:** `J1–J5` require vertical screwdriver access **from above the PCB** to clamp wires. Inside a closed aluminium enclosure (especially one carrying a top-mounted heat spreader/lid), speakers cannot be connected or disconnected without disassembling the chassis.
  3. **Scrambled right-edge connector sequence:** From top (`y = 0`) to bottom (`y = 152`), the East-edge connectors are ordered **`SPK 2 (J2)` → `SPK 1 (J1)` → `SPK 4 (J4)` → `SPK 3 (J3)` → `24V DC (J6)` → `SPK 5 (J5)`**. Putting the 24 V DC inlet between Speaker 3 and Speaker 5 and swapping channel pairs (`2,1,4,3,5`) guarantees wiring confusion.
  4. **Inaccessible Teensy USB port:** With `A1` starting at `y = 12.73 mm` (USB jack facing North), plugging a standard micro-USB cable for firmware flashing/debugging requires either an open chassis or routing a cable across the top of the PCB next to `U5`.
- **Fix:** Pick the actual enclosure **before** Rev C layout. Put **all rear I/O** (`J6` DC, `J1–J5` speakers in order `1–5`, `U5` optical, panel/edge RCA `J7`/`J9`, and optionally Teensy USB or an extension) along **one rear edge**, and put **only front-panel controls (`J8`)** on the opposite front edge. Replace fixed `MKDS` screw terminals with **pluggable 2-part Phoenix terminal blocks** (e.g., `MSTBA`/`MC` + removable plugs) or rear-panel binding posts/Speakon-style connectors so the enclosure stays closed during wiring.

### C3. Cantilevered Heat Spreader Geometry (`H1–H6`) & Live Copper Under Screw Heads

- **Evidence:** [`amplifier.kicad_pcb`](../hardware/rev-b/amplifier.kicad_pcb), [`Build notes.txt`](../hardware/rev-b/release/Build%20notes.txt) (line 10).
- **Findings:**
  1. **One-sided cantilevered clamping:** `U1`, `U2`, and `U3` sit at `x = 109.0 mm` (`y = 27, 76, 125 mm`). Their six M2.5 spreader mounting holes `H1–H6` (2.7 mm drill) are **all placed at `x = 102.0 mm` (`dx = -7.0 mm`, `dy = ±13.0 mm`)**—entirely to the LEFT of the ICs, with zero holes on the right (`+X`) side. Tightening screws on only one side of a top-mounted spreader tilts/cantilevers the bar, creating non-uniform TIM compression (high thermal resistance / air gap on one side) or crushing the TSSOP package leads on the other.
  2. **Tall-component clearance & coplanarity trap:** The `TPA3116D2DAD` exposed top pad is only **~1.15 mm** above the PCB, yet `C117/C120/C217/C220/C317/C320` (**10.2 mm tall** electrolytics) sit directly above/below each IC at `x = 111.0 mm`, and `L1–L10` (**4.5 mm tall**) sit just to the right. Bridging all three ICs (`109 mm` span) with one flat spreader requires a precision-machined stepped pedestal bar clearing 10.2 mm caps while maintaining ~±0.1 mm coplanarity across three reflow-soldered ICs—yet no mechanical drawing, tolerance stackup, or BOM item exists for this spreader.
  3. **Live copper traces under mounting-hole screw heads/washers:** An M2.5 screw head is ~4.5–5.0 mm Ø (washer ~6.0 mm Ø, radius `3.0 mm` from hole center). Direct geometric extraction of `amplifier.kicad_pcb` shows:
     - **`H6` (`102, 138`):** **`PV24` (+24 V!) on `F.Cu` runs `2.49 mm` from hole center** (`1.14 mm` from the drill edge!).
     - **`H2` (`102, 40`) & `H3` (`102, 63`):** **`PWM_SYNC` on `B.Cu` runs `1.92 mm` from hole center** (`0.57 mm` from the drill edge!).
     Relying solely on "insulated spreader fixings" in `Build notes.txt` to prevent a +24 V short to an aluminium heatsink is unacceptable mechanical practice.
- **Fix:** Place symmetric mounting holes on **both sides** (or centered top/bottom on the IC axis `x = 109` with bulk caps moved clear of the thermal bar), enforce ≥3.5 mm copper/component keepout rings on all layers around every mounting hole, and use compliant gap pads (e.g., 1.5–2.0 mm soft silicone pads, ≥3 W/m·K) with a documented mechanical drawing of the spreader and chassis thermal path.

### C4. Poor Class-D Power-Stage & Programmatic Staircase PCB Routing

- **Evidence:** [`amplifier.kicad_pcb`](../hardware/rev-b/amplifier.kicad_pcb), [`PCB layout.pdf`](../hardware/rev-b/release/PCB%20layout.pdf) (pages 2, 4, 5).
- **Findings:**
  1. **Staircase / grid-pathfinder routing across the entire board:** Of **6,291 total copper segments**, **4,229 (67.2%) are shorter than 0.5 mm**, and **495 use non-45° arbitrary angles**. Single 35 mm speaker traces (`SPK1N`, `SPK2P`, `SPK3N`, `SPK4P`, `SPK5N`) are broken into **54–103 jagged micro-segments**; `BCLK` (12.288 MHz) is **79.3 mm long in 160 segments** across 3 layers; `V3V3` is **292.9 mm long in 303 segments** down to **0.19 mm wide**. This is unmistakable evidence of automated/scripted grid routing rather than layout-aware analog/Class-D engineering.
  2. **High-inductance `PVCC` decoupling loops on `U1–U3`:**
     - `PV24` leaves pins 18, 19, 31, 32 as **`0.38 mm`-wide traces for 3.6–4.9 mm** before widening to 1.0 mm.
     - `C118`/`C121` (100 nF 50 V high-frequency bypass) sit **7.57 mm from IC center** (~2.7 mm past the package ends) via those narrow 0.38 mm traces, instead of tight against the PVCC/PGND pins per TI's TPA3116D2EVM layout.
     - `C119`/`C122` (1 nF C0G HF bypass) are placed on the **bottom layer (`B.Cu`)** connected through a **single 0.35 mm via**—the via inductance alone (~0.8–1.2 nH) defeats the entire purpose of a 1 nF RF bypass cap.
     - `C117`/`C120` (100 µF bulk electrolytics) sit **17.6 mm away** from `U1` (and likewise for `U2`/`U3`), and all `PV24` vias into the `In2.Cu` plane are located at those distant bulk caps rather than right at the IC PVCC pins.
  3. **Narrow switching output necks & bottom-side bootstrap/snubbers:** All ten switching outputs (`U1_OUT*`, `U2_OUT*`, `U3_OUT*`, carrying 400 kHz PWM at up to ~3.2 A peak) exit the pads at **`0.38 mm` width for 2.5–3.4 mm** before widening to `1.15 mm`, and tap off through a **single 0.30 mm via** to bottom-side bootstrap capacitors (`C105–C108`) and RC snubbers (`C109–C112`, `R101–R104`). Placing snubbers across a via onto the back side adds series inductance right where minimum loop inductance is needed to damp 400 kHz edge ringing.
  4. **Split differential speaker loops:** For every speaker channel, one pole (`SPK1P`, `SPK2N`, `SPK3P`, `SPK4N`, `SPK5P`) stays on `F.Cu` (~22 mm) while its paired return pole (`SPK1N`, `SPK2P`, `SPK3N`, `SPK4P`, `SPK5N`) drops through two vias to `B.Cu` (~43 mm, nearly 2× the length) separated laterally by 10–15 mm. This creates large differential current loops right at the board edge.
- **Fix:** Re-layout the `TPA3116D2` power stages closely following **TI's TPA3116D2EVM (`SLOU336`) copper geometry**: wide polygons/pours directly onto `PVCC`, `GND`, and `OUT*` pins; `1 nF` + `100 nF` HF bypass caps and bootstrap caps on the **top side** immediately adjacent to the pins with multi-via stitching straight to `In1.Cu` (`PGND`) and `In2.Cu` (`PV24`); tight, symmetric top-side inductor/capacitor placement with paired differential routing to the terminals; and clean manual/45° routing for clocks, power, and analog audio.

### C5. Unvalidated Software/Clocking Bet (`Teensy 4.0` TDM + Async S/PDIF + Shared I2C)

- **Evidence:** [`Build notes.txt`](../hardware/rev-b/release/Build%20notes.txt) (lines 23–25), [`processor-and-controls.kicad_sch`](../hardware/rev-b/processor-and-controls.kicad_sch).
- **Findings:**
  1. **Zero firmware written or bench-tested before PCB release:** The architecture pivots away from the `ADAU1452` DSP recommended in `DEVELOPMENT-PLAN.md` (line 29) to a `Teensy 4.0` running **simultaneous 48 kHz 24-bit 8-slot TDM TX+RX (`SAI1` to `PCM3168A`) + asynchronous optical S/PDIF RX (`SPDIF_IN` on D15) for both 44.1 kHz and 48 kHz + non-PCM bitstream detection/mute + 6-channel LR4 crossover/limiter DSP + UI**.
  2. **Known Teensy Audio Library constraints:** The stock Teensy Audio Library runs at **44.1176 kHz / 16-bit / 16-slot TDM**, not 48 kHz / 24-bit / 8-slot TDM, and standard `AudioInputSPDIF3` cannot run asynchronously alongside a master-clocked `AudioOutputTDM` without buffer slip/pops. Achieving the spec requires either custom bare-metal `SAI1`/`SPDIF` + software ASRC firmware or third-party forks (`AsyncAudioInputSPDIF3` + custom `AudioControlPCM3168A`), which are known on PJRC forums to suffer clock/DMA collisions and frame-sync (`LRCK` pulse width: 1-BCK pulse vs 50% duty) mismatches if not validated on hardware first.
  3. **Clock-frequency mismatch in `Build notes.txt`:** `Build notes.txt` specifies `MCLK = 24.576 MHz` (`512 fs`) and `BCLK = 12.288 MHz` (`256 fs`), whereas standard Teensy TDM generates `MCLK = 256 fs` (`12.288 MHz` at 48 kHz) unless SAI1 MCLK dividers are customized. (The `PCM3168A` supports both `256 fs` and `512 fs` SCKI for TDM, so hardware can work—but `TDM_RX` lacks the 33 Ω series damping resistor fitted on `MCLK`/`BCLK`/`LRCLK`/`TDM_TX`, and `BCLK` runs 79 mm across 3 layers.)
  4. **Codec I2C bus shared with off-board front-panel display (`J8`):** `U4` (`PCM3168A`) shares `SDA_DATA`/`SDA_CLOCK` (`Wire`, pins 18/19) with the external front-panel display cable (`J8` pins 6/7), even though **Teensy 4.0's second I2C bus (`Wire1`, pins D16/D17) is completely unused on the board** (`unconnected-(A1-D16/D17)`). Sharing the bus exposes critical codec configuration to off-board cable capacitance, ESD lockups, and OLED I2C refresh noise directly at `U4` pins 42/43.
- **Fix:** Prove the exact `Teensy 4.0` + `PCM3168A` TDM + Async S/PDIF (44.1/48 kHz + Dolby/DTS mute + cable pull) firmware on a bench setup **before** finalizing Rev C. On Rev C, move the front-panel display (`J8`) onto `Wire1` (D16/D17) with dedicated pull-ups and ESD/RC filtering, leaving `Wire` strictly local to `U4`, and add a 33 Ω series resistor on `TDM_RX` near `U4.8`.

### C6. Missing Input Overvoltage/Surge Protection & Under-Margined Fuse `F1`

- **Evidence:** [`dc-entry-and-rails.kicad_sch`](../hardware/rev-b/dc-entry-and-rails.kicad_sch), [`Bill of materials.csv`](../hardware/rev-b/release/Bill%20of%20materials.csv) (lines 8, 24).
- **Findings:**
  1. **Zero TVS / overvoltage protection on 24 V DC entry:** Hot-plugging a 24 V external brick across inductive DC leads into `600+ µF` of low-ESR capacitors causes inductive ringing that can exceed the **26 V recommended / 30 V absolute maximum** rating of `TPA3116D2` (as well as `F1`'s 32 V rating and `U7`'s 36 V max). There is also no input common-mode choke or EMI filter on `J6`.
  2. **Under-margined fast-acting 1206 fuse (`F1` = Eaton `3216FF7-R`, 7 A, 32 V):**
     - At `5 × 20 W` into 4 Ω (~84% real efficiency at 24 V/4 Ω, not the assumed 90%!) plus auxiliary rails (~2 W) and idle losses, DC input current is **~5.1–5.5 A** (higher if adapter voltage sags to 22–23 V).
     - Eaton specifies derating `3216FF` fast-acting chip fuses to **≤80% at 25 °C** (`5.6 A`), plus further thermal derating inside a sealed fanless aluminium enclosure at 50–60 °C PCB ambient (down to **~4.7–5.0 A**).
     - With a low melting integral ($I^2t = 3.62\text{ A}^2\text{s}$), a fast-acting 7 A 1206 fuse is prone to fatigue and nuisance blowing during plug-in inrush into 600+ µF or during the 10-second 5-channel full-power test.
  3. **Thin bulk capacitance for 5 channels:** `6 × 100 µF` (`EEEFK1H101P`, `200 µF` per stereo IC, rated ~670 mA ripple each) is less than half of TI's single-chip `TPA3116D2EVM` bulk decoupling (`2 × 220 µF` to `680 µF`) and will exhibit greater rail sag on bass peaks across an external adapter cable.
- **Fix:** Add an appropriately rated **TVS diode** (e.g., `SMBJ26A` / `SMCJ26A`, standoff 26 V, clamp <42 V—or 28 V/30 V class coordinated with TPA3116D2 abs max) and an input EMI filter (common-mode choke + ceramic bypass) at `J6`. Replace `F1` with a **time-lag / slow-blow fuse** (e.g., 8–10 A, ≥32–63 V, 2410 SMD or replaceable 5×20 mm / blade fuse holder—critical since a prototype with a soldered 1206 fuse requires hot-air rework if blown!). Increase per-stage bulk capacitance (e.g., `2 × 330 µF` or `2 × 470 µF` 35 V/50 V low-ESR per IC, plus a local bulk cap near `J6`/`Q1`).

---

## 3. High-Severity Electrical, Audio, and EMC Findings

### H1. Severe EMC / EU Standards Compliance Gaps (`EN 55032` / `EN 55035`)

- **Evidence:** `DEVELOPMENT-PLAN.md` (not published) (lines 46–50), [`amplifier.kicad_pcb`](../hardware/rev-b/amplifier.kicad_pcb), [`PCB layout.pdf`](../hardware/rev-b/release/PCB%20layout.pdf) (pages 3–5).
- **Findings:**
  1. **Zero ESD protection on every external interface:** Despite explicitly targeting `EN 55035` immunity (IEC 61000-4-2 ESD ±4 kV contact / ±8 kV air), there are **zero ESD diodes** on `J8` (finger-touched rotary encoder + I2C display, wired straight to non-5 V-tolerant Teensy 4.0 GPIOs and `V3V3`), `J7` (RCA L/R in), `J9` (Sub RCA out), or `J6` (24 V DC in). There are also no series resistors or RC debounce filters on `ENC_A`/`ENC_B`/`ENC_PUSH`.
  2. **Five long ceiling speaker cables with minimal RF filtering:** `J1–J5` drive 400 kHz Class-D outputs into multi-meter ceiling speaker runs (ideal radiated-emission antennas). The output filter uses only `10 µH` + `680 nF 1206 X7R` to `PGND`—**no differential capacitor across `SPK+`/`SPK-`**, **no Zobel damping network** (high-Q peaking when unloaded or into high-impedance tweeters), and **no high-frequency RF shunt caps (e.g., `1 nF–10 nF` 0603 C0G)** right at the connector pins to shunt 30–300 MHz harmonic energy above the 1206 capacitor's ~4 MHz self-resonant frequency.
  3. **Plane-split crossings on `B.Cu` against `In2.Cu` (`PV24`):** Inner layer 2 (`In2.Cu`) pours `PV24` on `x = 83..177 mm` and leaves `x = 0..83 mm` empty (except sparse signals). Because `B.Cu` traces couple closely to `In2.Cu` (not `In1.Cu` across the thick PCB core), signals on `B.Cu`—including differential analog inputs **`AF3P`, `AF3N`, `AF5P`**, `FAULT2/3`, and `V3V3`—**cross the `x = 83 mm` plane edge directly onto the noisy 24 V switching plane**, while `BCLK`, `LRCLK`, `TDM_TX`, `SDA_DATA`, and `SDA_CLOCK` run on `B.Cu`/`In2.Cu` with broken return paths and broadside overlap.
  4. **No chassis-ground strategy:** Corner mounting holes `H7–H10` are all **unplated (NPTH)** with no option (plated pad + selectable 0 Ω / RF Y-cap / RC footprint) to bond `PGND` to the aluminium enclosure at the rear I/O panel for shielding.
- **Fix:** Use a clean 4-layer stackup (**`F.Cu (sig+pwr) / In1.Cu (GND) / In2.Cu (GND + local PV24 island strictly under power stage) / B.Cu (clean, minimal routing)`**), keep ALL analog audio and digital clocks off `B.Cu` over `PV24`, add ESD arrays + RC filtering on `J8`/`J7`/`J9`, add differential caps + small C0G RF shunt caps (and optional common-mode ferrite footprints) at `J1–J5`, and provide plated chassis-bond pads (with DNP/0 Ω/10 nF options) at the rear mounting holes.

### H2. Codec Analog Supply (`A5V`) Powered from Noisy Switching Regulator `U7`

- **Evidence:** [`dc-entry-and-rails.kicad_sch`](../hardware/rev-b/dc-entry-and-rails.kicad_sch).
- **Findings:** `U7` (`TSR 1-2450`, a non-isolated switching buck with ~50–75 mVpp output ripple) generates `V5`, which powers Teensy 4.0 (spiky digital load), relay coil `K1` (30 mA inductive switching), optical receiver `U5`, **and**—separated only by a single ferrite bead `FB1` (`BLM21PG221SN1`) and `C603` (22 µF)—the precision analog 5 V rail **`A5V`** for `PCM3168A` (`VCCAD1/2`, `VCCDA1/2`). At audio and sub-MHz buck switching frequencies, a ferrite bead provides near-zero attenuation (`<0.5 Ω` impedance), coupling digital/buck noise straight into the ADC/DAC analog rails—especially ironic given the spec's goal of **"low audible hiss with sensitive satellite speakers at close range"** and the fact that a quiet linear `V12` rail (`U8`) is already present on the board!
- **Fix:** Derive `A5V` from a dedicated **low-noise 5 V LDO** (e.g., `LP5907`/`TPS7A20`/`TPS7A49` or `AMS1117`/`MCP1702` from `V12`, or a low-noise 5 V LDO fed from a ~6.5–7 V buck/pre-regulator, noting `PCM3168A` draws ~70 mA analog → ~0.49 W if dropped from 12 V, so a SOT-223/DPAK LDO handles it easily).

### H3. `TPA3116D2` Circuit Omissions & Miscalibrated `PLIMIT`

- **Evidence:** [`power-stage-1.kicad_sch`](../hardware/rev-b/power-stage-1.kicad_sch), [`power-stage-2.kicad_sch`](../hardware/rev-b/power-stage-2.kicad_sch), [`power-stage-3.kicad_sch`](../hardware/rev-b/power-stage-3.kicad_sch), [`dac-to-power-stages.kicad_sch`](../hardware/rev-b/dac-to-power-stages.kicad_sch).
- **Findings:**
  1. **Missing `AVCC` RC filter:** `U1/U2/U3` pin 17 (`AVCC`) is tied directly to noisy `PV24` without TI's standard `10 Ω` + `1 µF` RC filter (used on `TPA3116D2EVM` to isolate internal analog/GVDD circuitry from PVCC switching transients).
  2. **Miscalibrated `PLIMIT` threshold:** `R111/R112` (`100 kΩ`/`100 kΩ`) set $V_{\text{PLIMIT}} = 0.5 \times V_{\text{GVDD}} \approx 3.45\text{–}3.55\text{ V}$. Per TI's TPA3116D2 datasheet table, $V_{\text{PLIMIT}} = 3.3\text{ V}$ limits at `12.67 Vrms` (~40 W into 4 Ω), so `3.5 V` limits around **~13.5–14 Vrms (~45–49 W/ch into 4 Ω)**—more than **double** the 20 W/ch target! Meanwhile, the DAC attenuator (`5.6 kΩ` / `7.5 kΩ` / `5.6 kΩ` into `60 kΩ` single-ended / `120 kΩ` diff) yields ~`0.387×` attenuation, so `2.83 Vrms` DAC full-scale produces `1.09 Vrms × 10 = 10.9 Vrms` (**~30 W/ch**, ~150 W total = ~180 W DC). A firmware bug driving 0 dBFS on all 5 channels will overload the 144 W (6 A) external adapter without `PLIMIT` intervening.
  3. **Unused `U3` right half-bridge actively switching into snubbers:** `U3`'s unused right channel has inputs AC-grounded (`C301/C302`), which is good, **but** still populates bootstrap caps (`C307/C308`) and RC snubbers (`C311/R303`, `C312/R304` = 330 pF + 10 Ω to `PGND`) on `U3_OUTPR`/`U3_OUTNR`. That unused bridge switches rail-to-rail at 400 kHz into two 330 pF capacitive loads, wasting idle power and radiating switching noise unnecessarily (alternatively, `U3` could be configured in **PBTL mode** for speaker 5, cutting its $R_{DS(on)}$ losses in half, or the unused output snubbers omitted per TI guidance).
  4. **Unnecessary note in `Build notes.txt` about `L7812` heating:** `U8` (`L7812CDT`) only feeds `U9` (`TLV9352`, ~3 mA quiescent + ~0.2 mA into a 10 kΩ sub input) and a `20 kΩ` divider (0.6 mA) → total dissipation is ~0.12 W (cold). Telling the assembler to "monitor L7812 case temperature with a sustained subwoofer tone" suggests the author did not calculate its actual load current.
- **Fix:** Add `10 Ω` + `1 µF` RC filter on `AVCC` for each `TPA3116D2`. Set `PLIMIT` closer to the 20–25 W hardware ceiling (e.g., `~2.25–2.5 V`, such as `47 kΩ` to `PGND` / `100 kΩ` to `GVDD` → ~9.0–10.0 Vrms ≈ 20–25 W/ch into 4 Ω), or document why headroom is intentionally higher. Remove `C311/C312/R303/R304` on `U3`'s unused outputs (or convert `U3` to PBTL for channel 5).

### H4. Audio Signal-Path Capacitor Nonlinearities & `PCM3168A` Reference Decoupling

- **Evidence:** [`Bill of materials.csv`](../hardware/rev-b/release/Bill%20of%20materials.csv), [`codec-and-analogue-inputs.kicad_sch`](../hardware/rev-b/codec-and-analogue-inputs.kicad_sch), [`powered-subwoofer-output.kicad_sch`](../hardware/rev-b/powered-subwoofer-output.kicad_sch).
- **Findings:**
  1. **X7R ceramics under high DC bias in series audio paths:**
     - `C614` (subwoofer AC coupling cap) is a **`10 µF 16 V` 1206 X7R ceramic** with **6.0 V DC bias** (`VBIAS`) across it carrying the highest-amplitude, lowest-frequency audio signal (20–120 Hz). X7R MLCCs suffer severe capacitance loss (40–70%) and nonlinear ferroelectric 2nd/3rd-harmonic distortion under DC bias.
     - `C413`/`C415` (`2.2 µF 16 V` 0805 X7R) on the RCA ADC inputs sit at **2.5 V DC bias** (`VCOMAD`), introducing avoidable input distortion and microphonics.
     - `C1–C10` (`680 nF 50 V` 1206 X7R) sit directly across the BTL speaker outputs (0–24 V swing, 12 V DC average). While TI's EVM BOM does list 1206 X7R 680 nF caps as a low-cost baseline, film caps (MKP/MKT) or higher-voltage-rated ceramics materially improve THD+N and reliability.
  2. **Missing `0.1 µF` parallel HF bypass on `PCM3168A` reference pins & long `VCOMAD` net:** `VREFAD1` (`C407`), `VREFAD2` (`C408`), `VCOMAD` (`C409`), and `VCOMDA` (`C410`, placed **6.21 mm** from pin 15) each have only a single `10 µF` 0805 cap with no parallel `0.1 µF` ceramic. Furthermore, `VCOMAD` (pin 1, `10 kΩ` output impedance, `1 µA` max drive!) is routed **26.9 mm in 89 segments** around the codec to tie 10 ADC pins directly to it; TI allows AC-coupling unused inputs to `AGNDAD` with small capacitors instead of running `VCOMAD` as a 27 mm antenna around the IC.
  3. **Differential audio pair asymmetry:** `DAC1–DAC6` and `AF1–AF5` are not routed as coupled differential pairs—for example, `AF2P` is `63.6 mm` while `AF2N` is `46.3 mm` (`17.3 mm` skew), and `DAC4P/N`, `DAC5P/N`, `DAC6P/N`, and `AF4P/N` split their `+` and `-` legs onto **different copper layers** (`F.Cu` vs `In2.Cu` vs `B.Cu`), degrading common-mode rejection of Class-D switching noise.
- **Fix:** Use a bipolar audio electrolytic (e.g., Nichicon Muse ES / `10–22 µF 25 V`) or film cap for `C614` (sub out) and film/C0G or higher-voltage/bipolar caps for `C413`/`C415` (and `C101–C104` / `C201–C204` / `C301–C304`). Add `0.1 µF` parallel bypass caps close to `VREFAD1`, `VREFAD2`, `VCOMAD`, and `VCOMDA`, and route `DAC1–6` and `AF1–5` as tight, same-layer matched differential pairs.

### H5. Weak Power-Rail Routing & Minimal `U4` Thermal/Ground Via Array

- **Evidence:** [`amplifier.kicad_pcb`](../hardware/rev-b/amplifier.kicad_pcb), [`PCM3168A_PAP64.kicad_mod`](../hardware/rev-b/Amp.pretty/PCM3168A_PAP64.kicad_mod).
- **Findings:**
  - `V3V3` (supplying `PCM3168A` DVDD, `U6`, pull-ups, and the external front-panel display at `J8`) snakes **292.9 mm across 3 layers with 8 vias** at **`0.19–0.22 mm` width** (`~7.5–8.5 mil`)! A narrow 293 mm trace feeding both an OLED display and a codec's digital core guarantees significant supply bounce.
  - `A5V` narrows down to **`0.20–0.21 mm`** near `U4`.
  - `U4` (`PCM3168A` 64-pin HTQFP PowerPAD, `7.25 × 7.0 mm` exposed ground pad) has **only 2 thermal/ground vias** (`0.30 mm` drill), positioned just `0.179 mm` from the 9-window solder paste apertures (risking solder wicking into untented vias if not plugged/capped, while providing poor ground/thermal impedance compared to a standard 3×3 or 4×4 array of plugged/tented vias).
  - `V3V3` comes exclusively from Teensy 4.0's onboard 250 mA linear regulator (estimated ~70–110 mA total load—feasible, but tight if a bright LCD/TFT backlight is attached to `J8`, and with no current limiting against front-panel cable shorts).
- **Fix:** Widen `V3V3` and `A5V` to ≥0.5–0.8 mm (or local pours) with star routing separating `J8` display power from `U4` DVDD; add a 3×3 or 4×4 via-in-pad (filled/capped or properly paste-masked) ground array under `U4`; and consider a dedicated onboard 3.3 V LDO (or at minimum a resettable polyfuse/RC filter feeding `J8` pin 5).

---

## 4. DFM, Assembly, Bring-Up, and Maintainability Issues

### M1. Zero Reference Designators and Missing Pinout/Polarity Labels on Silkscreen

- **Evidence:** [`amplifier.kicad_pcb`](../hardware/rev-b/amplifier.kicad_pcb) (`SilkS refs: 0, Fab refs: 232`), [`PCB layout.pdf`](../hardware/rev-b/release/PCB%20layout.pdf) (page 6).
- **Findings:** Every single one of the **232 component reference designators** (`R101`, `C117`, `U1`, `Q1`, `F1`, `J6`, etc.) is placed on `F.Fab`—**none appear on `F.SilkS` or `B.SilkS`**. Furthermore, `J6` (`VIN 24V`) has **no `+24V` / `GND` polarity silkscreen**, `J7` has no `L`/`R`/`G` pin labels, `J8` has no pin-1/signal markings, `J9` has no `+`/`-`, and `U1–U9` have no silkscreen IDs. Debugging, reworking, or inspecting a first-article prototype with a blank silkscreen wastes hours and invites polarity mistakes.
- **Fix:** Move all key reference designators (at minimum all ICs, connectors, fuse, transistors, diodes, relay, electrolytics, inductors, and test points—ideally all passives where space allows) onto `F.SilkS`, and add explicit pin-1 and polarity/signal silkscreen labels on `J1–J9`, `F1`, `A1` (`USB` arrow), and `C117–C320`.

### M2. Double-Sided SMT Assembly Penalty for 49 Passives on a Mostly Empty Board

- **Evidence:** [`Component positions.csv`](../hardware/rev-b/release/Component%20positions.csv) (lines 2–50), [`PCB layout.pdf`](../hardware/rev-b/release/PCB%20layout.pdf) (page 7).
- **Findings:** The board is a spacious **`178 × 152 mm` (`271 cm²`)** with huge open regions, yet **49 SMD passives** (bootstrap caps, snubbers, `C115/116/119/122`, and **one lone resistor `R507` under `U4`**) are placed on the bottom side (`B.Cu`). This forces **two-sided SMT assembly** (second stencil, second pick-and-place setup, second reflow pass, and bottom-side glue/support fixtures during THT wave/selective soldering), adding unnecessary cost and failure risk for a low-cost one-off prototype.
- **Fix:** Move all 49 passives to the **top side (`F.Cu`)** to achieve **100% single-sided SMT assembly** (which also fixes the via inductance on `C119/C122` and the snubbers!).

### M3. Zero Test Points, Zero Status LEDs, and No Debug Header

- **Evidence:** [`Bill of materials.csv`](../hardware/rev-b/release/Bill%20of%20materials.csv), `DEVELOPMENT-PLAN.md` (not published) (line 33).
- **Findings:** `DEVELOPMENT-PLAN.md` explicitly states: *"The practical consequence is to specify the acceptance tests before layout, **expose their test points**, and include an instrumented first article in the quote."* Yet Rev B has **zero test points (`TP*`)**, **zero power/fault status LEDs**, and no UART/debug header. Probing `MCLK`, `BCLK`, `LRCLK`, `TDM_TX/RX`, `SPDIF`, `PWM_SYNC`, `FAULT1–3`, `VCOMAD`, `A5V`, `V5`, `V12`, `V3V3`, or `DAC1–6` requires precarious probing directly on 0.5 mm-pitch QFP pins or unlabeled 0603 pads.
- **Fix:** Add labeled 1.2–1.5 mm test pads (plus nearby `PGND` scope-ground loops!) for all rails (`VIN24`, `PV24`, `V12`, `V5`, `A5V`, `V3V3`), digital audio clocks/data, `SPDIF`, `PWM_SYNC`, `FAULT1–3`, `AMP_EN`, `AMP_MUTE`, and `DAC1–6` / `SUBDRV`. Add simple LED indicators (with disable jumpers if desired) for `PV24`, `V5`/`V3V3`, and `FAULT`.

### M4. Unreadable "Netlist-Dump" Schematics

- **Evidence:** [`Amplifier schematic.pdf`](../hardware/rev-b/release/Amplifier%20schematic.pdf) (pages 2–10).
- **Findings:** Every single schematic sheet has **zero junctions (`0`)** and **zero component-to-component wires**—every resistor, capacitor, inductor, and IC sits isolated in a 3-column spreadsheet grid with tiny net labels stubbed onto each pin (e.g., `power-stage-1.kicad_sch`: 37 symbols, 100 short stubs, 100 labels, 0 junctions). While electrically parseable by KiCad, this makes visual peer review nearly impossible—you cannot see RC dividers, differential pairs, filter topologies, or supply bypass groupings without manually mentally reconstructing the netlist (which is how issues like missing `AVCC` filtering and miscalibrated `PLIMIT` slip through unnoticed!).
- **Fix:** Redraw the schematics with conventional connected circuit topologies (left-to-right signal flow, top-to-bottom power-to-ground, explicit wires, standard `GND`/rail power symbols, and block annotations with calculated gain/filter/limit equations).

### M5. Incomplete BOM (81% Unspecified MPNs) & Fragile Manual Teensy Modification

- **Evidence:** [`Bill of materials.csv`](../hardware/rev-b/release/Bill%20of%20materials.csv), [`Build notes.txt`](../hardware/rev-b/release/Build%20notes.txt) (line 12).
- **Findings:**
  1. **180 of 222 fitted components (33 of 55 BOM lines = 81.1%)** have blank MPNs (`"Assembler selection"`), including critical parts where dielectric, package height, ESR, or tolerance directly affects circuit behavior (`C1–C10` output filter caps, `C614` sub coupling cap, `R612–R615` 0.1% 25 ppm thin-film resistors, `L11` 47 µH inductor, `C105–C108` bootstrap caps). Turnkey assemblers (like JLCPCB/BvR) will either kick the BOM back or substitute low-grade parts.
  2. **Manual knife-cut on Teensy 4.0 (`VUSB`/`VIN`):** Requiring an assembler to slice a trace on the Teensy PCB and ohmmeter-verify it is error-prone. If missed, plugging USB while 24 V is powered shorts the PC's 5 V USB rail against `U7` (`TSR 1-2450`).
- **Fix:** Populate verified, in-stock MPNs (and LCSC/Mouser/DigiKey codes) for 100% of BOM lines. For Teensy power, either add a simple Schottky/ideal-diode OR-ing circuit (or a 2-pin jumper disconnecting `V5` from `A1.VIN` during bench USB flashing, or clearly socket `A1` with female headers so a pre-modified Teensy plugs in cleanly).

---

## 5. Process, Architecture, and Documentation Critique

1. **Premature jump to custom PCB Gerbers:** `PROTOTYPE-BRIEF.md` (not published) laid out an excellent disciplined sequence—prove DSP, clocking, and six line outputs on modules first; add one power stage; test five-channel thermal/supply behavior; *then* warrant a custom PCB. `DEVELOPMENT-PLAN.md` (not published) (line 40) also requires an engineering review of schematic, TI layout deviations, gain/clock budgets, heat path, and standards scope *before layout release*. Rev B bypassed all bench and firmware validation and generated a full fabrication zip directly. For a one-off board with zero home bench equipment, fabricating Rev B now carries a near-100% probability of requiring at least one—likely two—board respins.
2. **Contradictory and stale project documentation:**
   - `DEVELOPMENT-PLAN.md` (not published) contradicts itself: line 7 introduces Rev B (`Teensy 4.0 + PCM3168A`), line 25 still describes the obsolete Rev A single-U1 schematic in `hardware/`, and line 29 still specifies an `ADAU1452` DSP daughterboard!
   - `PROVISIONAL-SPEC.md` (not published) and `bench.md` (not published) still reflect the abandoned 48 V / 5 × 60 W / TPA3255 architecture.
   - Obsolete Rev A files (`hardware/amplifier.kicad_sch`, `hardware/speaker-outputs.kicad_sch`, `hardware/Amplifier.kicad_sym`, and PDFs) sit loose in `hardware/` next to `hardware/rev-b/` with no archival note.
3. **False confidence from automated CAD checks:** [`Layout verification.txt`](../hardware/rev-b/release/Layout%20verification.txt) and [`KiCad DRC.txt`](../hardware/rev-b/release/KiCad%20DRC.txt) verify netlist equivalence and 0.18 mm clearance rules, which creates an illusion of release-readiness while missing fundamental electrical, thermal, EMC, and mechanical showstoppers.

---

## 6. Recommended Action Plan (Path to a Working Rev C)

1. **Freeze fabrication of Rev B.** Do not send `Rev B fabrication.zip` to a PCB fab or PCBA house.
2. **De-risk firmware & clocking on the bench first (~€60–100):** Wire a `Teensy 4.0` + `PCM3168A` breakout + active 3.3 V TOSLINK receiver (`PLR135/T10` or equivalent) + rotary encoder/I2C OLED on a breadboard/perfboard. Prove **48 kHz 6-out / 2-in TDM + Async S/PDIF (44.1 & 48 kHz + non-PCM mute + cable pull) + LR4 crossover + `Wire1` display** before touching PCB layout.
3. **Lock the enclosure and thermal mechanicals first:** Select a stock extruded aluminium enclosure (e.g., Hammond 1455/1457 or Modushop/Fischer) and draw the exact rear/front panel cutouts and stepped heat-spreader block (symmetric mounting holes, gap pads, thermal resistance calculation to chassis).
4. **Execute a clean Rev C schematic & single-sided PCB redesign:**
   - Redraw schematics with real wires and design notes.
   - Replace `TORX1350A(F)` + `U6` + `L11` with a verified active 3.3 V optical receiver.
   - Put all rear I/O (`J6`, `J1–J5` pluggable in order 1–5, optical, RCA in/sub) on one edge and `J8` (front panel, on `Wire1` with ESD + RC) on the opposite edge.
   - Add TVS + EMI filter + replaceable slow-blow fuse (`F1`) + adequate bulk capacitance on 24 V entry; add dedicated low-noise 5 V LDO for `A5V`; add `10 Ω`/`1 µF` `AVCC` filters; recalibrate `PLIMIT` to ~22–25 W/ch; clean up `U3` unused half-bridge (or use PBTL); upgrade `C614`/`C413`/`C415` out of DC-biased X7R.
   - Re-route manually (no jagged grid autorouting!) as **single-sided SMT (`F.Cu` only)** following TI's `TPA3116D2EVM` switching loops, matched differential `DAC`/`AF` pairs, continuous `In1.Cu`/`In2.Cu` ground reference, HF RF caps on `J1–J5`, plated chassis-bond options on `H7–H10`, full silkscreen reference/polarity labels, and labeled test points + status LEDs.
   - Populate 100% verified, in-stock MPNs in the BOM and reconcile `DEVELOPMENT-PLAN.md` so one single source of truth describes Rev C.
