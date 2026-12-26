"""Assemble the browser panel with the public demo renderer."""
from pathlib import Path
import json, os
from ports import controls, meters
from panel import assets
os.chdir(Path(__file__).resolve().parent)
source = Path('build/pick-48000.f32').read_bytes()
defaults={p[0]:p[3] for p in controls}
def page(renderer,overrides=None):
    files=assets(overrides)
    settings={**defaults,**(overrides or {})}
    html=Path('modgui/preview.html').read_text()
    icon=files['icon.html'].split('<div class="mod-pedal-input">')[0]+'</div>'
    return (html.replace('__ICON__',icon).replace('__CSS__',files['style.css'])
            .replace('{{{cns}}}','_preview').replace('__JS__',files['panel.js'])
            .replace('__RENDERER__',renderer)
            .replace('__DEFAULTS__',json.dumps(settings)).replace('__METERS__',json.dumps([p[0] for p in meters]))).encode()
