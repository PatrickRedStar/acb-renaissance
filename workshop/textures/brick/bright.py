"""bright.py: fan.py build for c9af77f2, then brighter: the bricks (alpha>=96) must stay as bright as in the game, or ledges stand out less."""
import sys;sys.path[:0]=['..']
from core import *
enc=R.encode;k='c9af77f2'
def up(tool,path,mode,levels):
    if path.stem==k:levels=[np.concatenate([l[...,:3]*1.037,l[...,3:]],2) for l in levels]
    enc(tool,path,mode,levels)
R.encode=up;build(k)
for p in (G,D/'maps'):
    a,_=R.read(p/(k+'.tex'));print('%.1f'%(a[...,:3]@np.array([.299,.587,.114]))[a[...,3]>=96].mean())
