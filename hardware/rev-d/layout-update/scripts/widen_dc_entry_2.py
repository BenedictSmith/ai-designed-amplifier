"""Rev D fix, step 2 (review 1): more margin on the 24 V input path. Run after widen_dc_entry.py:
  flatpak run --command=python3 org.kicad.KiCad hardware/rev-d/layout-update/scripts/widen_dc_entry_2.py [WIDE [TIGHT]]
Sets every F.Cu segment of VIN24/FUSED24/PROT_IN that step 1 widened to WIDE mm, except the segments in KEEP, which stay TIGHT mm
(boxed in by a neighbouring net's via; step 3 adds parallel copper there)."""
import sys, pcbnew as p
WIDE = float(sys.argv[1]) if len(sys.argv) > 1 else 3.0
TIGHT = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0
KEEP = {('VIN24', 118.5, 29.0, 118.5, 15.0),
        ('PROT_IN', 131.28, 64.54, 131.5, 64.5), ('PROT_IN', 131.5, 67.5, 131.5, 64.5), ('PROT_IN', 131.0, 68.0, 131.5, 67.5)}
def key(t):
    r = lambda v: round(p.ToMM(v), 3)
    return (t.GetNetname(), r(t.GetStart().x), r(t.GetStart().y), r(t.GetEnd().x), r(t.GetEnd().y))
b = p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
n = 0
for t in b.GetTracks():
    if t.GetClass() == 'PCB_TRACK' and t.GetLayer() == p.F_Cu and t.GetNetname() in ('VIN24', '/DC entry and rails/FUSED24', 'PROT_IN'):
        w = round(p.ToMM(t.GetWidth()), 3)
        if w == 2.4: t.SetWidth(p.FromMM(WIDE)); n += 1
        elif w == 2.0:
            t.SetWidth(p.FromMM(TIGHT if key(t) in KEEP else WIDE)); n += 1
print('set', n, 'segments')
p.ZONE_FILLER(b).Fill(b.Zones())
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb', b)
