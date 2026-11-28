from pathlib import Path
import re
root=Path('hardware/rev-d/layout-update')
for name in ('before','after'):
 d=root/name
 if not d.exists():continue
 for p in d.glob('amplifier-*.svg'):
  if '-U10' in p.stem: continue
  s=p.read_text()
  s=re.sub(r'width="[\d.]+mm" height="[\d.]+mm" viewBox="[\d. ]+"','width="54mm" height="38mm" viewBox="106 56 54 38"',s,count=1)
  out=d/(p.stem+'-U10.svg');out.write_text(s);p.unlink()
