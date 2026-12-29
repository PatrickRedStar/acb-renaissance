"""Execute the compiled colour pass on the CPU: off means identical, day lifts shade and keeps edges."""
import subprocess, sys, tempfile, unittest
from pathlib import Path
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from apply import SHADERS, compile_ps, programs, swap
from ps3 import count, run
AO=HERE.parents[1]/'upstream/gfx/ao'
OLD,NEW=programs(AO,'GrPs')
LW=np.array([.2126,.7152,.0722],np.float32)


def grade(code,rgb,force,mean=.16,G=(0,0,0),far=0,tint=(1.65,.64),sky=1,roof=0,night=0,around=None,clouds=False,left=None):
    """G defaults isolate the new part: no colour table, no older tint removal."""
    rgb=np.asarray(rgb,np.float32); full=lambda v:lambda q:np.broadcast_to(np.asarray(v,np.float32),q.shape)
    pad=np.concatenate([rgb,np.zeros_like(rgb[...,:1])],-1)
    uv=np.zeros(rgb.shape[:-1]+(4,),np.float32)
    P=(1.0001,-.1); depth=P[0]+P[1]/far if far else 0
    return run(code,uv,{0:(1,)*4,1:(0,)*4,200:(*G,force),201:(*P,1,roof),202:(.003,.06,night,0)},
               {0:lambda q:pad,1:lambda q:q**1.2,2:full((tint[0],sky,tint[1],1+mean)),3:full((0 if clouds else depth,)*4),5:full((depth,)*4),4:(lambda q,k=full((*np.asarray(rgb.reshape(-1,3).mean(0) if around is None else around)**2,30)):k(q) if left is None else np.where(q[...,:1]<0,np.float32((*np.asarray(left)**2,30)),k(q)))})[...,:3]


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
        x=np.sqrt(luma(self.grey)); shade=(x>.1)&(x<.3); last=-1
        for mean in (.2,.1,.04):
            v=np.sqrt(luma(grade(NEW,self.grey,.65,mean=mean))); d=v-x
            self.assertTrue((np.diff(v)>-1e-6).all())
            # The ratio between a hold and its wall never shrinks in shade.
            self.assertGreater((np.diff(np.log(v[shade]))/np.diff(np.log(x[shade]))).min(),1)
            self.assertGreater(d[shade].mean(),last); last=d[shade].mean()
            self.assertLess(d.max(),.08); self.assertLess(abs(d[[0,-1]]).max(),.005)
    def test_under_a_roof(self):
        # Without the knob a closed space keeps the game's own tone; with it dark corners rise, neutral, holds keep their ratio.
        x=np.sqrt(luma(self.grey)); v=np.sqrt(luma(grade(NEW,self.grey,.65,mean=.03,sky=0))); self.assertLess(abs(v-x).max(),1/255)
        up=grade(NEW,self.grey,.65,mean=.03,sky=0,roof=.75); w=np.sqrt(luma(up)); q=(x>.05)&(x<.3)
        self.assertGreater((w-v)[q].min(),.008); self.assertLess(np.ptp(up[q],axis=1).max(),1e-4); self.assertGreater((np.diff(np.log(w[q]))/np.diff(np.log(x[q]))).min(),.95); self.assertTrue((np.diff(w)>-1e-6).all())
        for far in (20,900): self.assertLess(luma(grade(NEW,self.grey[200:201],.65,far=far,sky=0))[0],luma(self.grey[200:201])[0]+1e-4)
    def test_night(self):
        def f(c,**k): c=np.array([c],np.float32); return [grade(NEW,c,0,night=n,clouds=True,**k)[0] for n in (0,1)]      # clouds: s3 is empty in the game
        lum=lambda c:np.sqrt(luma(c[None]))[0]
        for c in ((.58,.62,.58),(.3,.33,.34)): a,b=f(c); self.assertLess(lum(b),.76*lum(a)); self.assertGreater(lum(b),.6*lum(a)); self.assertGreater(b[2]/b[0],1.05*a[2]/a[0])      # moonlit stone: darker and cooler, never black
        for c in ((.85,.62,.36),(.6,.42,.24)): a,b=f(c); self.assertGreater(lum(b),lum(a)); self.assertLess(lum(b),1.12*lum(a))      # a wall by a lamp rises a little
        a,b=f((.11,.1,.11)); self.assertGreater(lum(b),.85*lum(a)); self.assertLess(lum(b),lum(a))      # a wall no lamp reaches keeps its stones
        a,b=f((.05,.06,.12),far=5000); self.assertLess(abs(a-b).max(),1/255)      # the sky
        for d in (500,1200): a,b=f((.5,.55,.55),far=d,around=(0,0,0)); self.assertLess(lum(b),.76*lum(a)); a,b=f((.7,.5,.28),far=d,around=(0,0,0)); self.assertGreater(lum(b),lum(a))      # beyond the quarter frame a lit window stays lit
        lamp,moon=np.array((.7,.5,.3)),np.array((.4,.43,.42))      # one brown brick is no torch, one grey one by a torch is lit
        a,b=f((.6,.42,.24),around=moon); self.assertLess(lum(b),.8*lum(a)); a,b=f((.4,.42,.4),around=lamp); self.assertGreater(lum(b),lum(a))
        cape,grass=np.array((.42,.1,.08)),np.array((.3,.33,.24))      # red cloth and green grass are orange on average: the cape stood in a warm ring
        for c in (grass,cape): a,b=f(c,around=grass if c is grass else cape)[1],f(c,around=grass,left=cape)[1]; self.assertLess(abs(a-b).max(),2/255)
        a,b=f((.55,.4,.25),around=moon*.5,left=lamp); self.assertGreater(lum(b),lum(a))      # the rim of a pool of lamplight is lamplight
        a,b=f((1,.97,.6),around=(.95,.94,.6)); self.assertGreaterEqual(lum(b),lum(a)); self.assertLessEqual(b[1],b[0])      # lantern glass burnt to lemon has no orange left to tell it by, and went green
        a,b=f((.9,.9,.88),around=moon); self.assertLess(lum(b),.8*lum(a))      # pale moonlit marble is not glass
        sat=lambda c:1-c.min()/c.max(); dull=lambda c,**k:(lambda a,b:sat(b)/sat(a))(*f(c,**k))      # leaves under the moon were as green as at noon
        for c in ((.17,.29,.145),(.18,.27,.19)): self.assertLess(dull(c),.72); self.assertGreater(dull(c),.4); self.assertGreater(dull(c,around=lamp),.97)
        self.assertGreater(dull((.45,.1,.1)),.97); self.assertGreater(dull((.2,.3,.32)),.97)      # the red cloak and the river keep their colour
        for q in (lamp,moon): x=np.sqrt(luma(grade(NEW,self.grey,0,night=1,around=q))); self.assertTrue((np.diff(x)>-1e-6).all())
    def test_night_is_not_tied_to_the_clouds(self):
        s=(HERE/'apply.py').read_text(); q=s[s.index('q4 = '):]; self.assertNotIn('z &&',q[:q.index(';')]); self.assertNotIn('skOn',q[:q.index(';')])      # skOn is every frame: the night was off in the game
    def test_tint_and_range(self):
        out=grade(NEW,self.grey,.65); g=self.grey[:,0]; q=(g>.1)&(g<.92)
        dark,sun=q&(g<.4),q&(g>.55)      # shade a touch cool, sun warm
        self.assertTrue((out[dark,2]>out[dark,0]).all() and (out[dark,2]-out[dark,0]).max()<.05); self.assertTrue((out[sun,0]>out[sun,2]+.005).all())
        chroma=lambda c:c.max()-c.min()
        for c,calm in (((.75,.42,.2),1),((.35,.45,.12),1),((.6,.1,.1),0)):
            c=np.array([c],np.float32); a,b=[t[0]/np.sqrt(luma(t))[0] for t in (grade(NEW,c,0),grade(NEW,c,.65))]
            (self.assertLess if calm else self.assertGreater)(chroma(b),chroma(a)*(1 if calm else .97))
        for far in (0,30,800):
            out=grade(NEW,self.rgb,1,G=(.5,.89,.9),far=far)
            self.assertTrue(np.isfinite(out).all() and out.min()>=0 and out.max()<=1)
    def test_haze_grows_with_distance(self):
        dark=np.full((1,3),.2,np.float32); v=[float(luma(grade(NEW,dark,.65,far=f))[0]) for f in (2,150,300,800)]
        self.assertLess(abs(v[1]-v[0]),1e-4); self.assertTrue((np.diff(v[1:])>0).all()); self.assertLess(v[-1]-v[0],.08)
    def test_sky_only_softens(self):
        a,b=(grade(NEW,self.grey,f,far=3000)[:,1] for f in (0,.65))
        self.assertTrue((np.diff(b)>0).all()); self.assertLess(b[-1]-b[0],a[-1]-a[0])
        near,far=(grade(NEW,self.rgb,.65,far=f) for f in (1499,1501))
        self.assertLess(abs(near-far).max(),1/255)
    def test_cost(self):
        (a,ta),(b,tb)=count(OLD),count(NEW)
        self.assertLessEqual(b-a,390); self.assertEqual(tb,ta+15);      # the 15 reads and most of it are behind a branch by day
        (a,ta),(b,tb)=[count(q) for q in programs(AO,'ClPs')]; print('grade %d, detail pass %d>%d instructions, reads %d>%d'%(count(NEW)[0],a,b,ta,tb)); self.assertEqual(tb,ta+9); self.assertLess(b-a,240)
    def test_glare(self):
        """The shoulder follows the local mean: off is identical, a sunlit wall drops, its relief keeps the ratio."""
        src=(AO/'clar.hlsl').read_text(); near=lambda q:compile_ps((AO/'common.hlsl').read_text()+swap(q,[(' if (z > 2000) return c;','')])); old,new=near(src),near(swap(src,SHADERS['ClPs'][1]))      # the interpreter has no branches
        H,W=90,160; Y,X=np.mgrid[:H,:W]; uv=np.stack([(X+.5)/W,(Y+.5)/H,0*X,0*X],-1).reshape(-1,4).astype(np.float32); P=(1.0001,-.1)
        def clar(code,level,strength,z=10.,sky=1.,hue=(1,1,1),all=0):
            l=(level*(1+.1*np.where(X//3%2,1,-1))).astype(np.float32); im=l[...,None]*np.array((*hue,1),np.float32); far=im*im; far[...,3]=z
            def tex(a): return lambda q:a[np.clip((q[...,1]*H).astype(int),0,H-1),np.clip((q[...,0]*W).astype(int),0,W-1)]
            out=run(code,uv,{0:(*P,0,0),1:(W,H,1/W,1/H),4:(.3,.3,0,1),5:(strength,0,0,0)},{0:tex(im),1:tex(np.full((H,W,4),P[0]+P[1]/z,np.float32)),2:tex(far),3:lambda q:np.broadcast_to(np.float32([1.5,sky,.7,1.2]),q.shape)}); out=out.reshape(H,W,4)[30:60,50:110]; return out if all else out[...,0]
        for level in (.2,.75): np.testing.assert_allclose(clar(old,level,0),clar(new,level,0),atol=1e-5)
        a,b=clar(new,.75,0),clar(new,.75,.65); self.assertLess(b.mean(),a.mean()-.08); self.assertGreater(np.ptp(b)/b.mean(),.97*np.ptp(a)/a.mean())
        self.assertLess(abs(clar(new,.3,.65)-clar(new,.3,0)).max(),1e-5)
        # Under a roof pale haze goes down and grey, its relief stays; torch light and dark stone do not change.
        haze,torch=(1,.9,.72),(1,.7,.35)
        a,b=(clar(new,.6,.65,z=30.,sky=q,hue=haze,all=1) for q in (1,0)); self.assertLess(b[...,1].mean(),.85*a[...,1].mean()); self.assertGreater(np.ptp(b[...,1])/b[...,1].mean(),.97*np.ptp(a[...,1])/a[...,1].mean())
        self.assertLess((b[...,0]/b[...,2]).mean(),(a[...,0]/a[...,2]).mean()-.1)
        for level,hue in ((.75,torch),(.2,haze)): self.assertLess(abs(clar(new,level,.65,z=30.,sky=0,hue=hue,all=1)-clar(new,level,.65,z=30.,hue=hue,all=1)).max(),1e-5)
        # A burnt highlight on something close is not haze, even when no sky is in view.
        for level in (.6,.9): self.assertLess(abs(clar(new,level,.65,z=6.,sky=0,hue=haze,all=1)-clar(new,level,.65,z=6.,hue=haze,all=1)).max(),1e-5)
    def test_measurement(self):
        old,new=programs(AO,'GrMb')
        def one(code,cell,past,seen=0):
            t=lambda v:lambda q:np.broadcast_to(np.asarray(v,np.float32),q.shape); d=lambda q:np.where(q[...,1:2]<seen,1.0001-.1/3000,1.0001-.1/20)*np.ones(4,np.float32)
            return run(code,np.zeros((1,4),np.float32),{201:(1.0001,-.1,0,0),202:(.003,.06,0,0)},{0:t(cell),2:t(past),3:d})[0]
        cell,black=(1.2,.9,.6,.16),(0,0,0,0)
        for c,past in ((cell,black),(cell,(1.3,1,.7,1)),(black,black),(black,(1.3,1,.7,1))):
            np.testing.assert_allclose(one(old,c,past)[[0,2]],one(new,c,past)[[0,2]],atol=1e-6)
        self.assertAlmostEqual(float(one(new,cell,black)[3]),1.16,5)
        self.assertEqual(float(one(new,black,black)[3]),0)
        self.assertAlmostEqual(float(one(new,black,(1.3,1,.7,1.2))[3]),1.2,5)
        # Open sky: up within about a second, down over about 20 s, one hidden frame changes next to nothing.
        y=0
        for i in range(120): y=float(one(new,cell,(1.3,y,.7,1.2),seen=.3)[1])
        self.assertGreater(y,.85); self.assertLess(float(one(new,cell,(1.3,0,.7,1.2),seen=.05)[1]),.02*.35)
        low=float(one(new,cell,(1.3,y,.7,1.2))[1]); self.assertAlmostEqual(y-low,.0008,5); self.assertEqual(float(one(new,cell,(1.3,0,.7,1.2))[1]),0)
    def test_state(self):
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['clang','-std=c11','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Werror',
                            str(HERE/'test_state.c'),'-o',t+'/s'],check=True)
            for mode in ('unset','0','1'): subprocess.run([t+'/s',mode],check=True)


if __name__=='__main__': unittest.main()
