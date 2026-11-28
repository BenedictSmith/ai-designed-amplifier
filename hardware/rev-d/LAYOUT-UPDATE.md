# Rev C layout update — U10 power-good circuitry

## Result and checks

The updated board matches the fixed schematic. KiCad 10.0.8 `pcb drc --severity-all --schematic-parity --refill-zones` reports **0 violations, 0 unconnected items, 0 schematic parity issues**. The baseline `review-input/drc-parity-before.json` had 0 violations, 0 unconnected items and 417 parity issues. The final human-readable report is `PCB DRC.txt`. Schematic ERC is **0 errors, 5 warnings** (the five pre-existing `Device:LED` library-copy warnings); `Schematic ERC.txt` and `Rev C schematic.pdf` were regenerated.

## Schematic and BOM

TP107 on `PGTH_SENSE` and TP108 on `PGOOD_NET` are `Connector:TestPoint` symbols on `measurement-points.kicad_sch`, matching the existing 1.5 mm test-pad style. Their two net labels on `dc-entry-and-rails.kicad_sch` were made global so the points genuinely connect across sheets. `Engineering BOM.csv` test-pad count increased from 34 to 36. No other schematic connectivity or values were changed in this pass.

## Board edits

| Ref | Value / footprint | Center (mm) | Rotation | Pad connections |
|---|---|---:|---:|---|
| R628 | 110 kΩ 0.1%, `Resistor_SMD:R_0603_1608Metric` | (134, 70.5) | 90° | 1 PV24, 2 PGTH_SENSE |
| R629 | 10 kΩ 0.1%, same footprint | (134, 67.5) | 90° | 1 PGTH_SENSE, 2 PGND |
| R630 | 100 kΩ, same footprint | (142, 84.5) | 0° | 1 V3V3, 2 PGOOD_NET |
| TP107 | 1.5 mm SMD test pad | (134.5, 64) | 0° | 1 PGTH_SENSE |
| TP108 | 1.5 mm SMD test pad | (145.5, 84.5) | 0° | 1 PGOOD_NET |

All five are on F.Cu. One existing F.Cu PGND spoke from U10.16 at (131.8625, 75.175) to the U10 exposed pad at (129, 75.175) was removed. U10.16 now goes to R628.2/R629.1/TP107; U10.17 goes to R630.2/TP108. No other original track or via was removed or moved; all original footprint positions and rotations are unchanged. Existing values, footprint library IDs, MPN/Supplier fields, DNP/BOM attributes and pad net names were synchronized from the schematic netlist, including the 18 value differences and named unconnected pins. The five new reference labels are hidden on F.Silkscreen to avoid overlaps in this dense area; they remain identifiable by the schematic/board data and Fab layer.

There are 29 new 0.24 mm tracks and 6 new through vias (35 new copper items total). PGTH crosses the existing fanout on **B.Cu only**: a 0.6/0.3 mm via at (133.5, 75.175), a 5.465 mm B.Cu route to a 0.6/0.3 mm via at (132.8, 70), then a short F.Cu link to R628.2/R629.1. The two PGTH resistor pads are only 1.35 mm apart and connected directly on F.Cu. R628.1 picks PV24 up on F.Cu from the existing output via at (134.5, 73). R629.2 returns through a local 0.6/0.3 mm PGND via at (133, 66.675).

PGOOD takes a 12.622 mm B.Cu detour from a 0.55/0.3 mm via at (132.65, 74.525) around the existing B.Cu EFUSE_FLT and V3V3 traces to a 0.6/0.3 mm via at (138, 69), then runs on F.Cu to R630.2/TP108. This is a slow logic net. R630.1 connects to the existing V3V3 branch on B.Cu with a 0.6/0.3 mm via at (140, 84.5); the added B.Cu V3V3 length is 3.621 mm. All six vias are through-hole, F.Cu–B.Cu. No trace was added to either inner layer. The B.Cu PGND pour has a 5.465 mm slot along PGTH and a 12.622 mm slot along PGOOD; the latter bends around the existing B.Cu EFUSE_FLT and V3V3 traces because a direct crossing would short them. Existing high-current PV24 F.Cu paths are untouched. Zone definitions were not edited; all zones were refilled and saved. The exact segments are in `work/route_u10.py`.

