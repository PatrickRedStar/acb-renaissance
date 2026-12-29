"""The dome shader on the CPU, taken from the sources the build starts from: the day is unchanged, the night fades over 21 degrees whether clouds stand there or not, and the red of dawn waits for the sun."""
from pathlib import Path
import importlib.util, re, shutil, sys, tempfile, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path[:0]=[str(HERE.parent/'grade'),str(ROOT/'tools')]
from ps3 import count, run
from baseline import overlay
spec=importlib.util.spec_from_file_location('horizon_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)


def patched():
    with tempfile.TemporaryDirectory() as t:
        g=Path(t)/'gfx'; shutil.copytree(ROOT/'upstream/gfx',g); [overlay(g,ROOT/'upstream'/v) for v in ('y8','y9')]; a=[(g/n).read_text() for n in ('ao/skyup.hlsl','sky.h')]
        ap.apply(g); code=re.search(r'SkUp\[\] = \{([^}]*)\}',(g/'ao_sh.h').read_text())[1]; return a,tuple(int(x,16) for x in code.split(',')),(g/'sky.h').read_text()
(SHADER,BEFORE),NEW,AFTER=patched(); OLD=ap.compile_ps((ROOT/'upstream/gfx/ao/common.hlsl').read_text()+SHADER)


def dome(code,share,night=1,haze=1):      # a column of pixels from the horizon to 40 degrees: how much of our black sky covers a white game sky
    n=len(UP); one=np.ones((1,n,1),'f4'); uv=np.concatenate([one*.5,one*.5,one*.5,one],-1); vp=np.stack([np.zeros(n),np.arange(n)[::-1],0*UP,0*UP],-1).astype('f4')[None]
    c={i:(0,0,0,0) for i in (*range(19,24),103,128,129,130)}; c.update({23:(1,1,1,1),103:(0,0,0,0),200:(1,1/n,0,1),201:(0,1,.42,1e-3),202:(0,0,0,night),203:(0,0,.42*n/(n-1),0),204:(0,0,0,0),205:(0,0,0,0),206:(haze,0,0,0)})
    tex={0:lambda q:np.full(q.shape,.5,'f4'),1:lambda q:np.full(q.shape,2.,'f4'),2:lambda q:np.stack([0*q[...,0]]*3+[0*q[...,0]+share],-1).astype('f4')}
    out=np.nan_to_num(run(code,uv,c,tex,vp))[0]; return 1-out[...,0]      # the game sky is 2 times the vertex colour of a half
UP=np.linspace(0,.84,85); Z=np.sin(np.arctan(UP))


def clock(text,name,hour):      # one of the hour curves of sky.h
    e=re.search(r'\b%s = ((?:[^,()]|\((?:[^()]|\([^()]*\))*\))*)'%name,text)[1]
    f=lambda a,b,x:(lambda t:t*t*(3-2*t))(min(max((x-a)/(b-a),0),1)); return eval(re.sub(r'(\d*\.\d*)f',r'\1',e),{'skS':f,'hr':hour})


class Horizon(unittest.TestCase):
    def test_day_is_unchanged(self):
        for share in (0,.4,1,1.7,2): self.assertLess(abs(dome(OLD,share,0,0)-dome(NEW,share,0,0)).max(),1e-5)
    def test_night_fades_into_the_haze(self):
        for share in (1,1.5,2):      # a cloud is written above 1: it came out as a black hole in the haze
            w=dome(NEW,share,0); self.assertLess(w[Z<.1].max(),.25); self.assertGreater(w[Z>.37].min(),.97); self.assertTrue((np.diff(w)>-.02).all()); self.assertGreater(dome(OLD,share,0)[Z<.1].min(),.97)
    def test_hours(self):
        self.assertIn('st[6][0] = hr > 12 ? st[2][3] : 1 - skS(5.4f, 6.6f, hr);',AFTER); self.assertNotIn('200, old, 6',AFTER)
        self.assertGreater(clock(BEFORE,'gold',5.55),.35); self.assertLess(clock(AFTER,'gold',5.55),.1)
        for h in np.arange(5,6.5,.05): self.assertLessEqual(clock(AFTER,'gold',h),clock(AFTER,'lit',h)+1e-9)
        for h in (6.4,8,12,18,19.4,20,20.5,21): self.assertAlmostEqual(clock(BEFORE,'gold',h),clock(AFTER,'gold',h))      # dusk is the one everybody liked
        for h in np.arange(5.3,7,.1): self.assertGreater(clock(AFTER,'day',h),.45*clock(AFTER,'gold',h))      # the sky lightens first, as it goes out last at dusk
        self.assertLess(clock(BEFORE,'day',6),.1); self.assertLess(clock(AFTER,'day',4.6),1e-6)
        for h in (8.2,12,18.6,19.4,20,21,22): self.assertAlmostEqual(clock(BEFORE,'day',h),clock(AFTER,'day',h))
    def test_cost(self): (a,ta),(b,tb)=count(OLD),count(NEW); self.assertEqual(ta,tb); self.assertLessEqual(b-a,22); print('dome %d>%d instructions'%(a,b))


if __name__=='__main__': unittest.main()
