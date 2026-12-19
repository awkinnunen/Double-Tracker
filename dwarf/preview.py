"""Assemble the browser panel with the public demo renderer."""
from pathlib import Path
import json, os
from ports import controls, meters, BUNDLE
os.chdir(Path(__file__).resolve().parent)
bundle = Path('build/stage')/BUNDLE
source = Path('build/pick-48000.f32').read_bytes()
defaults={p[0]:p[3] for p in controls}
def page(renderer):
    root=bundle/'modgui'
    html=Path('modgui/preview.html').read_text()
    icon=(root/'icon.html').read_text().split('<div class="mod-pedal-input">')[0]+'</div>'
    return (html.replace('__ICON__',icon).replace('__CSS__',(root/'style.css').read_text())
            .replace('{{{cns}}}','_preview').replace('__JS__',(root/'panel.js').read_text())
            .replace('__RENDERER__',renderer)
            .replace('__DEFAULTS__',json.dumps(defaults)).replace('__METERS__',json.dumps([p[0] for p in meters]))).encode()