| Added track length | Before (mm) | After (mm) | Added (mm) |
|---|---:|---:|---:|
| In1.Cu | 0 | 0 | 0 |
| In2.Cu | 0 | 0 | 0 |
| B.Cu | 2412.886 | 2434.595 | 21.709 |

The length totals count track segments, exclude vias and were measured from the original and final boards with `hardware/rev-d/layout-update/scripts/audit_delta.py`. To reproduce the audit, first run `git show d08ca38:hardware/rev-d/amplifier.kicad_pcb > work/before-board.kicad_pcb`, then run the audit script with KiCad Flatpak Python. The 21.709 mm B.Cu addition is PGTH 5.465 mm, PGOOD 12.622 mm and V3V3 3.621 mm (rounded). The In2.Cu PV24 plane remains continuous around U10, as the before/after In2.Cu plots show; the earlier inner-layer routing was removed before this revision. The reviewer’s independent `design checkplane` checker was run against `hardware/rev-d` and reported **0 unexplained findings, 0 errors, 0 open items**. Its coverage explicitly says **checked (2)**: In2.Cu has 0 foreign track segments in 1 PV24 zone and In1.Cu has 0 foreign track segments in 1 PGND zone; **not checked (0)** (`work/plane/design check-report.md`).

TI's **TPS2663 datasheet §9.6.1, Layout Guidelines** asks for PGTH support resistors close to their pin, a short ground return, short current-carrying paths, and sensitive traces kept clear of switching signals. The divider is about 5 mm from the U10 center and occupies the open area north-east of the IC, clear of Q1 PROT_IN copper. Its 1.35 mm PGTH connection between the resistors is on F.Cu. The brief B.Cu hop from pin 16 avoids the existing PV24 copper, EFUSE_FLT routing, SPDIF trace and switching sections without cutting the PV24 inner plane. R629 has a local PGND via; the original high-current eFuse output paths are untouched. TP107 and TP108 expose the two new signals for startup and fall-threshold checks. This is a routed and DRC-checked layout, not physical electrical, EMC or thermal validation.

## Review files and reproduction

`layout-update/before/` and `layout-update/after/` contain focused U10 SVG plots for F.Cu, In1.Cu, In2.Cu, B.Cu and F.Silkscreen. The crop window is board coordinates x=106–160 mm, y=56–94 mm. `hardware/rev-d/layout-update/scripts/add_testpoints.py`, `hardware/rev-d/layout-update/scripts/sync_board.py`, `work/route_u10.py` and `work/crop_u10.py` hold the edit steps. `sync_board.py` exports a fresh KiCad XML netlist into ignored `work/schematic.xml` before synchronization. The edit scripts are one-shot steps; run `sync_board.py` on the original board, then `route_u10.py` on that synchronized board, rather than applying routing twice to the delivered board.

Remaining open work is assembly and bench validation already recorded in `REV-C-FIX-PASS.md`: verify the Teensy VUSB–VIN cut, PGTH/PGOOD rise and fall, eFuse limit and adapter behavior, output power and thermal/EMC performance. There are **no open KiCad DRC, unconnected or parity items**.

## 24 V input copper and C603 label (Rev D fix)

A worst-case design check reported the full-power input path J6 → VIN24 → F1 → FUSED24 → Q1 → PROT_IN → U10 (5.24 A) on 1.0 mm F.Cu tracks, good for 3.24 A at a 20 °C rise by the IPC-2221B rule (about 1.94 mm needed). The supervisor asked for at least 1.25 × margin (6.5 A) because the board sits in a closed case. Three one-shot steps in `layout-update/scripts/` (run in order on the delivered board): `widen_dc_entry.py` (27 segments to 2.4 / 2.0 mm), `widen_dc_entry_2.py` (to 3.0 mm), `parallel_dc_entry.py` (two parallel tracks), plus `relabel_c603.py`.

