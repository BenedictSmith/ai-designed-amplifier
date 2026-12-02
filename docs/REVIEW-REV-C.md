# Critical Engineering Review — Rev C Schematic, Mechanical Study & Bench Firmware

**Date:** 2026-11-27  
**Scope reviewed:** [`hardware/rev-c/`](../hardware/rev-c/) (12-sheet KiCad 7 schematic, [`Rev C schematic.pdf`](<../hardware/rev-c/Rev C schematic.pdf>), [`Schematic ERC.txt`](<../hardware/rev-c/Schematic ERC.txt>), [`Engineering BOM.csv`](<../hardware/rev-c/Engineering BOM.csv>), [`Panel and heat spreader study.pdf`](<../hardware/rev-c/Panel and heat spreader study.pdf>), [`REVIEW-STATUS.md`](../hardware/rev-c/REVIEW-STATUS.md), custom footprints in [`Amp.pretty/`](../hardware/rev-c/Amp.pretty/)), [`firmware/bench/`](../firmware/bench/) (`main.cpp`, `OpticalInput.cpp/.h`, `platformio.ini`, `README.md`), and updated `DEVELOPMENT-PLAN.md` (not published) / `hardware/README.md` (not published).

---

## Executive Verdict: **MAJOR STEP FORWARD — APPROVED FOR BENCH BRING-UP; RESOLVE 5 DESIGN ITEMS BEFORE FREEZING PCB LAYOUT**

Rev C represents a genuinely disciplined engineering turnaround from Rev B. Most importantly, the effort **stopped rushing to autorouted Gerbers**: Rev B is properly quarantined on fabrication hold, a real compilable 48 kHz / 24-bit TDM + Async S/PDIF bench firmware exists ([`firmware/bench/`](../firmware/bench/)), every fitted BOM line now has an MPN and supplier link, all rear I/O has been consolidated onto one panel with pluggable speaker headers in physical order 1–5, and nearly every critical defect from [`PCB-REVIEW.md`](REVIEW-REV-B.md) has been addressed with concrete engineering changes.

**However, a detailed schematic, datasheet, mechanical, and firmware audit turns up several newly introduced hardware/mechanical traps and firmware edge cases** that should be resolved *before* committing Rev C to PCB layout.

### Disposition of Rev B Review Items

