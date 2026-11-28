from pathlib import Path
import re, uuid
p=Path('hardware/rev-d/measurement-points.kicad_sch')
s=p.read_text()
assert '"TP107"' not in s and '"TP108"' not in s
for ref, value, net, x in [('TP107','TP PGTH_SENSE','PGTH_SENSE',50.8),('TP108','TP PGOOD_NET','PGOOD_NET',128.27)]:
    y=285.75
    block=f'''(symbol (lib_id "Connector:TestPoint") (at {x:.4f} {y:.4f} 0) (unit 1) (in_bom yes) (on_board yes) (uuid {uuid.uuid4()}) (property "Reference" "{ref}" (at {x+10.16:.4f} {y-6.35:.4f} 0) (effects (font (size 1.27 1.27)))) (property "Value" "{value}" (at {x+12.70:.4f} {y-2.54:.4f} 0) (effects (font (size 1.27 1.27)) hide)) (property "Footprint" "TestPoint:TestPoint_Pad_D1.5mm" (at {x:.4f} {y:.4f} 0) (effects (font (size 1.27 1.27)) hide)) (instances (project "amplifier" (path "/9ec40cbd-57c8-5682-9ea6-d447b5399b04/ed3b8d78-ea77-5733-9179-0d57da2f8f58" (reference "{ref}") (unit 1)))))
(wire (pts (xy {x:.4f} {y:.4f}) (xy {x:.4f} {y+5.08:.4f})) (stroke (width 0) (type default)) (uuid {uuid.uuid4()}))
(global_label "{net}" (shape passive) (at {x:.4f} {y+5.08:.4f} 0) (effects (font (size 1 1)) (justify left)))
'''
    s=s.rstrip()[:-1]+block+'\n)\n'
p.write_text(s)
p=Path('hardware/rev-d/Engineering BOM.csv')
s=p.read_text().replace('TP600,34,Test pad','TP600 TP107 TP108,36,Test pad')
p.write_text(s)
