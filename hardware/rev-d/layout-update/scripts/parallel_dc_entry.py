"""Rev D fix, step 3 (review 1): parallel same-net copper where the F.Cu track cannot be wider. Run after widen_dc_entry_2.py:
  flatpak run --command=python3 org.kicad.KiCad hardware/rev-d/layout-update/scripts/parallel_dc_entry.py
 - VIN24 x=118.5 mm run (y 15..29): PGND via at (120,24) and the J6.2 pad box it in at 2.0 mm, so a 2.2 mm B.Cu track of VIN24
   runs beside it from the J6.1 through-pad to the F1.1 through-pad (through-hole pads join the layers).
 - PROT_IN x=131.5 mm run (y 64.5..67.5): PGND via at (133,66.675) boxes it in at 2.0 mm, so a second F.Cu track of PROT_IN, 2.6 mm,
   leaves the Q1.3 pad slightly to the left and rejoins at (131,68).
Nothing else is touched; zones are refilled (the B.Cu PGND pour reshapes around the new B.Cu track)."""
import pcbnew as p
b = p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
def xy(x, y): return p.VECTOR2I(p.FromMM(x), p.FromMM(y))
def track(net, layer, pts, width):
    for a, z in zip(pts, pts[1:]):
        t = p.PCB_TRACK(b); t.SetStart(xy(*a)); t.SetEnd(xy(*z)); t.SetWidth(p.FromMM(width)); t.SetLayer(layer); t.SetNet(b.FindNet(net)); b.Add(t)
track('VIN24', p.B_Cu, [(115.5, 14.6), (118.3, 14.6), (118.3, 29.5), (116.5, 29.5)], 2.2)
track('PROT_IN', p.F_Cu, [(130.6, 64.54), (130.6, 67.4), (131.0, 68.0)], 2.6)
p.ZONE_FILLER(b).Fill(b.Zones())
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb', b)