| Rev B ID | Topic | Rev C Status | Assessment |
| --- | --- | --- | --- |
| **C1** | Optical receiver (`U5`) | **Closed (pending sample check)** | Replaced EOL 5 V `TORX1350A(F)` + `U6` + `L11` with active 3.3 V Cliff `FCR684205R` + `30 pF` output cap (`C507`). Pinout (`1=VOUT, 2=GND, 3=VCC`) matches Cliff datasheet. Still verify 1:1 footprint against physical sample. |
| **C2** | Enclosure & connector I/O | **Substantially closed** | All rear I/O moved to one end (`SPK 1–5` in order on pluggable Phoenix `1757242`/`1757019`, `24V`, `OPT`, `RCA L/R`, `SUB`, `SERVICE USB`); front controls (`J8`) on opposite end. See **RC-2** below for Hammond `1455T` thermal/edge-clearance caveats. |
| **C3** | Heat spreader & keepouts | **Partially closed** | Independent symmetric M2.5 saddles (`±11 mm`) with 4-layer `3.6 mm` keepouts (`Spreader_M2_5.kicad_mod`) fix Rev B's cantilever and live-copper-under-screw hazards. See **RC-2** for slide-in lid contact & tall THT film cap interference. |
| **C4** | Switching-loop PCB layout | **Deferred appropriately** | No premature PCB routed; TI `TPA3116D2EVM` adopted as manual placement reference after bench verification. |
| **C5** | Zero-firmware clocking & shared I2C | **Substantially closed (bench pending)** | Real 48 kHz 24-bit TDM + Async S/PDIF + IEC 61937 burst-muting firmware compiled (`teensy40-bench.hex`), front display moved to `Wire1` (`D16/D17`), `33 Ω` added on `TDM_RX` (`R408`). See **RC-4** for firmware issues to fix/verify on bench. |
| **C6** | DC entry surge, fuse, bulk cap | **Partially closed (new issues)** | Upgraded to 8 A time-lag 5×20 mm fuse (`F1`), `SMBJ26CA` TVS (`D3`), `TPS26631` eFuse (`U10`), Fair-Rite ferrite, and `6 × 220 µF` bulk caps. See **RC-1** for OVP, latch-off, and 40 V FET mismatch bugs. |
| **H1** | ESD, speaker RF, chassis bond | **Closed (layout pending)** | Added bidirectional ESD on RCA/Sub (`DESD5V0S1BA`), unidirectional ESD + RC + PTC on `J8` (`PESD3V3U1UL`), `1 nF 100 V C0G` shunt + differential RF caps on `J1–J5`, and plated `Chassis_bond_M3` (`H7/H8`) with `R710`/`C710`. See **RC-3** on `F2` PTC drop. |
| **H2** | Quiet codec analog `A5V` | **Closed (over-engineered)** | Dedicated `TSR 1-2465` (`U11`) + `LT1963AEQ` (`U12`) LDO gives a very clean `5.03 V` `A5V`. See **RC-5** on cost/complexity vs deriving from existing `V12`. |
| **H3** | `TPA3116D2` `AVCC`, `PLIMIT`, `U3` | **Partially closed** | Added `10 Ω`/`1 µF` `AVCC` filters (`R114/C123`, etc.) and removed unused `U3` snubbers. See **RC-3** on `PLIMIT` clipping below 20 W at min `GVDD`. |
| **H4** | Signal caps & codec refs | **Closed (THT caveat)** | `C614` is now bipolar electrolytic (`ECE-A1EN100U`), `C1–C10` upgraded to `100 V X7R`, `100 nF` bypasses added to all 4 codec refs (`C450–C453`), unused ADC3–6 AC-grounded (`C454–C461`). See **RC-2** on 12× THT film caps `C101–C304`. |
| **H5** | `U4` ground vias & rail widths | **Closed (fab-cost note)** | `PCM3168A_PAP64.kicad_mod` now has a 3×3 `0.25 mm` via array under pad 65 (note VIPPO fab surcharge on 4-layer boards). |
| **M1–M5** | Silkscreen, 1-sided SMT, TPs, schematics, BOM | **Mostly closed** | Added 34 test pads, 6 Keystone scope ground loops, 5 status LEDs, `J10` UART header, `JP1` power shunt, 100% MPN BOM, and wired passive sub-networks. See **RC-5** for remaining BOM stock, schematic, and ERC items. |

---

## 1. High-Priority Rev C Findings (Fix Before PCB Layout)

### RC-1. DC Entry Protection Stack (`U10` `TPS26631` + `Q1` `AOD4185` + `D3` `SMBJ26CA`) Has Three Real Design Flaws

- **Evidence:** [`dc-entry-and-rails.kicad_sch`](../hardware/rev-c/dc-entry-and-rails.kicad_sch), [`REVIEW-STATUS.md`](../hardware/rev-c/REVIEW-STATUS.md) (line 20).
- **Findings:**
  1. **`OVP` threshold (`25.2 V` nom / `24.65 V` min) is too tight for a real 24 V ±5% adapter:** `R620 = 200 kΩ` / `R621 = 10 kΩ` sets $V_{\text{OVP}} = 1.2\text{ V} \times (1 + 200/10) = 25.2\text{ V}$ nominal, with datasheet threshold + resistor tolerance reaching down to **`24.65 V`**. Standard regulated 24 V ±5% EU adapters are legally specified up to **`25.2 V` DC** steady-state (and routinely overshoot 0.3–0.8 V on a 5 A → 0 A audio load release). Because `TPA3116D2` is rated to **`26.0 V` recommended / `30.0 V` absolute maximum**, setting `OVP` at `25.2 V` creates high risk of nuisance disconnects on an in-spec PSU.
  2. **`MODE` floating = LATCH-OFF with `ILIM` tight against the 5-channel load:** Leaving `U10` pin 12 (`MODE`) unconnected selects **latch-off** overcurrent response. With `R622 = 3.01 kΩ`, $I_{\text{ILIM}} = 18 / 3.01 = 5.98\text{ A}$ nominal (worst-case minimum ~`5.5–5.68 A` over datasheet tolerance)—sitting directly on top of the `5.59 A` 5-channel draw at `22 V` sag (`DEVELOPMENT-PLAN.md` line 29). Any transient bass burst or cable droop that nudges `ILIM` will **latch the amplifier dead until the user physically unplugs the 24 V plug**, because `SHDN` (pin 13), `FLT` (pin 15), and `PGOOD` (pin 17) are all left unconnected!
  3. **`D3` (`SMBJ26CA`) clamps above `Q1` (`AOD4185`) rating, and `Q1` duplicates `U10`'s native reverse-polarity driver:** `SMBJ26CA` has a maximum clamping voltage of **`42.1 V`** (at 14.3 A), which **exceeds `Q1` (`AOD4185`)'s `-40 V` $V_{DS(max)}$**—making `Q1` the weak link ahead of a 60 V eFuse (`U10`) and 100 V cap (`C620`). Furthermore, `TPS26631` has dedicated `BGATE` (pin 4) and `DRV` (pin 5) pins specifically meant to drive a single external 60 V N-channel blocking MOSFET for reverse-polarity protection; placing a separate 40 V P-FET (`Q1` + `D1` + `R601`) in series ahead of `U10` adds redundant pass-FET loss, heat, BOM parts, and a 40 V failure point.
  - *(Note: `C621 = 100 nF` on `dVdT` gives $t_{dVdT} = 20.8 \times 10^3 \times 24 \times 100\text{ nF} \approx 50\text{ ms}$, which ramps `1,320 µF` smoothly at `~0.64 A` inrush / `~7.6 W` average for 50 ms — that part of `U10` is well-sized!)*
