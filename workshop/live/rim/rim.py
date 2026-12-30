"""rim.py REPO PACK IN.tex OUT.tex : take the white cord off the waterline of the puddle map f0b2b110.
Gravel from just above and water from just below meet softly where the cord was. Prints how bright the line is before and after."""
import sys; from pathlib import Path; import numpy as np; from PIL import Image
sys.path.insert(0,sys.argv[1]+'/tools/redraw'); import redraw as R
tool,src,out=map(Path,sys.argv[2:5]); a,kind=R.read(src); assert kind=='DXT1' and a.shape[:2]==(1024,1024); c=a[...,:3].astype(np.float32)
lum=lambda v:v@np.float32([.3,.59,.11]); L=lum(c); band=slice(560,680); up=L-R.blur(L,9); y=560+up[band].argmax(0)
for _ in range(3): y=np.median([np.roll(y,k) for k in range(-12,13)],0)      # a stray pebble does not move the line
row=np.arange(1024)[:,None]-y[None]; x=np.broadcast_to(np.arange(1024),L.shape); HALF,SHIFT=16,30
take=lambda d:c[np.clip(np.arange(1024)[:,None]+d,0,1023),x]
s=np.clip(row/HALF*.5+.5,0,1); s=(s*s*(3-2*s))[...,None]; mix=take(-SHIFT)*(1-s)+take(SHIFT)*s
w=np.clip((HALF+10-np.abs(row))/10,0,1)[...,None]; new=c*(1-w)+mix*w
def line(v):      # median over the length of the brightest point near the line, against the ground on both sides
    v=lum(v); at=lambda lo,hi:np.stack([v[np.clip((y+k).astype(int),0,1023),np.arange(1024)] for k in range(lo,hi)]); return float(np.median(at(-10,11).max(0)-np.maximum(at(-45,-30).mean(0),at(30,45).mean(0))))
grain=float(np.median(np.abs(lum(c)[480:530].max(0)-lum(c)[480:530].mean(0)))); print('line above the ground, of 255: %.0f -> %.0f, gravel itself %.0f'%(line(c),line(new),grain)); assert line(new)<=grain+3
R.encode(tool,out,'bc1',R.mips(np.dstack([new,np.full(L.shape,255,np.float32)]))); b,_=R.read(out); assert b.shape==a.shape and out.stat().st_size==src.stat().st_size; print('after packing %.0f'%line(b[...,:3].astype(np.float32)))
v=np.concatenate([a[440:760,:,:3],b[440:760,:,:3]]); Image.fromarray(v).resize((1600,1000),1).save(out.with_name('before_after.png'))
