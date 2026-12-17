# Parallel-ceramic audit, Rev D

[`tools/cap_audit.py`](tools/cap_audit.py) reads the Rev D XML netlist and PCB placement CSV (exported from the KiCad project; not included here). It enumerates every net with two or more **different-value** ceramics to ground, grouping PV24 by amplifier rather than treating the entire power plane as one lumped node. It computes the complex parallel admittance of each series-ESR/ESL capacitor from 10 kHz to 100 MHz (12,000 logarithmic points). The connection from each footprint to the load adds an assumed 0.35 nH/mm loop inductance. No extracted plane inductance, capacitor frequency curves, regulator output impedance or voltage-dependent capacitance curves were available; the result is a screening model. 

## Part data and assumptions

- Fenghua `0805X106M250NT` 10 µF 25 V X5R is used on codec references and rails ([maker listing](https://www.fhcomp.com/en/product_page/?code=010121&page=7)). No maker DC-bias curve is published there. Model **5 µF** at 3.3–5 V, **12 mΩ ESR**, **0.9 nH ESL**; sweep effective 3–10 µF at bench. C601 `CL31A106KBHNNNE` 10 µF/50 V 1206 is modeled 3 µF at 24 V, 12 mΩ, 1.2 nH. `C603`/other 22 µF X5R are modeled 12 µF at bias. These are assumptions, not guaranteed maker limits.
- 100 nF X7R is modeled 95 nF on low-voltage rails and 60 nF on 24 V PV24; ESR 30 mΩ, ESL 0.55 nH. 1 nF C0G is modeled nominal, 40 mΩ, 0.5 nH. 680 nF/100 V X7R output parts are modeled 450 nF, 25 mΩ, 1.2 nH. No MPN-specific impedance plots are available, so the model sensitivity is material above 1 MHz.
- `EEE-FK1H221P` 220 µF/50 V aluminium electrolytic has [Panasonic FK series data](https://datasheet.octopart.com/EEE-FK1H221P-Panasonic-datasheet-8188412.pdf) for a 100 kHz impedance ceiling; **0.18 Ω** is used as a conservative ESR proxy, with assumed 8 nH ESL. Real ESR varies with frequency and temperature. The existing six bulk parts are close to U1–U3 in three local pairs.
- A nominal **4 Ω speaker** shunts each filter port; its actual complex impedance must be measured. A5V and V3V3 have regulator source impedance which this passive model omits. The PCM3168A sees audio to 20 kHz and TDM clocks in the MHz range; the class-D PV24 carrier is about 400 kHz with harmonics.

## Results and decisions

| Net (local load) | Caps | Damping | Worst modeled peak | Decision |
|---|---|---|---|---|
| REFHI, REFLO, VCOMAD, VCOMDA (U4) | each 10 µF + 100 nF (`C407/450`, `C408/451`, `C409/452`, `C410/453`) | none explicit | 4.17–4.67 MHz, 0.83–0.92 Ω | **DNP C450–C453**; retain pads for measurements. Peak is near codec clocks, and 100 nF has no TI requirement on these reference nodes. Verify effective 10 µF and ADC/DAC noise on first board. |
| SPK1P/N, SPK2P/N, SPK3P/N, SPK4P/N, SPK5P/N | each 680 nF X7R + 1 nF C0G (`C1–C10` plus `C22–C31`) | 4 Ω nominal speaker | no local maximum in 10 kHz–100 MHz with load; 0.85 Ω at 400 kHz | **Keep.** These parts sit at the LC-filter speaker terminals and have distinct output-filter/EMC jobs, with the speaker load damping them. Confirm with real complex load and EMC test. |
| A5V (U4) | C401, C403, C404, C406, C411, C603: 1/10/22 µF | regulator output/source and distributed load; none in screening model | 1.21 MHz, 0.062 Ω | **Keep**, distributed across pins/rail; scope regulator stability and 1–10 MHz ripple. |
| PV24/U1, U2, U3 | each 2×220 µF electrolytic + 2×100 nF + 2×1 nF (`C117–122`, `C217–222`, `C317–322`) | local electrolytic ESR; plane and bridge load | 48.0 MHz, 12.85 Ω in the highly uncertain screening model; **0.093 Ω at 400 kHz** | **Keep.** TI TPA3116D2 §10.1 calls for ≥100 µF bulk near PVCC plus 220 pF–1 nF and 100 nF–1 µF at each end. Ringing/EMC capture at bridge pins is mandatory; 48 MHz result is sensitive to unextracted geometry and load. |
| V3V3 (U4) | C402, C405, C412, C501: 1/10/100 nF | regulator output/source and distributed load; none in screening model | 4.69 MHz, 0.081 Ω | **Keep**, distributed at loads; scope LDO stability and clock-band ripple. |

### PV24 plane and damping sensitivity

The saved board defines a **1.6 mm total thickness** but no dielectric stack-up. Its In2.Cu PV24 zone polygon is **147 × 45 = 6615 mm²** (x 6–153, y 59–104 mm) and lies under the larger In1.Cu PGND plane. Parallel-plate capacitance is `ε₀ εr A/d`. No capacitor or input admittance at the TPA3116D2 PVCC pins is specified in its datasheet, so none was invented. `tools/pv24_sensitivity.py` adds the plane as a series-RLC shunt to the same local cap network, with **30 mΩ assumed plane loss**; the distance to the bridge is represented by 0.5–2 nH spread ESL. The entire plane is an optimistic high-frequency participation limit; one third represents a local stage region. Values are estimates pending a stack-up and impedance measurement.

| Case | Overlap, εr, In1–In2 gap | Plane C / ESL | Worst local peak, 10 kHz–100 MHz | Z at 400 kHz |
|---|---|---|---|---|
| Cap only | none | 0 | 48.0 MHz / 12.85 Ω | 0.093 Ω |
| Low participation | ⅓ area, 3.5, 1.2 mm | 0.057 nF / 2 nH | 47.9 MHz / 12.96 Ω | 0.093 Ω |
| Mid, full overlap | full area, 4.0, 0.8 mm | 0.293 nF / 1 nH | 47.4 MHz / 13.38 Ω | 0.093 Ω |
| High, thin core bound | full area, 4.2, 0.1 mm | 2.46 nF / 0.5 nH | 42.4 MHz / 12.96 Ω | 0.093 Ω |

The plane capacitance **does not damp** the tens-of-MHz peak in this model; this strengthens KSTR's concern. A value-only change from 1 nF to 470 pF or 220 pF moves the worst mid-case peak to **68.0 MHz / 30.0 Ω** or **95.4 MHz / 66.0 Ω**. The DNP 10 nF + 1 Ω series RC sites retain TI's low-ESR bypasses. The placement is identical at U1–U3: C124/R116, C224/R216, C324/R316 each have 3.1 mm centre spacing and PV24/PGND via centres 7.0 mm apart. Their three top traces total 3.9 mm at 0.24 mm width. U1 PVCC pad 18 (28.73,87.29) to C124 PV24 pad (40.50,86.28) is 11.8 mm; the other two stages translate by 35 mm. The existing bypass routes and the inner planes were not changed. Stage crops are `img/stage{1,2,3}-damper-pcb.png`; schematic crops are the matching `-sch.png` files.

| Assumed full damper loop L | Mid-case worst peak | Relation to 2 Ω screen |
|---:|---:|---|
| 1 nH (old ideal) | 46.8 MHz / 0.93 Ω | Earlier optimistic estimate |
| 3 nH | 50.1 MHz / 1.23 Ω | Below screen in screening model |
| 4 nH | 50.3 MHz / 1.60 Ω | Below screen in screening model |
| 5 nH | 50.2 MHz / 2.07 Ω | At/above screen |
| 6 nH | 50.0 MHz / 2.60 Ω | Above screen |

Using the audit's 0.35 nH/mm trace proxy gives 1.37 nH in the top traces alone. Add an assumed 0.6–1.0 nH for both 0603 packages, 0.6–1.2 nH for the two 0.30 mm drill vias and 0.5–2 nH for spreading in the unextracted PV24/PGND planes: **3.1–5.6 nH**, the same for all three sites. The ≤1 nH assumption is **not met**. The model omits bridge loading, frequency-dependent loss and actual stackup spacing, so the pads are an experiment, not evidence that a fitted branch will pass. Leave them DNP initially. A repeatable **>2 Ω narrow peak at operating bias or >1 Vpp 10–100 MHz PVCC ringing** triggers fitting both parts at the affected stage, then rechecking impedance, ringing, EMC and resistor temperature. If fitting does not clear the issue, revise the layout. These are engineering screens, not TI limits.

The PCM3168A [§12.1.4–5](https://www.ti.com/lit/ds/symlink/pcm3168a.pdf#page=55) recommends **10 µF electrolytic** at VCOM and VREF. The existing 10 µF X5R is lower ESR and may fall below 10 µF under DC bias. Removing its parallel 100 nF addresses the modeled peak, but does **not** prove equivalent codec performance. First-board LCR measurement at the actual bias and ADC/DAC dynamic/noise tests decide whether to fit a 10 µF electrolytic or a larger ceramic with known effective C; no reference node is signed off on model results alone. TI TPA3116D2 [§10.1](https://www.ti.com/lit/ds/symlink/tpa3116d2.pdf#page=28) justifies the intentionally mixed PV24 bypass values.

The schematic/BOM mark C450–C453 and all three RC pairs DNP. The two PV24 220 µF parts per stage, not just a generic plane capacitor, are included in each local calculation. `V5` has two 10 µF ceramics of the same nominal value (different voltage markings), so it is outside the different-value audit.
