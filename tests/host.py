# SPDX-License-Identifier: GPL-3.0-only
"""Load an extracted desktop build on the target operating system."""
from pathlib import Path
import os, threading, sys
import numpy as np
from pedalboard import load_plugin
path=str(Path(sys.argv[1]).resolve())
p=load_plugin(path)
assert 'Double Tracker' in p.name
def render(x,sr,block):
    y=p.process(x,sr,buffer_size=block)
    assert y.shape==x.shape and np.isfinite(y).all() and np.max(np.abs(y))<1
    return y
for sr in (44100,48000,88200,96000,192000):
    t=np.arange(sr)/sr
    x=.23*np.sin(2*np.pi*(45*t+50*t*t))*np.exp(-3*(t%.15))
    x=np.stack((x,x)).astype('f')
    y=render(x,sr,137)
    assert np.std(y[0]-y[1])>.001 and np.std(y)>.005
    np.testing.assert_allclose(render(x,sr,512),y,atol=3e-6,rtol=0)
    assert np.max(np.abs(render(x*0,sr,256)))<1e-6
    print('PASS',sr,'Hz, peak',np.max(abs(y)),flush=True)
if not path.endswith('.component'):
    assert abs(float(p.timing)-15)<.01 and abs(float(p.width)-55)<.01
    assert abs(p.parameters['bass_mono'].raw_value-.5)<1e-5
    mix=next(param for param in p._parameters if param.name=='Mix')
    for n in range(101):
        text=mix.get_text_for_raw_value(n/100)
        assert text==f'{100-n}:{n}',text
        for entered in (text,f'{n} %'):
            assert abs(mix.get_raw_value_for_text(entered)-n/100)<1e-5,entered
    print('PASS 101 Mix positions, ratios and legacy percentages')
    p.mono_check=True
    z=render(x,sr,128)
    np.testing.assert_allclose(z[0,-10000:],z[1,-10000:],atol=2e-6)
    p.mono_check=False
    p.width=27
    state=p.raw_state
    p.width=105
    p.raw_state=state
    assert abs(float(p.width)-27)<.01
    print('PASS mono check and state recall')
    q=load_plugin(path)
    q.width=27
    ref=render(x,sr,128)
    assert np.max(np.abs(q.process(x,sr,buffer_size=137)-ref))>.001
    q.raw_state=state
    np.testing.assert_allclose(q.process(x,sr,buffer_size=137),ref,atol=3e-6,rtol=0)
    print('PASS independent takes and recall in a second instance')
if os.getenv('TEST_EDITOR'):
    close=threading.Event()
    timer=threading.Timer(2.,close.set)
    timer.start()
    p.show_editor(close)
    timer.join()
    print('PASS editor')
