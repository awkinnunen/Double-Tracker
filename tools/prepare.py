"""Generate matching control data for the effect, native editors and MOD."""
from pathlib import Path
import os, shutil, sys, json
root = Path(__file__).resolve().parents[1]
os.chdir(root/'dwarf')
sys.path.insert(0,str(Path.cwd()))
import ports, panel
Path('results').mkdir(exist_ok=True)
Path('build').mkdir(exist_ok=True)
ports.generate()
panel.generate()
stage=Path('build/stage')/ports.BUNDLE
for i in Path('images').glob('*.png'):
    shutil.copy(i,stage/'modgui')
shutil.copy('include/LV2-header-notice.txt',stage)
for name in ('DISCLAIMER.txt','NOTICES.md','COPYING'):
    shutil.copy(root/name,stage)
assert {c[0]:c[3] for c in ports.controls}==json.loads(Path('tests/approved.json').read_text())['controls']
with Path('build/controls.hpp').open('w') as f:
    print('struct Control { const char *id, *name, *unit; float step; };',file=f)
    print('constexpr Control keys[] = {',file=f)
    for symbol,name,lo,value,hi,unit,step in ports.controls:
        print('    {"%s", "%s", "%s", %sf},'%(symbol,name,unit,float(step)),file=f)
    print('};',file=f)
