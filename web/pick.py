"""Synthesize four seconds of bright picked bass for the web demo."""
from array import array
from math import sin,cos,pi,exp
from pathlib import Path
import random
import sys
fs=48000
x=array('f',[0])*(4*fs)
rng=random.Random(3012)
# Damped string with a pick close to the bridge. The short noisy edge lets
# us hear what happens above 7 kHz without boosting the whole demo.
for j,(tick,midi,amp) in enumerate([(0,28,1),(2,40,.7),(3,38,.68),(4,31,.95),(6,33,.93),
                                  (7,45,.65),(8,35,1),(10,33,.85),(11,43,.54),(12,31,.9),
                                  (13,38,.58),(14,28,1)]):
    start=round((.020+tick*.25)*fs)
    length=round((.418 if tick in (0,4,8,14) else .201)*fs)
    f=440*2**((midi-69)/12)
    note=[0.]*length
    for k in range(1, min(150,int(16500/f))+1):
        mag=sin(pi*k*(.093+.008*(j%3)))/(k**1.1)
        w=2*pi*f*k*(1+0.0000007*k*k)/fs
        loss=exp(-(3.8+.28*k+.003*k*k)/fs)
        phi=rng.uniform(-.27,.27)
        for i in range(length):
            note[i]+=mag*sin(w*i+phi)
            mag*=loss
            if abs(mag)<1e-6: break
    previous=0.
    for i,y in enumerate(note):
        noise=rng.uniform(-1,1)
        t=i/fs
        edge=(noise-.72*previous)*(.23*exp(-t/.008)+.031*exp(-t/.034))
        previous=noise
        note[i]=(y+edge)*min(1,i/37,(length-i-1)/770)
    scale=.53*amp/max(map(abs,note))
    for i,y in enumerate(note):
        x[start+i]=scale*y
if sys.byteorder!='little':
    x.byteswap()
Path('build/pick-48000.f32').write_bytes(x.tobytes())
