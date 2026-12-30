"""measure.py: fine contrast of the grille and repeat numbers of the roof, game map against new map."""
import sys;sys.path[:0]=['..','../../textures-first/wave3'];sys.dont_write_bytecode=True
from core import *
from repeat import stat
def fine(p):
    a=R.read(p)[0].astype(float);v=(a[...,3]>=96)*1.;l=a[...,:3].mean(2);n=np.maximum(R.blur(v,6),.05);d=(l-R.blur(l*v,6)/n)[v>0]
    top=(v>0)&(np.roll(v,3,0)==0);low=(v>0)&(np.roll(v,-3,0)==0);return d.std().round(1),'top edge %.0f, bottom edge %.0f'%(l[top].mean(),l[low].mean())
for d in (G,D/'maps'):print('efe8183c',fine(d/'efe8183c.tex'),'d2cd55d6',stat(R.read(d/'d2cd55d6.tex')[0][...,:3]).round(1))
