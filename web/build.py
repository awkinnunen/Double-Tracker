"""Generate one self-contained, embeddable preview. Writes only under double-tracker/web."""
from pathlib import Path
import base64, json, sys

web=Path(__file__).resolve().parent
sys.path.insert(0,str(web.parent/'dwarf'))
import preview
from ports import controls,meters
dwarf=web.parent/'dwarf'
approved=json.loads((dwarf/'tests/approved.json').read_text())
assert preview.defaults==approved['controls']

worker=(web/'worker.js').read_text()
def encoded(data):
    return base64.b64encode(data).decode('ascii')
worker=worker.replace('__WASM__',encoded((dwarf/'build/web/tracker.wasm').read_bytes()))
worker=worker.replace('__DRY__',encoded(bytes(preview.source)))
worker=worker.replace('__CONTROL_KEYS__',json.dumps([p[0] for p in controls]))
worker=worker.replace('__METER_COUNT__',str(len(meters)))
html=preview.page(worker).decode()
# The shared catalog is in English. Only the player shell changes.
def replace(old,new):
    global html
    assert old in html,old
    html=html.replace(old,new)

replace('lang="fi"','lang="en"')
replace('Kirkas plektra','Bright pick')
replace('Paikallinen LV2','Interactive demo')
replace('▶ Soita','▶ Play')
replace('Ⅱ Tauko','Ⅱ Pause')
replace('Soittokohta','Playback position')
replace('Valmistellaan…','Loading…')
replace('Oletukset','Reset')
replace('Esikuuntelun yhteys katkesi','Audio unavailable. Reload to try again.')
replace("t.toFixed(2).replace('.',',')","t.toFixed(2)")
replace(html[html.index('<footer>'):html.index('</footer>')],'''<footer>Drag a knob up or down. Double-click to reset it. Mix shows original : double. Hold Mono Check to listen in mono. Use the power switch to compare with the dry pick.''')
replace('<div class="transport">','<p id="hearing">Protect your hearing. Turn the volume down before pressing Play.</p><div class="transport">')
replace('id="play"', 'id="play" aria-describedby="hearing"')
replace('</style>','''
body{background:#0b0d11;color:#f2f4f8}
main{margin:12px auto}
#space{overflow:hidden;border-radius:12px}
header span,footer{color:#aab1bf}
.transport{background:#13161c;color:#f2f4f8;border:1px solid #292d35}
.transport button{border-color:#475062}
#play{background:#78f3ca;color:#0b2520;border:0}
#pos{accent-color:#78f3ca}
.transport button:hover{border-color:#78f3ca}
</style>''')
assert "fetch(" not in html and "127.0.0.1" not in html
out=web/'dist'/'double-tracker.html'
out.parent.mkdir(exist_ok=True)
out.write_text(html)
print(out, out.stat().st_size, "bytes")
