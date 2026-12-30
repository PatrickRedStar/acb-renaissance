"""hold.py: are the grips on my maps as readable as in the game map? Brightness of parts and edge contrast, old/new."""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from core import *
# part: key, left, top, right, bottom in per cent
P={'door 1 cornice':('f1349b86',0,69.5,100,77.4),'door 1 frame':('f1349b86',21.5,0,31,40),'door 1 frame bottom':('f1349b86',2,41,24,49),'door 2 frame':('f1349b86',31.5,5,41,38),'door 2 sill':('f1349b86',36,36,56,43),
'pedestal ledge':('f1349b86',36,61,55,69),'doors2 carved cornice':('0567e7f1',0,82.8,100,90.2),'doors2 wood cornice':('0567e7f1',0,90.2,100,100),'doors2 pilaster':('0567e7f1',22,0,33,33),'doors2 sill':('0567e7f1',35,46,60,54.5),
'palace beam':('de47247b',0,0,100,9),'window trim ledge':('cd779085',0,34,100,40),'window trim moulding':('cd779085',0,84,100,95),'attic top beam':('d37c995b',8,0,92,20),'attic side post':('d37c995b',0,10,8,75),'attic sill':('d37c995b',8,72,92,100),
'attic slats':('d37c995b',9,28,91,70),'sewer rope':('04909f29',0,77,16,84),'vault top strip':('2b8a3789',0,0,100,8),'gate metal':('708e32ef',0,0,96,100),'metal door frame':('9ca7ec4b',0,90,100,100)}
for n,(k,*b) in P.items():
    r=[]
    for p in (G,D/'maps'):
        a=R.read(p/(k+'.tex'))[0].astype(float);h,w=a.shape[:2];z=a[int(b[1]*h/100):int(b[3]*h/100),int(b[0]*w/100):int(b[2]*w/100)]
        l=z[...,:3]@[.3,.59,.11];v=z[...,3]>=96 if k=='d37c995b' else np.ones(l.shape,bool)
        g=np.where(v,l,l[v].mean());prof=g.mean(1) if (b[2]-b[0])*w>(b[3]-b[1])*h or b[2]-b[0]>18 else g.mean(0)
        r+=[l[v].mean(),prof.max()-prof.min()]
    print(f'{n:24}{k} brightness {r[0]:4.0f}/{r[2]:4.0f}  light edge minus shadow {r[1]:4.0f}/{r[3]:4.0f}')