- **Fix:**
  - Raise `OVP` to **~`26.5–27.0 V`** (e.g., `R620 = 215 kΩ` / `R621 = 10 kΩ` → `27.0 V` nom, ~`26.4–27.6 V` range—cleanly above 24 V ±5% + load-step overshoot and safely below `TPA3116D2`'s 30 V abs max).
  - Either tie `U10.MODE` to `PGND` (**auto-retry**) or wire `U10.FLT` and `U10.SHDN` to unused Teensy pins (`D12`/`D13`/`D22`) so firmware can log and recover faults gracefully; confirm `ILIM` margin on the actual adapter (note `TPS26631` max `ILIM` is 6 A).
  - Replace the redundant 40 V `Q1` P-FET circuit with either `U10`'s native `BGATE`/`DRV` 60 V N-FET topology (per TI datasheet Fig. 59) or at minimum upgrade `Q1` to a `-60 V` P-FET (e.g., `AOD4185` → `SQD50P06-15L` / `FDS4465` / `NTD2955` class ≥60 V).

### RC-2. Mechanical / Thermal Contradiction: Hammond `1455T2201` Extrusion vs Top-Lid Saddles & 12 Tall THT Film Caps

- **Evidence:** [`Panel and heat spreader study.pdf`](<../hardware/rev-c/Panel and heat spreader study.pdf>) (pages 1–2), [`Engineering BOM.csv`](<../hardware/rev-c/Engineering BOM.csv>) (line 3).
- **Findings:**
  1. **Hammond `1455T2201` has a slide-removable *belly* (bottom) plate, not a bolt-down top lid:** The thermal study (`mech-2.png`) draws three PCB-mounted aluminium saddles pressing upward via a secondary TIM into a flat `"LID"`. In a `1455T2201`, the top and side walls are a **one-piece closed extrusion**, and the PCB slides horizontally 220 mm into internal grooves from the end. Sliding a PCB with three saddles and soft gap pads along a 220 mm extrusion will shear/tear the TIM and gives no repeatable clamping force against the top wall.
  2. **Twelve tall THT WIMA MKS2 film caps (`C101–C304`) omitted from the saddle clearance check:** `mech-2.png` warns to clear the `10.2 mm` electrolytics and `4.5 mm` inductors, but Rev C replaced the `0603` bridge input coupling caps with **12 through-hole box film capacitors (`MKS2B041001C00KSSD`, `7.2 × 3.5 × 6.5 mm` tall)** right beside `U1–U3`'s input pins—directly inside the `±11 mm` saddle/fastener footprint! Because DC bias across `C101–C304` is small (~`0.5–1.0 V`) and common-mode across a balanced differential input (so even-order capacitance nonlinearity cancels), bulky 6.5 mm THT film caps here add 24 manual THT solder joints and severe saddle crowding for negligible audio benefit over SMD PPS film or `1206` C0G/NP0 (`220–470 nF` into `60 kΩ` = `5.6–12 Hz` high-pass corner!).
  3. **Rear-panel corner boss & height clearances:** On the `165 mm` wide Hammond panel (`159.5 mm` max PCB width), `SPK 1` at `X = 15 mm` (`1757019` plug left edge `~9.9 mm`) and `OPT` at `X = 145 mm` sit very close to Hammond's internal corner screw bosses and plastic bezel lip. Also verify vertical centerline offsets: `Phoenix 1757242` (`~4.5 mm` above PCB), `Molex 39-29-1028` (`~6.4 mm`), and `Cliff FCR684205R` (`~6.0 mm`) do not share the exact `16 / 16 / 18 mm` centers drawn on `mech-1.png` (which `mech-1.png` candidly flags as trial centers to reconcile on samples).
- **Fix:** Decide the real mechanical assembly method *before* laying out the PCB: either (a) bolt the three saddles directly to the top extrusion wall from outside with countersunk M3 screws into tapped saddle bosses (after sliding the PCB in), (b) invert the PCB so the saddles contact the removable belly plate, or (c) choose a two-piece enclosure with a bolt-down top heatsink lid (e.g., Modushop Galaxy / Fischer AKG). Replace THT `C101–C304` with low-profile SMD `220–470 nF` C0G or SMD PPS film caps so the saddle zone stays flat and single-sided SMT.

### RC-3. `PLIMIT` Can Clip Below 20 W at Min `GVDD` & `F2` (`100 mA` PTC) Resistance Droop on `PANEL_3V3`

- **Evidence:** [`power-stage-1.kicad_sch`](../hardware/rev-c/power-stage-1.kicad_sch), [`processor-and-controls.kicad_sch`](../hardware/rev-c/processor-and-controls.kicad_sch), [`Engineering BOM.csv`](<../hardware/rev-c/Engineering BOM.csv>) (lines 13, 66).
- **Findings:**
  1. **`PLIMIT` (`49.9 kΩ` / `100 kΩ`) tolerance stackup:** `TPA3116D2` `GVDD` spans **`6.5 V` min to `7.3 V` max** (`6.9 V` typ). At `GVDD = 6.5 V`, `V_PLIMIT = 6.5 × 49.9 / 149.9 = 2.16 V`, which limits output around **`~8.65 Vrms` = `18.7 W` into 4 Ω**—clipping *before* reaching the `20 W` (`8.94 Vrms` at ≤1% THD+N) bench acceptance target! (At `6.9 V` typ, `V_PLIMIT = 2.30 V` → ~`9.2 Vrms` = `21.1 W`, leaving almost no margin for `PLIMIT` internal threshold spread.)
  2. **`F2` (`1206L010/60WR`, 100 mA PTC) has `1.5 Ω`–`10.0 Ω` series resistance on `PANEL_3V3`:** An SSD1306 128×32 OLED with charge pump active draws `20–40 mA` average with higher switching spikes; across a `100 mA` PTC (especially post-trip as resistance approaches $R_{1max} = 10\ \Omega$), `PANEL_3V3` can droop by `0.3–0.5 V` (`2.8 V` at `J8.5`) with **no local decoupling capacitor on `PANEL_3V3`**. Because `Wire1` pull-ups (`R516/R517`) tie to `PANEL_3V3`, this droop also reduces `Wire1` logic-high margin at Teensy `D16/D17`.
  3. **Ultra-dim Fault LEDs (`D100/D200/D300`):** `R115/R215/R315 = 4.7 kΩ` from `3.3 V` to a `~1.9 V` red LED (`LTST-C170KRKT`) passes only **`~0.25–0.30 mA`** when `FAULTZ` asserts low—barely visible in room light.
- **Fix:**
  - Change `R112/R212/R312` from `49.9 kΩ` to **`56 kΩ`** (`V_PLIMIT = 2.33 V` at 6.5 V min → `~9.3 Vrms` / `21.6 W`, `2.48 V` typ → `~24.5 W`): guarantees clean `20 W` across IC spread while still capping well below the 144 W adapter.
  - Replace `F2` with a **`200–250 mA` PTC** (e.g., `1206L020` / `1206L025`, $R \approx 0.4\text{–}1.5\ \Omega$) or a `200 mA` current-limited load switch, and add a local `10 µF` + `100 nF` bypass cap on `PANEL_3V3` near `J8`.
  - Reduce `R115/R215/R315` from `4.7 kΩ` to **`1.0–1.5 kΩ`** (~`1 mA` fault indication).

---

## 2. Firmware & Bench Verification Findings ([`firmware/bench/`](../firmware/bench/))

The new bench diagnostic is well-structured (smart 24-bit left-aligned packing across PJRC's paired 16-bit TDM lanes, clean 4-block `10.7 ms` look-ahead mute buffer catching IEC 61937 `Pa/Pb` bursts before they reach the DAC, clean host-verified LR4 biquad math, and `PCM3168A` register readback verification). Four specific code/bring-up items need attention:

1. **Display hot-reconnect will stay blank ([`main.cpp`](../firmware/bench/src/main.cpp) lines 205–210, 239–249):** `display.begin(...)` only runs once in `setup()`. If the SSD1306 is unplugged and reconnected during test #3 (`REVIEW-STATUS.md` C5: *"display activity and reconnects"*), the SSD1306 powers up in sleep/blank state; `loop()` sees an I2C ACK at `0x3C` and sends pixel buffers without re-initializing the controller, leaving the screen dark. Track `displayConnected` and re-call `display.begin(...)` on a `false → true` transition.
2. **Unsafe `__enable_irq()` inside `AudioStream::update()` ISR ([`OpticalInput.cpp`](../firmware/bench/src/OpticalInput.cpp) lines 293–297 & [`main.cpp`](../firmware/bench/src/main.cpp) line 70):** `BenchAudio::update()` (running in PendSV audio-ISR context) calls `linearPcm()` → `optical.getInputFrequency()`, which executes raw `__disable_irq(); ... __enable_irq();` without saving/restoring `PRIMASK` (same pattern in `OpticalInput::resample()` and `monitorResampleBuffer()`). Use `uint32_t primask = __get_PRIMASK(); __disable_irq(); ... if (!(primask & 1)) __enable_irq();` (or read a single aligned `float`) so interrupt state is never inadvertently unmasked.
3. **Verify `SPDIF_SIS_CNEW` cadence & `config_spdif3()` vs `PLL4` on the first scope capture:**
   - `main.cpp` constructs `AudioInputTDM adc` (line 12), then `OpticalInput optical` (line 13, calling `AudioOutputSPDIF3::config_spdif3()`), then `AudioOutputTDM dac` (line 159). On Teensy 4, `set_audioClock` defaults `force=false` so `config_spdif3()` should not overwrite `PLL4`, **but** verify `MCLK = 24.576 MHz`, `BCLK = 12.288 MHz`, `LRCLK = 48.000 kHz` on the scope as step 1 before debugging anything else.
   - `main.cpp` line 82 resets `good = 0` if `blocks - lastStatus > 8` (`21.3 ms`) without a `SPDIF_SIS_CNEW` flag. Confirm on real consumer optical sources (WiiM Mini, TV, USB-TOSLINK) that i.MX RT1062 asserts `CNEW` every 192-frame IEC block (`~4.0–4.35 ms`) continuously even when channel status bits do not change; otherwise optical will mute itself after 21 ms.
4. **Unused `J10` (`UART_TX3`) in bench firmware:** `J10` was added on `D14` (`Serial3` TX) for headless debug logging, which is great hardware foresight; consider mirroring key status lines to `Serial3` as well as USB `Serial` before production firmware.

---

## 3. Medium-Priority DFM, Cost, BOM & Schematic Items

### RC-5. Power-Tree Cost, BOM Low-Stock Parts, Via-in-Pad Cost, and Remaining Schematic Polish

1. **Over-engineered `A5V` power tree (`U11` `TSR 1-2465` + `U12` `LT1963AEQ` D2PAK):** Electrically very clean, but adds a *second* switching DC-DC converter (`TSR 1-2465`) and a huge 1.5 A D2PAK LDO (`LT1963AEQ`) just to feed `PCM3168A`'s `~70–100 mA` analog rail (note `REVIEW-STATUS.md` line 27 cites `210 mA`, which is roughly 2–3× actual `PCM3168A` datasheet analog current!). Because `U8` (`L7812CD2T`, D2PAK) is already producing a quiet linear `12 V` rail, feeding a compact low-noise SOT-223 5 V LDO (e.g., `LT1963A-5` SOT-223 or `TPS7A49` / `ADP7104`) from `V12` dissipates only `~0.5–0.7 W`, saves ~$12–15 and significant board area, and eliminates a second switching regulator next to `PV24`.
2. **Low-stock / mismatched BOM rows ([`Engineering BOM.csv`](<../hardware/rev-c/Engineering BOM.csv>)):**
   - `U4` (`PCM3168APAP` at JLCPCB `C1521535`): **only 4 in stock** — high risk of going out of stock before assembly; secure spares from DigiKey/Mouser early.
   - `C413/C415` (`MKS2B042201F00JSSD`, DigiKey): **26 in stock**; `R618` (`C4352302`): **30**; `R114/214/314` (`C728639`): **30** — swap those 0603 resistors to JLCPCB basic/high-stock 1% parts (>100k stock) to avoid extended-part fees and stockouts.
   - `F1` (`0477008.MXP`, Newark, **33 in stock**): this is a **500 V** high-breaking-capacity ceramic fuse; a standard 250 V 5×20 mm time-lag fuse (`0218008.MXP` / `5TT 8-R`) is far cheaper and universally stocked.
   - `C105–C108` (`CC0603KRX5R8BB224`, 220 nF 25 V): uses **X5R** dielectric (85 °C max) right next to hot Class-D bridges inside a sealed fanless enclosure; swap to **X7R** (125 °C rated, e.g., 50 V 0603/0805 X7R).
3. **Via-in-pad cost on `U4` (`PCM3168A_PAP64.kicad_mod`):** The updated 3×3 `0.25 mm` via array directly inside pad 65 requires **filled and copper-capped VIPPO**, which incurs a paid process upgrade on 4-layer boards at JLCPCB (whereas it is free on 6-layer JLCPCB boards—sometimes making 6-layer cheaper than 4-layer + VIPPO, OR placing 4–5 tented `0.30 mm` vias strictly in the solder-mask-defined gaps between the 9 paste windows avoids VIPPO altogether!).
4. **High THT part count (~38 THT parts):** Between 12× THT `C101–C304`, 2× THT `C413/415`, `C614`, `U7`, `U11`, `K1`, `F1` clips, `U5`, `A1`, `J1–J10`, `JP1`, and 6× Keystone loops, manual/wave THT labor will dominate assembly cost. Converting `C101–C304` to SMD (see **RC-2**) cuts 12 THT parts immediately.
5. **Schematic readability & ERC ignores:** Grouping passive networks with real wires is a big leap forward from Rev B, though every IC (`U1–U12`, `A1`, `K1`, `Q1–Q2`) still sits detached on the left with label stubs, and the `PGND connections` rails bundle unrelated functions (`D4/D5` LEDs next to `C603`/`C620`). Also note [`Schematic ERC.txt`](<../hardware/rev-c/Schematic ERC.txt>) ignores `"Assigned footprint doesn't match footprint filters"`—re-enable that check before PCB import so no mismatched footprint slips through.

---

## 4. Recommended Next Steps (Exact Sequence)

1. **Run the physical line-level bench test now** (`Teensy 4.0` + `PCM3168A` breakout + Cliff `FCR684205R` + SSD1306 on `Wire1`) using [`firmware/bench/`](../firmware/bench/), fixing the display-reconnect init and `PRIMASK` handling and verifying `24.576 / 12.288 MHz` clocks + `SPDIF_SIS_CNEW` continuity on real 44.1/48 kHz + Dolby/DTS sources.
2. **Apply the 5 schematic/BOM revisions to Rev C before PCB placement:**
   - Raise `U10` `OVP` to ~`26.5–27.0 V`, address `MODE` latch-off / `FLT` visibility, and resolve `Q1` (40 V) vs `SMBJ26CA` (`42.1 V`) / `U10` `BGATE`/`DRV` redundancy.
   - Bump `PLIMIT` (`R112/212/312`) to `56 kΩ`, bump `F2` PTC to `200–250 mA` + add `PANEL_3V3` bypass cap, bump `R115/215/315` to `1.0–1.5 kΩ`, swap `C105–C308` from X5R to X7R, and replace low-stock BOM parts.
   - Replace THT `C101–C304` with SMD C0G/PPS film to clear the heat-spreader saddles; optionally simplify `U11`/`U12` to a SOT-223 5 V LDO fed from `V12`.
3. **Resolve the Hammond `1455T2201` thermal clamping method on physical enclosure + connector samples** (external bolt-through to saddles, inverted belly-plate mount, or a bolt-down top-lid enclosure) *before* placing a single PCB footprint.
4. **Hand-route (never grid-autoroute!) the Rev C PCB** starting with one `TPA3116D2EVM`-matched reference bridge, single-sided SMT, matched differential `DAC`/`AF` pairs over unbroken ground, full top-side silkscreen, and verified 3D/mechanical clearance.
