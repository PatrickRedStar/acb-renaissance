"""The shipped bounce light on exact depth: a lit cloth high over the ground must not colour the ground round it, a lit wall must still colour the floor at its foot and the floor the wall."""
from pathlib import Path
import importlib.util, sys, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path.insert(0,str(HERE.parent/'grade'))
from ps3 import count, run
spec=importlib.util.spec_from_file_location('spill_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)
PAIR=ap.programs(ROOT/'upstream/y8/ao' if (ROOT/'upstream/y8/ao/gi.hlsl').exists() else ROOT/'upstream/gfx/ao')
W,H=160,120; TY=.45; TX=TY*W/H; F=(1.0001,-.1)
X,Y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*TX,(1-(np.arange(H)+.5)/H*2)*TY)


def bounce(code,z,lit,frames=6):      # z: metres along the axis of the eye, lit: linear colour
    uv=np.stack([*np.meshgrid((np.arange(W)+.5)/W,(np.arange(H)+.5)/H),0*z,0*z+1],-1).astype('f4'); vp=np.stack([*np.meshgrid(np.arange(W),np.arange(H)),0*z,0*z+1],-1).astype('f4')
    def tex(img):
        def f(q): return img[np.clip(np.floor(q[...,1]*H),0,H-1).astype(int),np.clip(np.floor(q[...,0]*W),0,W-1).astype(int)].astype('f4')
        return f
    d=tex(np.repeat((F[0]+F[1]/z)[...,None],4,-1)); q=tex(np.concatenate([lit,z[...,None]],-1)); none=lambda q:np.concatenate([np.ones(q.shape[:-1]+(3,),'f4'),np.zeros(q.shape[:-1]+(1,),'f4')],-1)
    out=0
    for k in range(frames):
        c={0:(*F,0,0),1:(TX,TY,1/W,1/H),2:(0,)*4,3:(0,)*4,4:(4,.5*H/TY/H,.4,k*.618%1),5:(1,0,0,0),6:(0,1,0,0),7:(0,0,1,0),8:(0,)*4,9:(1,0,0,0),10:(0,1,0,0),11:(0,0,1,0)}
        out=out+np.nan_to_num(run(code,uv,c,{0:d,1:q,2:none,3:none},vp)[...,:3])
    return out/frames


class Spill(unittest.TestCase):
    def test_cloth_over_the_ground(self):      # looking straight down from 4 m, a cloth 1.5 m over the ground
        z=np.full((H,W),4.); disc=np.hypot(X,Y)*2.5<.25; z[disc]=2.5; lit=np.zeros((H,W,3)); lit[disc]=(1,.5,.1); ring=~disc&(np.hypot(X,Y)*2.5<.36)
        a,b=(bounce(p,z,lit)[ring][:,0].mean() for p in PAIR); print('ground round the cloth %.4f>%.4f'%(a,b)); self.assertGreater(a,.02); self.assertLess(b,.2*a)
    def test_wall_and_floor(self):      # a wall 5 m ahead, the floor 1.7 m below the eye; first the wall is lit, then the floor
        with np.errstate(all='ignore'): floor=np.where(Y<0,1.7/-Y,1e9)
        z=np.minimum(floor,5.); low=floor<5
        for name,src in (('wall lights floor',~low),('floor lights wall',low)):
            lit=np.where(src[...,None],(1.,.5,.1),0.); at=~src&(np.abs(np.where(low,z-5,Y*5+1.7))<.6); a,b=(bounce(p,z,lit)[at][:,0].mean() for p in PAIR); print('%s %.4f>%.4f'%(name,a,b)); self.assertGreater(a,.02); self.assertGreater(b,.85*a); self.assertLess(b,1.02*a)
    def test_cost(self): (n,k),(m,l)=map(count,PAIR); print('bounce light %d>%d instructions, %d reads'%(n,m,l)); self.assertEqual(k,l); self.assertLess(m,1.7*n)


if __name__=='__main__': unittest.main()
