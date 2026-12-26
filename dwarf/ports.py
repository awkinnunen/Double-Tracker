"""Generate matching DSP, GUI and LV2 port definitions for Double Tracker."""
from pathlib import Path
import json

URI = 'urn:plugarikehitys:double-tracker'
BUNDLE = 'DoubleTracker.lv2'
SLOTS = 20
# Symbol, panel name, min, default, max, LV2 unit and knob increment.
knobs = [
    ('timing',     'Timing',      10, 15,  23, 'ms', .1),
    ('variation',  'Variation',    0,  3,   7, 'ms', .1),
    ('detune',     'Detune',       0,  3,   9, 'cent', .1),
    ('touch',      'Touch',        0, 50, 130, 'pc', 1),
    ('body_width', 'Body Width',   0,200, 300, 'pc', 1),
    ('width',      'Width',        0, 55, 150, 'pc', 1),
    ('mix',        'Mix',          0, 45, 100, 'pc', 1),
    ('output',     'Output',     -12,  0,   6, 'db', .1),
]
controls = knobs + [
    ('bass_hz',    'Bass Mono',    0, 280, 400, 'hz', 1),
    ('hf_hz',      'HF Fix Freq',  2000,5500,20000, 'hz', 1),
    ('hf_fix',     'HF Double Fade', 0, 9, 12, '', .1),
    ('mono_check', 'Mono Check',   0,  0,   1, '', 1),
    ('enabled',    'Active',       0,  1,   1, '', 1),
]
audio = [('in','Input'), ('out_l','Left'), ('out_r','Right')]
meters = [('correlation','Correlation',-1,0,1),('head','Trace cursor',0,0,SLOTS-1)]
meters += [(f'trace_{i}', f'Voice history {i+1}',0,0,16777215) for i in range(SLOTS)]
ports = audio + controls + meters
prefix = """@prefix lv2: <http://lv2plug.in/ns/lv2core#> .
@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .
@prefix doap: <http://usefulinc.com/ns/doap#> .
@prefix mod: <http://moddevices.com/ns/mod#> .
@prefix modgui: <http://moddevices.com/ns/modgui#> .
@prefix units: <http://lv2plug.in/ns/extensions/units#> .
@prefix pprops: <http://lv2plug.in/ns/ext/port-props#> .
"""

def make_port(i, p):
    s, name = p[:2]
    direction = 'Input' if i == 0 or p in controls else 'Output'
    kind = 'Audio' if p in audio else 'Control'
    fields = [f'a lv2:{direction}Port, lv2:{kind}Port',f'lv2:index {i}',f'lv2:symbol "{s}"',f'lv2:name "{name}"']
    if kind == 'Control':
        fields += [f'lv2:minimum {p[2]}',f'lv2:default {p[3]}',f'lv2:maximum {p[4]}']
    props = []
    if p in controls:
        if p[5]:
            fields.append(f'units:unit units:{p[5]}')
        if p[6] == 1:
            props.append('lv2:integer')
        if s in ('enabled','mono_check'):
            props.append('lv2:toggled')
        if s == 'hf_fix':
            fields.append('rdfs:comment "Remove high-frequency double. 0 = unchanged, 9 = 75% fade, 12 = original only."')
            for n in (0,3,6,9,12):
                fields.append(f'lv2:scalePoint [ rdfs:label "{n*100//12}%" ; rdf:value {n} ]')
        if s == 'enabled':
            props += ['lv2:connectionOptional','pprops:notOnGUI']
            fields.append('lv2:designation lv2:enabled')
        if s in ('bass_hz','hf_hz'):
            endpoint = 0 if s == 'bass_hz' else 20000
            fields.append(f'lv2:scalePoint [ rdfs:label "Off" ; rdf:value {endpoint} ]')
    if p in meters:
        props += ['lv2:connectionOptional','pprops:notOnGUI']
        if s != 'correlation':
            props.append('lv2:integer')
    if props:
        fields.append('lv2:portProperty '+', '.join(props))
    return '[ '+' ; '.join(fields)+' ]'

