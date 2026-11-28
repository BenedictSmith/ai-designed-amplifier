import pcbnew as p
old=p.LoadBoard('work/before-board.kicad_pcb');new=p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
def position(i):
 v=i.GetPosition() if hasattr(i,'GetPosition') else i
 return (round(p.ToMM(v.x),3),round(p.ToMM(v.y),3))
a={f.GetReference():f for f in old.GetFootprints()};z={f.GetReference():f for f in new.GetFootprints()}
print('footprints added',[(r,position(z[r]),z[r].GetOrientationDegrees()) for r in sorted(z.keys()-a.keys())])
print('existing moved',[(r,position(a[r]),position(z[r])) for r in a.keys()&z.keys() if position(a[r])!=position(z[r]) or a[r].GetOrientationDegrees()!=z[r].GetOrientationDegrees()])
def tid(t):return t.m_Uuid.AsString()
x={tid(t):t for t in old.GetTracks()};y={tid(t):t for t in new.GetTracks()}
print('tracks/vias old,new,added,removed',len(x),len(y),len(y.keys()-x.keys()),len(x.keys()-y.keys()))
for t in (y[k] for k in y.keys()-x.keys()):
 print('ADD',t.GetClass(),t.GetNetname(),t.GetLayerName(),position(t.GetStart()),position(t.GetEnd()),round(p.ToMM(t.GetWidth(p.F_Cu) if t.GetClass()=='PCB_VIA' else t.GetWidth()),3))
for t in (x[k] for k in x.keys()-y.keys()):print('REMOVE',t.GetClass(),t.GetNetname(),t.GetLayerName(),position(t.GetStart()),position(t.GetEnd()))
import math
layers=('In1.Cu','In2.Cu','B.Cu')
def length(t):
 if t.GetClass()!='PCB_TRACK':return 0.0
 a=t.GetStart();z=t.GetEnd()
 return math.hypot(p.ToMM(z.x-a.x),p.ToMM(z.y-a.y))
for layer in layers:
 old_total=sum(length(t) for t in x.values() if t.GetLayerName()==layer)
 new_total=sum(length(t) for t in y.values() if t.GetLayerName()==layer)
 added=sum(length(y[k]) for k in y.keys()-x.keys() if y[k].GetLayerName()==layer)
 removed=sum(length(x[k]) for k in x.keys()-y.keys() if x[k].GetLayerName()==layer)
 print('LENGTH',layer,'before',round(old_total,3),'after',round(new_total,3),'added',round(added,3),'removed',round(removed,3))
