"""The shipped programs on exact depth: a 5 cm ledge must shade the wall below it, open surfaces and people's outlines must not darken."""
from pathlib import Path
import importlib.util, re, subprocess, sys, tempfile, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path.insert(0,str(HERE.parent/'grade'))
from ps3 import count, run
spec=importlib.util.spec_from_file_location('shade_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)
AO=ROOT/'upstream/gfx/ao'; COMMON=(AO/'common.hlsl').read_text()
OLD=ap.compile_ps(COMMON+(AO/'ao.hlsl').read_text()); JOIN=ap.compile_ps(COMMON+(AO/'giapply.hlsl').read_text()); P=ap.programs(AO)
W,H,T,F=160,120,(.0474,.03556),(1.0001,-.1)      # a 160x120 piece of the 1440p picture, same metres per pixel
X,Y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*T[0],(1-(np.arange(H)+.5)/H*2)*T[1])


def corner(code,z,day=1,up=1,scale=1440):
    uv=np.stack([*np.meshgrid((np.arange(W)+.5)/W,(np.arange(H)+.5)/H),0*z,0*z+1],-1).astype('f4'); vp=np.stack([*np.meshgrid(np.arange(W),np.arange(H)),0*z,0*z+1],-1).astype('f4'); d=(F[0]+F[1]/z).astype('f4')
    def tex(q):
        v=d[np.clip(np.floor(q[...,1]*H),0,H-1).astype(int),np.clip(np.floor(q[...,0]*W),0,W-1).astype(int)]; return np.repeat(v[...,None],4,-1)
    ring={2:(.35,1.5,.5*H/T[1],.13*scale),3:(1.2,1.8,45,1/90)} if code is OLD else {2:(.3,1.8,.5*H/T[1],.18*scale),3:(.95+3.05*day,1.2+3.3*day,45,1/90),5:(0,-.6*up,0,0)}
    return np.nan_to_num(run(code,uv,{0:(*F,0,0),1:(*T,1/W,1/H),**ring},{0:tex},vp)[...,0])


def wall(ledge,z=10.,low=.02,high=.08):      # a wall facing the eye with a ledge just above eye level: its front and the underside the eye sees
    near=z-ledge; out=np.full((H,W),z); under=(Y>low/z)&(Y<=low/near); out[under]=low/Y[under]; out[(Y>low/near)&(Y<high/near)]=near; return out


class Shade(unittest.TestCase):
    def test_small_ledge_shades_wall(self):
        for ledge,least in ((.05,.12),(.14,.2)):
            z=wall(ledge); below=(Y*10<.005)&(Y*10>-.04)&(abs(X*10)<.3); far=(Y*10<-.29)&(abs(X*10)<.3)
            new,old=corner(P['ShPs'],z),corner(OLD,z)
            self.assertGreater(new[below].mean(),least); self.assertGreater(new[below].mean(),2*old[below].mean()); self.assertLess(new[far].mean(),.03)
    def test_edge_stays_clean(self):
        z=wall(.14); front=(Y*9.86>.045)&(Y*9.86<.075)&(abs(X*10)<.3); self.assertLess(corner(P['ShPs'],z)[front].mean(),.02)
    def test_above_shades_more_than_below(self):
        z=wall(.14); under=(Y*10<-.02)&(Y*10>-.1)&(abs(X*10)<.3); a=corner(P['ShPs'],z)[under].mean(); b=corner(P['ShPs'],z,up=-1)[under].mean(); self.assertGreater(a,1.4*b)
        z=wall(.14); a=corner(P['ShPs'],z); self.assertGreater(a[(Y*10<.01)&(Y*10>-.05)].mean(),1.15*a[(Y*10>.09)&(Y*10<.15)].mean())      # darker below the ledge than above it
    def test_open_surfaces_and_people(self):
        for z in (3.,10.,40.): self.assertLess(corner(P['ShPs'],np.full((H,W),z)).max(),1e-3)
        steep=6/(1-9*Y); self.assertLess(corner(P['ShPs'],steep)[1:-1,1:-1].max(),.01)
        z=np.full((H,W),10.); z[:,60:100]=6.; self.assertLess(corner(P['ShPs'],z).max(),1e-3)      # a person four metres before the wall: no halo
    def test_night_as_before(self):
        z=wall(.14); a,b=corner(OLD,z).mean(),corner(P['ShPs'],z,0).mean(); self.assertLess(b-a,.02)
    def join(self,code,o,c):
        n=len(c); uv=np.full((n,4),.5,'f4'); f=lambda v:lambda q:np.broadcast_to(np.asarray(v,'f4'),q.shape)
        return run(code,uv,{3:(4,4.5,45,1/90),4:(0,1,2,1.2),5:(.01,.01,0,0)},{0:f((o,10,0,1)),1:lambda q:np.concatenate([c,c[:,:1]],1).astype('f4'),2:f((0,0,0,10)),3:f((.1,.1,.1,10))},0*uv+7)[:,:3]
    def test_join(self):
        c=np.array([[.2,.2,.2],[.9,.9,.9]]); a,b=self.join(JOIN,0,c),self.join(P['ShAp'],0,c); np.testing.assert_array_equal(a,b)      # no occlusion: the same picture
        r=self.join(P['ShAp'],.5,c); self.assertGreater(r[0,2],r[0,0]); self.assertGreater(r[1,0],r[1,2])                            # cool shade, warm sun
        self.assertGreater((r[1]/b[1]).mean(),(r[0]/b[0]).mean()); self.assertGreater(self.join(P['ShAp'],1,c).min(),.02)
    def test_cost(self):
        (a,ta),(b,tb)=count(OLD),count(P['ShPs']); print('corner pass %d>%d instructions, reads %d>%d'%(a,b,ta,tb)); self.assertEqual(ta,tb); self.assertLess(b-a,260)
        self.assertEqual(count(JOIN)[1],count(P['ShAp'])[1])
    def test_switch(self):
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['clang','-std=c11','-O1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all',HERE/'test_state.c','-lm','-o',t+'/s'],check=True)
            subprocess.run([t+'/s'],check=True); subprocess.run([t+'/s','0'],check=True)
        a=ap.swap((ROOT/'upstream/gfx/ao.h').read_text(),ap.EDITS['ao.h'][1:]); self.assertIn('if (shOn()) {',a)


if __name__=='__main__': unittest.main()
