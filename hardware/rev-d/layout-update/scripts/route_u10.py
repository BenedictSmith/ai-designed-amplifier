"""Route Rev C PGTH and PGOOD on outer layers after sync_board.py.
Run with flatpak run --command=python3 org.kicad.KiCad work/route_u10.py.
"""
import pcbnew as p
b=p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
def xy(x,y):return p.VECTOR2I(p.FromMM(x),p.FromMM(y))
def track(net,layer,pts,width=.24):
 for a,z in zip(pts,pts[1:]):
  t=p.PCB_TRACK(b);t.SetStart(xy(*a));t.SetEnd(xy(*z));t.SetWidth(p.FromMM(width));t.SetLayer(layer);t.SetNet(b.FindNet(net));b.Add(t)
def via(net,x,y,size=.6,drill=.3):
 v=p.PCB_VIA(b);v.SetPosition(xy(x,y));v.SetWidth(p.FromMM(size));v.SetDrill(p.FromMM(drill));v.SetViaType(p.VIATYPE_THROUGH);v.SetLayerPair(p.F_Cu,p.B_Cu);v.SetNet(b.FindNet(net));b.Add(v)
removed=[]
for t in list(b.GetTracks()):
 if t.GetClass()=='PCB_TRACK' and t.GetNetname()=='PGND' and t.GetStart()==xy(131.8625,75.175) and t.GetEnd()==xy(129,75.175):
  removed.append(t);b.Remove(t)
assert len(removed)==1,len(removed)
for ref in ('R628','R629','R630','TP107','TP108'):
 b.FindFootprintByReference(ref).Reference().SetVisible(False)
# PGTH: short F.Cu connection between close divider resistors; a brief B.Cu
# crossing reaches pin 16 without slotting the inner PV24 or PGND planes.
track('PGTH_SENSE',p.F_Cu,[(131.8625,75.175),(132.75,75.175),(133.5,75.175)])
via('PGTH_SENSE',133.5,75.175)
track('PGTH_SENSE',p.B_Cu,[(133.5,75.175),(133.5,70.7),(132.8,70)])
via('PGTH_SENSE',132.8,70)
track('PGTH_SENSE',p.F_Cu,[(132.8,70),(133.675,70),(134,69.675),(134,68.325),(135,68.325),(135,64),(134.5,64)])
# R628 picks PV24 up from the original output via on F.Cu.
track('PV24',p.F_Cu,[(134,71.325),(134,72.5),(134.5,73)])
# R629 has a local return into the PGND pours.
track('PGND',p.F_Cu,[(134,66.675),(133,66.675)])
via('PGND',133,66.675)
# PGOOD crosses existing U10 signal fanout on B.Cu below the V3V3 and
# EFUSE_FLT traces, then follows F.Cu to R630 and TP108.
track('PGOOD_NET',p.F_Cu,[(131.8625,74.525),(132.65,74.525)])
via('PGOOD_NET',132.65,74.525,.55,.3)
track('PGOOD_NET',p.B_Cu,[(132.65,74.525),(132,73.875),(132,69),(133,68),(137,68),(138,69)])
via('PGOOD_NET',138,69)
track('PGOOD_NET',p.F_Cu,[(138,69),(140,71),(140,82),(142.5,82),(144,83.5),(144,84.5),(142.825,84.5)])
track('PGOOD_NET',p.F_Cu,[(144,84.5),(145.5,84.5)])
track('V3V3',p.F_Cu,[(141.175,84.5),(140,84.5)])
via('V3V3',140,84.5)
track('V3V3',p.B_Cu,[(137,83),(138.5,83),(140,84.5)])
b.BuildConnectivity();p.ZONE_FILLER(b).Fill(b.Zones())
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb',b)
print('routed PGTH/PGOOD on outer layers; no In1/In2 tracks added')
