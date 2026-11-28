"""Rev D fix: widen the 24 V input path copper (VIN24, FUSED24, PROT_IN) on F.Cu.
Run from the repo root:
  flatpak run --command=python3 org.kicad.KiCad hardware/rev-d/layout-update/scripts/widen_dc_entry.py
One-shot step (run once on the delivered board). It widens only the through-path segments listed in
PATH (all currently 1.0 mm on F.Cu) to WIDE mm, or TIGHT mm where a neighbouring net limits it.
No track or footprint moves; no other net is touched; zones are refilled."""
import pcbnew as p
WIDE, TIGHT = 2.4, 2.0
VIN, FUS, PRO = 'VIN24', '/DC entry and rails/FUSED24', 'PROT_IN'
# (net, x1, y1, x2, y2, width): segment endpoints exactly as in the board
PATH = [
 (VIN, 115.5, 14.5, 115.5, 14.6, WIDE), (VIN, 118.0, 14.5, 115.5, 14.5, WIDE), (VIN, 118.5, 15.0, 118.0, 14.5, WIDE),
 (VIN, 118.5, 29.0, 118.5, 15.0, TIGHT),   # 0.2 mm from the PGND via at (120, 24)
 (VIN, 118.0, 29.5, 118.5, 29.0, WIDE), (VIN, 116.5, 29.5, 118.0, 29.5, WIDE), (VIN, 116.5, 36.5, 116.5, 36.26, WIDE),
 (VIN, 116.5, 29.5, 116.5, 36.5, WIDE),
 (FUS, 116.5, 46.0, 116.5, 45.85, WIDE), (FUS, 116.5, 52.5, 116.5, 46.0, WIDE), (FUS, 116.5, 50.5, 116.5, 52.5, WIDE),
 (FUS, 116.5, 52.61, 116.5, 52.5, WIDE), (FUS, 116.5, 52.5, 116.5, 52.61, WIDE), (FUS, 117.0, 50.0, 116.5, 50.5, WIDE),
 (FUS, 127.0, 50.0, 117.0, 50.0, WIDE), (FUS, 127.0, 50.15, 127.0, 50.0, WIDE), (FUS, 127.0, 50.0, 127.0, 57.5, WIDE),
 (FUS, 127.0, 57.5, 127.5, 58.0, WIDE), (FUS, 127.5, 58.0, 129.0, 58.0, WIDE), (FUS, 129.0, 58.0, 129.0, 58.24, WIDE),
 (PRO, 131.28, 64.54, 131.5, 64.5, TIGHT), (PRO, 131.5, 67.5, 131.5, 64.5, TIGHT), (PRO, 131.0, 68.0, 131.5, 67.5, TIGHT),
 (PRO, 123.5, 68.0, 131.0, 68.0, TIGHT), (PRO, 123.0, 68.0, 123.5, 68.0, TIGHT), (PRO, 123.0, 73.0, 123.0, 68.0, TIGHT),
]
b = p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
def pt(x, y): return p.VECTOR2I(p.FromMM(x), p.FromMM(y))
want = {}
for net, x1, y1, x2, y2, w in PATH:
    want.setdefault(net, []).append(({(round(x1, 3), round(y1, 3)), (round(x2, 3), round(y2, 3))}, w))
n = 0
for t in b.GetTracks():
    if t.GetClass() != 'PCB_TRACK' or t.GetLayer() != p.F_Cu or t.GetNetname() not in want: continue
    ends = {(round(p.ToMM(t.GetStart().x), 3), round(p.ToMM(t.GetStart().y), 3)), (round(p.ToMM(t.GetEnd().x), 3), round(p.ToMM(t.GetEnd().y), 3))}
    for e, w in want[t.GetNetname()]:
        if e == ends and abs(p.ToMM(t.GetWidth()) - 1.0) < 1e-6:
            t.SetWidth(p.FromMM(w)); n += 1; break
print('widened', n, 'segments')
p.ZONE_FILLER(b).Fill(b.Zones())
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb', b)