def generate():
    stage = Path('build/stage')/BUNDLE
    stage.mkdir(exist_ok=True,parents=True)
    symbols = ', '.join(p[0] for p in ports)
    with Path('build/ports.hpp').open('w') as f:
        print('#pragma once\nnamespace port {',file=f)
        print(f'constexpr char uri[]="{URI}";',file=f)
        print('enum Index : unsigned { '+symbols+', count };',file=f)
        print(f'constexpr unsigned slots={SLOTS};',file=f)
        for label,j in [('minimum',2),('initial',3),('maximum',4)]:
            values = ','.join(str(p[j]) if p not in audio else '0' for p in ports)
            print('constexpr float '+label+'[]={'+values+'};',file=f)
        print('}',file=f)
    default = ',\n        '.join(
        f'[ lv2:symbol "{p[0]}" ; pset:value {p[3]} ]' for p in controls)
    (stage/'default.ttl').write_text(prefix+f"""
@prefix pset: <http://lv2plug.in/ns/ext/presets#> .
<{URI}#default> a pset:Preset ; lv2:appliesTo <{URI}> ;
    lv2:port {default} .
""")
    (stage/'manifest.ttl').write_text(prefix+f"""
<{URI}> a lv2:Plugin ;
    lv2:binary <double-tracker.so> ;
    rdfs:seeAlso <double-tracker.ttl>, <modgui.ttl> .
@prefix pset: <http://lv2plug.in/ns/ext/presets#> .
<{URI}#default> a pset:Preset ; lv2:appliesTo <{URI}> ;
    rdfs:label "Default" ; rdfs:seeAlso <default.ttl> .
""")
    declaration = ',\n        '.join(make_port(i,p) for i,p in enumerate(ports))
    (stage/'double-tracker.ttl').write_text(prefix+f"""@prefix rdf: <http://www.w3.org/1999/02/22-rdf-syntax-ns#> .
<{URI}> a lv2:Plugin, lv2:SpatialPlugin, doap:Project ;
    doap:homepage <https://awkinnunen.github.io/audio-plugins/#double-tracker> ;
    doap:maintainer [ <http://xmlns.com/foaf/0.1/name> "awkinnunen" ; <http://xmlns.com/foaf/0.1/homepage> <https://awkinnunen.github.io/audio-plugins/#double-tracker> ] ;
    doap:license <https://spdx.org/licenses/GPL-3.0-only.html> ;
    doap:name "Double Tracker" ;
    mod:brand "awkinnunen" ; mod:label "Double Tracker" ;
    rdfs:comment "Double Tracker is a real-time stereo doubler for bass and guitar. It creates a second voice from a mono input, varying the timing and pitch slightly as you play. Bass Mono keeps the lows centred and Body Width controls the stereo spread of the low mids. Mono in, stereo out." ;
    lv2:minorVersion 2 ; lv2:microVersion 6 ;
    lv2:optionalFeature lv2:hardRTCapable ;
    lv2:extensionData <http://lv2plug.in/ns/ext/state#interface> ;
    lv2:port
        {declaration} .
@prefix atom: <http://lv2plug.in/ns/ext/atom#> .
@prefix patch: <http://lv2plug.in/ns/ext/patch#> .
@prefix urid: <http://lv2plug.in/ns/ext/urid#> .
<{URI}#meterFrame> a rdf:Property ;
    rdfs:label "Meter frame" ; rdfs:range atom:Vector .
<{URI}> lv2:optionalFeature urid:map ;
    patch:readable <{URI}#meterFrame> ;
    lv2:port
    [ a lv2:InputPort, atom:AtomPort ;
        lv2:index {len(ports)} ; lv2:symbol "display_request" ;
        lv2:name "Meter display request" ; lv2:designation lv2:control ;
        lv2:portProperty lv2:connectionOptional ; atom:bufferType atom:Sequence ;
        atom:supports patch:Message ],
    [ a lv2:OutputPort, atom:AtomPort ;
        lv2:index {len(ports)+1} ; lv2:symbol "display_notify" ;
        lv2:name "Meter frames" ; lv2:designation lv2:control ;
        lv2:portProperty lv2:connectionOptional ; atom:bufferType atom:Sequence ;
        atom:supports patch:Message ] .
""")
    panel = ',\n            '.join(f'[ lv2:index {i} ; lv2:symbol "{s}" ; lv2:name "{label}" ]'
                                   for i,(s,label,*_) in enumerate(controls[:-1]))
    (stage/'modgui.ttl').write_text(prefix+f"""
<{URI}> modgui:gui [
    modgui:resourcesDirectory <modgui> ;
    modgui:iconTemplate <modgui/icon.html> ;
    modgui:stylesheet <modgui/style.css> ;
    modgui:javascript <modgui/panel.js> ;
    modgui:screenshot <modgui/screenshot.png> ;
    modgui:thumbnail <modgui/thumbnail.png> ;
    modgui:brand "awkinnunen" ; modgui:label "Double Tracker" ;
    modgui:port {panel}
] .
""")
    Path('build/ports.json').write_text(json.dumps(ports))
    Path('results/ports.tsv').write_text('index\tsymbol\tname\tmin\tdefault\tmax\tunit\tstep\n'+
        ''.join(str(i)+'\t'+'\t'.join(map(str,p))+'\n' for i,p in enumerate(ports)))

if __name__ == '__main__':
    generate()
