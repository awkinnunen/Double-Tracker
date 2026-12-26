"""Generate self-contained Finnish and English players from the MOD panel."""
from pathlib import Path
import base64, json, sys, wave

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
with wave.open(str(web/'tight-pick.wav'),'rb') as guitar:
    assert guitar.getparams()[:4]==(1,3,48000,384000)
    worker=worker.replace('__GUITAR__',encoded(guitar.readframes(guitar.getnframes())))
worker=worker.replace('__DRY__',encoded(bytes(preview.source)))
worker=worker.replace('__CONTROL_KEYS__',json.dumps([p[0] for p in controls]))
worker=worker.replace('__METER_COUNT__',str(len(meters)))
html=preview.page('__RENDERER__',approved['browser_overrides']).decode()
assert 'fetch(' not in html and '127.0.0.1' not in html
out=web/'dist'
out.mkdir(exist_ok=True)
(out/'double-tracker-fi.html').write_text(html.replace('__RENDERER__',worker),encoding='utf-8')
for old,new in [
    ('lang="fi"','lang="en"'),('Kuuntelu','Listening test'),
    ('Testiraita','Test recording'),('Terävä komppi','Tight Pick'),('Basso','Bass'),
    ('Uusi otto','New take'),('Edellinen otto','Previous take'),('Otto ','Take '),
    ('Vaihda tuplauksen siementä','Change the double’s seed'),
    ('Alkuperäinen','Original'),('Tuplaus','Doubled'),
    ('▶ Soita','▶ Play'),('Ⅱ Tauko','Ⅱ Pause'),('Soittokohta','Playback position'),
    ('Valmistellaan…','Loading…'),('Oletukset','Reset'),
    ('Esikuuntelun yhteys katkesi','Audio unavailable. Reload to try again.'),
    ("t.toFixed(2).replace('.',',')","t.toFixed(2)"),
    ('Aloita pienellä äänenvoimakkuudella.','Start with the volume low.'),
    ('Soittimen oletukset ovat 280 Hz ja 8 kHz / 100 %. Plugarissa ne ovat 200 Hz ja 5,5 kHz / 75 %.','The demo starts at 280 Hz and 8 kHz / 100%. The plug-in starts at 200 Hz and 5.5 kHz / 75%.'),
    ('Uusi kitaraotto on luotu OpenAI Soundilla.','The guitar sample was created with OpenAI Sound.'),
    ('Sama raita ja siemen säilyvät säätöjä vaihtaessa.','Changing a control keeps the same track and seed.'),
    ('Pidä Mono Check pohjassa kuunnellaksesi monona.','Hold Mono Check to listen in mono.'),
    ('Ohita yläkaistan häivytys','Bypass the high-frequency fade'),
    ('Tuplauksen osuus pienenee vain yläkaistalla.','Only the high-frequency double fades toward the original.'),
]:
    assert old in html,old
    html=html.replace(old,new)
(out/'double-tracker.html').write_text(html.replace('__RENDERER__',worker),encoding='utf-8')
print(out, (out/'double-tracker.html').stat().st_size, 'bytes (English)')
