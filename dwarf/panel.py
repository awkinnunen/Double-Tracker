from pathlib import Path
from ports import SLOTS, knobs, controls, BUNDLE
import json

src=Path('modgui')
dest=Path('build/stage')/BUNDLE/'modgui'

def knob(p):
    key,label,lo,value,hi,unit,step=p
    display=f"{100-value}:{value}" if key=="mix" else value
    ticks=''.join(f'<path d="M55 0V{6 if i%3==0 else 4}" transform="rotate({-126+i*18} 55 55)"/>' for i in range(15))
    return f"""
      <div class="dt-knob" role="slider" aria-orientation="vertical" aria-label="{label}"
           data-knob="{key}" mod-port-symbol="{key}" tabindex="0" aria-valuemin="{lo}" aria-valuemax="{hi}" aria-valuenow="{value}"
           title="Drag up or down. Shift for fine adjustment. Double-click to reset.">
        <span>{label}</span>
        <div class="dt-rotary">
          <svg viewBox="0 0 110 96" aria-hidden="true">
            <g stroke="currentColor" stroke-width="1.25">{ticks}</g>
            <path d="M19.403 80.862 A44 44 0 1 1 90.597 80.862" pathLength="100" class="dt-sweep" stroke-width="4" fill="none" stroke-dasharray="0 100"/>
          </svg>
          <div class="dt-wheel"><i></i></div>
        </div>
        <output>{display}</output>
      </div>"""

def assets(overrides=None):
    stereo={p[0]:p[3] for p in [*controls[8:11],knobs[6]]}
    if overrides:
        assert overrides.keys() <= {'bass_hz','hf_hz','hf_fix'}
        stereo.update(overrides)
    hf_mix=int(stereo['mix']*(1-stereo['hf_fix']/12)+.5)
    lower=(src/'stereo.html').read_text()
    for name,value in dict(BASS_HZ=stereo['bass_hz'],HF_HZ=stereo['hf_hz'],
                           HF_KHZ=f"{stereo['hf_hz']/1000:g}",HF_FIX=stereo['hf_fix'],
                           HF_MIX=f"{100-hf_mix}:{hf_mix}",
                           HF_PERCENT=round(100*stereo['hf_fix']/12)).items():
        lower=lower.replace('__'+name+'__',str(value))
    icon=(src/'icon.html').read_text().replace('__LOWER__',lower)
    icon=icon.replace('__GRID__',''.join(f'M{480*i/SLOTS:g} 0v96' for i in range(SLOTS)))
    icon=icon.replace('__COLUMNS__','<path/>'*SLOTS)
    for tag,group in [('VOICE',knobs[:4]),('FIELD',knobs[4:])]:
        icon=icon.replace('__'+tag+'__',''.join(map(knob,group)))
    css=(src/'style.css').read_text()+(src/'stereo.css').read_text()
    js=(src/'panel.js').read_text().replace('__STEREO_JS__',(src/'stereo.js').read_text().strip())
    js=js.replace('__STEREO_DEFAULTS__',json.dumps(stereo))
    js=js.replace('__SLOTS__',str(SLOTS)).replace('__KNOBS__',json.dumps(knobs))
    return {'icon.html':icon,'style.css':css,'panel.js':js}

def generate():
    dest.mkdir(exist_ok=True,parents=True)
    for filename,s in assets().items():
        (dest/filename).write_text(s)
if __name__=='__main__':
    generate()
