"""Execute the compiled colour pass on the CPU: off means identical, day only deepens."""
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
    def test_neutral_states_match_the_original(self):
        for args in (dict(force=0),dict(force=.65,mean=.085),dict(force=.65,mean=0),dict(force=.65,far=3000)):
            f=args.pop('force'); base=dict(G=(.5,.89,.9),**args)
            d=abs(grade(OLD,self.rgb,0,**base)-grade(NEW,self.rgb,f,**base)).max()
            self.assertLess(d,.25/255,args)
    def test_unready_measurement(self):
        self.assertLess(abs(grade(OLD,self.rgb,0,mean=-1)-grade(NEW,self.rgb,.65,mean=-1)).max(),.25/255)
    def test_curve(self):
        v=np.sqrt(luma(grade(NEW,self.grey,.65))); x=np.sqrt(luma(self.grey)); d=v-x
        self.assertTrue((np.diff(v)>-1e-6).all())
        self.assertLess(d[(x>.1)&(x<.45)].max(),-.002)
        self.assertGreater(d[(x>.6)&(x<.8)].min(),.01)
        self.assertLess(abs(d).max(),.064)
        self.assertLess(abs(d[[0,-1]]).max(),.001)
    def test_tint_and_range(self):
        out=grade(NEW,self.grey,.65); g=self.grey[:,0]
        shade,sun=out[(g>.1)&(g<.25)],out[(g>.8)&(g<.92)]
        self.assertTrue((shade[:,2]>shade[:,0]).all() and (sun[:,0]>sun[:,2]).all())
        lit=np.array([[.97,.82,.6]],np.float32); a,b=grade(NEW,lit,0),grade(NEW,lit,.65)
        self.assertLess(b[0,2]/b[0,0],a[0,2]/a[0,0]+.01)
        out=grade(NEW,self.rgb,1,G=(.5,.89,.9))
        self.assertTrue(np.isfinite(out).all() and out.min()>=0 and out.max()<=1)
    def test_cost(self):
        (a,ta),(b,tb)=count(OLD),count(NEW)
        self.assertLessEqual(b-a,45); self.assertEqual(ta,tb)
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
