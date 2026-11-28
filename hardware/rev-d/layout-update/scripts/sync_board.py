"""Sync footprint identity, value, properties and pad nets from exported KiCad XML netlist.
Run with flatpak run --command=python3 org.kicad.KiCad work/sync_board.py.
The XML is regenerated with kicad-cli sch export netlist --format kicadxml.
"""
import xml.etree.ElementTree as ET
import subprocess
import pcbnew as p
from pathlib import Path
b=p.LoadBoard('hardware/rev-d/amplifier.kicad_pcb')
subprocess.run(['kicad-cli','sch','export','netlist','--format','kicadxml','-o','work/schematic.xml','hardware/rev-d/amplifier.kicad_sch'],check=True)
root=ET.parse('work/schematic.xml').getroot()
components={c.attrib['ref']:c for c in root.find('components')}
placements={'R628':(134,70.5,90),'R629':(134,67.5,90),'R630':(142,84.5,0),'TP107':(134.5,64,0),'TP108':(145.5,84.5,0)}
libs='/app/extensions/Library/Footprints/footprints'
for ref,c in components.items():
 f=b.FindFootprintByReference(ref)
 fp=c.findtext('footprint')
 if not f:
  assert ref in placements,ref
  lib,name=fp.split(':',1)
  f=p.FootprintLoad(f'{libs}/{lib}.pretty',name)
  assert f,fp
  b.Add(f);f.SetReference(ref)
 if ref in placements:
  x,y,a=placements[ref];f.SetPosition(p.VECTOR2I(p.FromMM(x),p.FromMM(y)));f.SetOrientationDegrees(a)
 f.SetValue(c.findtext('value'))
 f.SetFPIDAsString(fp)
 fields=c.find('fields')
 for field in fields:
  if field.attrib['name'] not in ('Footprint','Datasheet','Description') and field.text:
   f.SetField(field.attrib['name'],field.text)
   f.GetField(field.attrib['name']).SetVisible(False)
 props={x.attrib['name']:x.attrib.get('value','') for x in c.findall('property')}
 attrs=f.GetAttributes() & ~(p.FP_DNP|p.FP_EXCLUDE_FROM_BOM)
 if 'dnp' in props:attrs|=p.FP_DNP
 if props.get('exclude_from_bom')=='1':attrs|=p.FP_EXCLUDE_FROM_BOM
 f.SetAttributes(attrs)
expected={}
for n in root.find('nets'):
 name=n.attrib['name']
 if not b.FindNet(name):b.Add(p.NETINFO_ITEM(b,name))
 for node in n:
  expected[(node.attrib['ref'],node.attrib['pin'])]=name
for f in b.GetFootprints():
 ref=f.GetReference()
 if ref not in components:continue
 for pad in f.Pads():
  number=pad.GetNumber()
  if not number:continue
  name=expected.get((ref,number))
  if name:pad.SetNet(b.FindNet(name))
p.SaveBoard('hardware/rev-d/amplifier.kicad_pcb',b)
print('synced',len(components),'components and',len(expected),'connected pads')
