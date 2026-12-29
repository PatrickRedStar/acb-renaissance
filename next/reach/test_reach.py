"""The shipped river reflection of boards over the water: an arm near the camera must not hang down as a block, a post and a far crown must keep the reflection they had."""
from pathlib import Path
import importlib.util, struct, sys, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path.insert(0,str(HERE.parent/'plaster'))
from ps3 import run
spec=importlib.util.spec_from_file_location('reach_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)
AO=ROOT/'upstream/y8/ao'; PAIR=[struct.pack('<%dI'%len(c),*c) for c in ap.programs(AO if (AO/'wet.hlsl').exists() else ROOT/'upstream/gfx/ao')]
W,H=320,240; TY=.5; TX=TY*W/H; F=(1.0001,-.1)      # x to the right, y ahead, z up, the water at 0
X,Y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*TX,(1-(np.arange(H)+.5)/H*2)*TY)


def look(tilt,height):
    global EYE,RAY,V,RIVER
    EYE=np.array([0,0,height]); fwd=np.array([0,np.cos(tilt),np.sin(tilt)]); up=np.array([0,-np.sin(tilt),np.cos(tilt)]); rt=np.array([1.,0,0]); RAY=fwd+X[...,None]*rt+Y[...,None]*up      # length 1 along the axis
    V=np.array([[*(rt/TX),-rt@EYE/TX],[*(up/TY),-up@EYE/TY],[*fwd,-fwd@EYE]])
    with np.errstate(all='ignore'): RIVER=np.where(RAY[...,2]<0,-height/RAY[...,2],1e4)


def reflected(code,y,half,low,high):      # share of the board's colour in the water, and where a flat mirror would show the board
    w=(y-EYE[1])/RAY[...,1]; p=EYE+RAY*w[...,None]; on=(np.abs(p[...,0])<half)&(p[...,2]<high)&(p[...,2]>low)&(w<RIVER); z=np.where(on,w,RIVER); img=np.where(on[...,None],1.,0.)*np.ones(4)
    uv=np.stack([*np.meshgrid((np.arange(W)+.5)/W,(np.arange(H)+.5)/H),0*X,0*X+1],-1).astype('f4'); vp=np.stack([*np.meshgrid(np.arange(W),np.arange(H)),0*X,0*X+1],-1).astype('f4')
    near=lambda a:lambda q:a[np.clip(np.floor(np.nan_to_num(q[...,1])*H),0,H-1).astype(int),np.clip(np.floor(np.nan_to_num(q[...,0])*W),0,W-1).astype(int)].astype('f4')
    flat=lambda *c:lambda q:np.broadcast_to(np.array(c,'f4'),q.shape[:-1]+(4,))
    pos=np.concatenate([EYE+RAY*np.minimum(RIVER,1e3)[...,None],0*X[...,None]+1],-1).astype('f4')
    c={0:(*F,0,0),1:(TX,TY,1/W,1/H),190:V[0],191:V[1],192:V[2],193:(*EYE,0),194:(*F,0,1),195:(.1,.22,4,1/260),196:(0,0,0,0)}
    r=np.nan_to_num(run(code,(H,W),{0:uv,1:pos,2:np.ones_like(uv),3:np.ones_like(uv),'vPos':vp},c,{0:flat(1,1,1,1),1:near(np.repeat((F[0]+F[1]/z)[...,None],4,-1)),2:near(img),3:flat(.49,.49,1,1),4:flat(1,1,1,1),5:flat(0,0,0,0),6:flat(0,0,0,0)}))
    water=(RIVER<200)&~on; m=EYE+RAY*RIVER[...,None]; k=y/np.maximum(m[...,1],1e-3); a=(EYE[2])*(k-1); true=water&(k>1)&(a>low)&(a<high)&(np.abs(m[...,0]*k)<half)
    return np.where(water,r[...,0]*np.clip(r[...,3],0,1),0),true


class Reach(unittest.TestCase):
    def setUp(self): look(-.25,1.1)
    def test_arm(self):      # 10 cm thick, 40 cm over the water, 3 m ahead
        got=[]
        for code in PAIR: r,true=reflected(code,3.,.35,.4,.5); mid=slice(W//2-8,W//2+8); got.append(((r[:,mid]>.05).sum()/true[:,mid].sum(),(r[true]>.05).mean()))
        print('height of the reflected arm, in arms %.2f>%.2f, covered %.2f>%.2f'%(got[0][0],got[1][0],got[0][1],got[1][1])); self.assertGreater(got[0][0],2.5); self.assertLess(got[1][0],1.6); self.assertGreaterEqual(got[1][1],got[0][1])
    def test_post_and_crown(self):      # a post that stands in the water near by, a crown 3 m over the water at 20 m
        for name,b,lim in (('post',(4.,.2,-1,.5),.03),('crown',(20.,3.,3.,6.),1e-5)):
            (r0,true),(r1,_)=(reflected(code,*b) for code in PAIR); print('%s: pixels %d, mean %.3f>%.3f'%(name,true.sum(),r0[true].mean(),r1[true].mean())); self.assertGreater((r0[true]>.02).mean(),.7); self.assertLess(np.abs(r0-r1)[true].mean(),lim)
    def test_wall_from_above(self):      # a wall 1.5 m high near the camera that looks down over the shoulder: no missing rows
        for tilt,height in ((-.45,2.5),(-.6,2.5),(-.6,3.5)):
            look(tilt,height); a,b=((lambda r,true:(r[true]>.02).mean())(*reflected(code,3.,2.,-1,1.5)) for code in PAIR); print('wall, tilt %.2f, eye %.1f m: covered %.2f>%.2f'%(tilt,height,a,b)); self.assertGreater(a,.8); self.assertGreater(b,a-.02)
    def test_cost(self): n,m=map(len,PAIR); print('bytecode %d>%d'%(n,m)); self.assertLess(m,1.35*n)


if __name__=='__main__': unittest.main()
