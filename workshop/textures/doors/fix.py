"""fix.py KEY...: like fan.py build, but the black painted shadow of d37c995b stays (visible texels that are black in the game map),
and the lit blocks of 708e32ef keep the game colours from level 3 down (its stored far levels glow brighter than an average)."""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import core,fan,numpy as np
plain=core.bleed
def bleed(c,src):   # called by build() only for the map with holes: d37c995b
    a,_=core.R.read(core.G/'d37c995b.tex');k=(a[...,3]>=96)&(a[...,:3].max(2)<14)
    r=plain(c,src);assert r.shape[:2]==k.shape;r[k]=a[k][:,:3];return r
core.bleed=bleed
def glow(k='708e32ef'):
    o=(core.G/(k+'.tex')).read_bytes();f=core.D/'maps'/(k+'.tex');b=bytearray(f.read_bytes());w,h,_,n=core.head(f);p=20
    for i,l in enumerate(fan.levels(core.G/(k+'.tex'))):
        W=(l.shape[1]+3)//4;H=(l.shape[0]+3)//4
        if i>2:
            for q in range(W*H):
                y,x=q//W*4,q%W*4
                if (l[y:y+4,x:x+4,3]>=96).any():b[p+q*16+8:p+q*16+16]=o[p+q*16+8:p+q*16+16]
        p+=W*H*16
    assert len(b)==len(o)==p;f.write_bytes(b);fan.check(k)
bad=fan.make(sys.argv[1:])
if '708e32ef' in sys.argv[1:] and not bad:glow()
sys.exit(bad)