- **Widened, not re-routed.** The 27 existing F.Cu segments of the three nets on the through-path are now **3.0 mm** wide (IPC-2221B rule ceiling 7.20 A each), except four short segments boxed in by a neighbour (below). No footprint, via, other-net track or zone definition moved; nothing on In1.Cu/In2.Cu.
- **VIN24 x = 118.5 mm run (y 15 → 29), kept at 2.0 mm (5.36 A alone):** a PGND via at (120, 24) and the J6.2 pad limit it. Added a **2.2 mm B.Cu VIN24 track** from the J6.1 through-pad (115.5, 14.6) via (118.3, 14.6) and (118.3, 29.5) to the F1.1 through-pad; the through-hole pads join the two layers, so no extra vias. Together the pair is 11.1 A by the design checkrule.
- **PROT_IN near Q1.3 ((131.5, 64.5 → 67.5), the 0.7 mm diagonal and the 0.2 mm pad stub), kept at 2.0 mm:** a PGND via at (133, 66.675) limits it. Added a **2.6 mm F.Cu PROT_IN track** (130.6, 64.54) → (130.6, 67.4) → (131, 68), starting on the Q1.3 pad and rejoining at (131, 68). It overlaps the old track on the left; the combined copper is the parallel path. The final 0.5 mm / 0.3 mm stubs into U10 pins 1–3 are unchanged (short, waived by design check's ≤ 3 mm neck rule).
- **Other copper changed:** only the **B.Cu PGND pour** reshapes around the new VIN24 B.Cu track (a strip about 15 mm long at x ≈ 117–119.5 mm; the pour stays one piece, no PGND connection is cut, DRC and the plane-integrity check unchanged). No other net's copper changed.
- **Current by the IPC-2221B rule (5.236 A required, +20 °C):** before 3.24 A on each net. After: VIN24 **11.11 A**, FUSED24 **7.20 A**, PROT_IN **7.20 A**, i.e. 1.37 × or better on every net (target was 1.25 × = 6.5 A).
- **C603:** value `22u 10V` → `22u 25V` in the schematic, board footprint field and BOM (part CL31A226KAHNNNE is 25 V).

| Check | Before | After |
|---|---|---|
| KiCad DRC (`--severity-all --schematic-parity --refill-zones`) | 0 violations, 0 unconnected, 0 parity | 0 violations, 0 unconnected, 0 parity |
| Worst-case design checks | 4 unexplained (3 copper errors, 1 C603 warning), 13 open items | 0 unexplained, 13 open items (same), no new findings |
| Plane integrity | clean | clean (0 findings) |
| Schematic ERC | 5 (legacy `lib_symbol_mismatch` LED warnings) | same 5 |

Plots of F.Cu and B.Cu (before/after, window x 105–145 mm, y 10–80 mm) are in `layout-update/dc-entry/`. `PCB DRC.txt`, `Schematic ERC.txt` and `Rev D schematic.pdf` were regenerated. Not measured: actual temperature rise; this is a rule check, not a thermal test.

## B.Cu PGND island stitch (Rev D fix)

The saved B.Cu PGND fill around U4 had a 127.7 mm² area at x ≈ 52–75 mm, y ≈ 149–157 mm with no same-net via or plated pad inside it. One 0.6 mm diameter, 0.3 mm drill through via at (58.7, 155.3) mm now joins this copper to the In1.Cu PGND plane. The via is outside U4's exposed pad and all its paste windows; even its copper edge at x = 59.0 mm is outside U4's F.CrtYd left edge at x = 59.305 mm. It is in no component pad or paste window. The nearby 98.3 mm² B.Cu area at x ≈ 61–81 mm, y ≈ 96–113 mm already contains a PGND via at (64.5, 103) mm, so it needs no edit. `layout-update/scripts/stitch_codec_ground_island.py` reproduces the one-shot change and refill.

The board diff adds only that via; all footprints, tracks and zone definitions stay in place. KiCad 10.0.8 DRC with `--severity-all --schematic-parity --refill-zones` reports **0 violations, 0 unconnected items and 0 parity issues** (`PCB DRC.txt`). The worst-case design checks report **0 unexplained findings**: the sole removed finding is `pours.island`, with no new finding keys; its 13 documented open items remain. The saved zone fill geometry did not need to change at this position.
