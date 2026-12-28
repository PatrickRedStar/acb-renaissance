"""Execute the compiled colour pass on the CPU: off means identical, day lifts shade and keeps edges."""
import subprocess, sys, tempfile, unittest
from pathlib import Path
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from apply import programs
from ps3 import count, run
AO=HERE.parents[1]/'upstream/gfx/ao'
OLD,NEW=programs(AO,'GrPs')
LW=np.array([.2126,.7152,.0722],np.float32)


def grade(code,rgb,force,mean=.16,G=(0,0,0),far=0,tint=(1.65,.64)):
    """G defaults isolate the new part: no colour table, no older tint removal."""
    rgb=np.asarray(rgb,np.float32); full=lambda v:lambda q:np.broadcast_to(np.asarray(v,np.float32),q.shape)
    pad=np.concatenate([rgb,np.zeros_like(rgb[...,:1])],-1)
    uv=np.zeros(rgb.shape[:-1]+(4,),np.float32)
    P=(1.0001,-.1); depth=P[0]+P[1]/far if far else 0
    return run(code,uv,{0:(1,)*4,1:(0,)*4,200:(*G,force),201:(*P,0,0)},
               {0:lambda q:pad,1:lambda q:q**1.2,2:full((tint[0],1,tint[1],1+mean)),3:full((depth,)*4)})[...,:3]


def luma(c):
    return np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)@LW


class Grade(unittest.TestCase):
    def setUp(self):
        self.rgb=np.random.default_rng(7).random((20000,3),np.float32)
        self.grey=np.repeat(np.linspace(0,1,1025,dtype=np.float32)[:,None],3,1)
    def test_off_matches_the_original(self):
        for args in (dict(),dict(far=3000),dict(mean=-1),dict(mean=.03,far=300)):
            base=dict(G=(.5,.89,.9),**args)
            self.assertLess(abs(grade(OLD,self.rgb,0,**base)-grade(NEW,self.rgb,0,**base)).max(),.25/255,args)
    def test_shade_lift(self):
        x=np.sqrt(luma(self.grey)); shade=(x>.1)&(x<.3); last=0
        for mean in (.2,.1,.04):
            v=np.sqrt(luma(grade(NEW,self.grey,.65,mean=mean))); d=v-x
            self.assertTrue((np.diff(v)>-1e-6).all())
            # Inside shade neither the step nor the ratio between a hold and its wall may shrink.
            self.assertGreater((np.diff(v)/np.diff(x))[shade[1:]].min(),1)
            self.assertGreater((np.diff(np.log(v[shade]))/np.diff(np.log(x[shade]))).min(),.97)
            self.assertGreater(d[shade].min(),last); last=d[shade].min()
            self.assertLess(d.max(),.15); self.assertLess(abs(d[[0,-1]]).max(),.005)
    def test_tint_and_range(self):
        out=grade(NEW,self.grey,.65); g=self.grey[:,0]; q=(g>.1)&(g<.92)
        dark,sun=q&(g<.4),q&(g>.55)      # shade a touch cool, sun warm
        self.assertTrue((out[dark,2]>out[dark,0]).all() and (out[dark,2]-out[dark,0]).max()<.01); self.assertTrue((out[sun,0]>out[sun,2]+.005).all())
        chroma=lambda c:c.max()-c.min()
        for c,calm in (((.75,.42,.2),1),((.35,.45,.12),1),((.6,.1,.1),0)):
            c=np.array([c],np.float32); a,b=[t[0]/np.sqrt(luma(t))[0] for t in (grade(NEW,c,0),grade(NEW,c,.65))]
            (self.assertLess if calm else self.assertGreater)(chroma(b),chroma(a)*(1 if calm else .97))
        for far in (0,30,800):
            out=grade(NEW,self.rgb,1,G=(.5,.89,.9),far=far)
            self.assertTrue(np.isfinite(out).all() and out.min()>=0 and out.max()<=1)
    def test_haze_grows_with_distance(self):
        dark=np.full((1,3),.2,np.float32); v=[float(luma(grade(NEW,dark,.65,far=f))[0]) for f in (2,20,60,200,800)]
        self.assertTrue((np.diff(v)>0).all()); self.assertLess(v[1]-v[0],.004); self.assertLess(v[-1]-v[0],.06)
    def test_sky_only_softens(self):
        a,b=(grade(NEW,self.grey,f,far=3000)[:,1] for f in (0,.65))
        self.assertTrue((np.diff(b)>0).all()); self.assertLess(b[-1]-b[0],a[-1]-a[0])
        near,far=(grade(NEW,self.rgb,.65,far=f) for f in (1499,1501))
        self.assertLess(abs(near-far).max(),1/255)
    def test_cost(self):
        (a,ta),(b,tb)=count(OLD),count(NEW)
        self.assertLessEqual(b-a,66); self.assertEqual(ta,tb)
    def test_measurement(self):
        old,new=programs(AO,'GrMb')
        def one(code,cell,past):
            t=lambda v:lambda q:np.broadcast_to(np.asarray(v,np.float32),q.shape)
            return run(code,np.zeros((1,4),np.float32),{202:(.003,.06,0,0)},{0:t(cell),2:t(past)})[0]
        cell,black=(1.2,.9,.6,.16),(0,0,0,0)
        for c,past in ((cell,black),(cell,(1.3,1,.7,1)),(black,black),(black,(1.3,1,.7,1))):
            np.testing.assert_allclose(one(old,c,past)[:3],one(new,c,past)[:3],atol=1e-6)
        self.assertAlmostEqual(float(one(new,cell,black)[3]),1.16,5)
        self.assertEqual(float(one(new,black,black)[3]),0)
        self.assertAlmostEqual(float(one(new,black,(1.3,1,.7,1.2))[3]),1.2,5)
        self.assertAlmostEqual(float(one(new,cell,(1.33,1,.67,1.2))[3]),1.2-.003*.04,5)
    def test_state(self):
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['clang','-std=c11','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Werror',
                            str(HERE/'test_state.c'),'-o',t+'/s'],check=True)
            for mode in ('unset','0','1'): subprocess.run([t+'/s',mode],check=True)


if __name__=='__main__': unittest.main()
