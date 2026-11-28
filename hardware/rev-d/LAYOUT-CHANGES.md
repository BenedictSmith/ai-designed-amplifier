# Rev C layout handoff after schematic fix pass

The PCB and DRC report were not edited. The following edits must be carried into a later layout revision before fabrication.

## Footprints

- Add three `Resistor_SMD:R_0603_1608Metric` footprints: R628 (110 kΩ, 0.1%), R629 (10 kΩ, 0.1%), R630 (100 kΩ). Place R628/R629 near U10 PGTH; keep the PGTH trace short and away from switching nodes. Place R630 near U10 PGOOD and the V3V3 rail.
- Add accessible test pads on PGTH_SENSE and PGOOD_NET during the PCB pass; use unused TP references, and list their pins/nets in the new layout netlist.
- No footprint removed. Value replacements on R112/R212/R312 (now 200 kΩ), R620, R402/R404, R425/R428/R431/R434/R437, R613/R615 and C401–C406 retain their footprints. Check that the 1 µF ceramic effective capacitance under DC bias remains useful in 0603 and that the chosen 110 kΩ and 220 kΩ resistors fit the existing land patterns.
- A1 Teensy module requires a **pre-assembly modification**, cutting its underside VUSB–VIN link. No carrier footprint change; inspect and continuity-test each modified module before soldering.

## Net and pin changes

| Ref.pin | Old net | New net | Layout action |
|---|---|---|---|
| U10.16 PGTH | PGND | PGTH_SENSE | Remove ground trace and connect R628.2/R629.1. |
| U10.17 PGOOD | no connection | PGOOD_NET | Connect to R630.2. |
| R628.1 / .2 | new | PV24 / PGTH_SENSE | Add output-voltage sense path. |
| R629.1 / .2 | new | PGTH_SENSE / PGND | Add sense return to local PGND. |
| R630.1 / .2 | new | V3V3 / PGOOD_NET | Add 3.3 V pull-up. |
| A1 internal VUSB–VIN link | factory short | cut/open | Verify host VBUS cannot be driven from carrier V5. |

R402/R404 change to 12.4 kΩ; R425/R428/R431/R434/R437 change to 9.1 kΩ; R620 changes to 220 kΩ; R628 changes to 110 kΩ; R613/R615 change to 14.3 kΩ; C401–C406 are labelled 1 µF/25 V. These are value-only and retain their nets and footprints. All other edited schematic parts are value-only; no carrier nets or pins change. The firmware now reads the already-routed FAULT1/2/3 nets on Teensy D2/D3/D4; no new traces are needed.

## Layout and bench checks

- Re-run DRC and inspect R628/R629 sense trace and local ground return after placement. The old PCB still has U10.16 grounded and no R628–R630, so it is not buildable from the new BOM.
- Measure PV24 and PGTH at startup, eFuse PGOOD rise and fall, output voltage at all five loads, and the actual minimum current limit. Re-run thermal and EMC pre-scan with the changed rail bypass and OVP.
