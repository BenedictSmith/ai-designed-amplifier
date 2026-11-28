"""Rev D fix: C603 value label 22u 10V -> 22u 25V on the board (matches the schematic and BOM; part is 25 V rated).
Run from the repo root: flatpak run --command=python3 org.kicad.KiCad hardware/rev-d/layout-update/scripts/relabel_c603.py"""
import pcbnew as p
b = p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
f = b.FindFootprintByReference('C603')
assert f.GetValue() == '22u 10V', f.GetValue()
f.SetValue('22u 25V')
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb', b)
