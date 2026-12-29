"""The real wall program for two materials on the CPU: seen at a sharp angle close by, a smooth picture must stay smooth over a grainy alpha and a grainy height map; straight on nothing changes."""
from pathlib import Path
import os, runpy, shutil, struct, sys, tempfile, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path[:0]=[str(HERE.parent/'plaster'),str(ROOT/'tools')]
import ps3, view
from baseline import overlay
GAME=Path(os.environ.get('ACB_GAME',Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))
N=256


def defined(code):      # numbers of the constants the program defines
    a=struct.unpack('<%dI'%(len(code)//4),code); i=1; out=[]
    while a[i]!=0xFFFF:
        op=a[i]&0xFFFF
        if op==0xFFFE: i+=1+(a[i]>>16&0x7FFF); continue
        if op==0x51: out.append(a[i+1]&2047)
        i+=1+(a[i]>>24&15)
    return out


def wall(s,alpha,high,weight,eye):      # two pictures with one ramp between them, so every texel of shift shows
    y,x=np.mgrid[0:N,0:N]; c=np.stack([.5+.4*np.sin(x*2*np.pi/N)]*3+[alpha],2).astype(np.float32); flat=np.full((1,1,4),.5,np.float32); a,b,g=s.v['walls']
    s.tex.update({0:[flat],1:[flat],2:ps3.box(c),3:ps3.box(np.concatenate([c[...,:3],np.full((N,N,1),.5,np.float32)],2)),a:ps3.box(np.repeat(high[...,None],4,2).astype(np.float32)),b:[np.ones((1,1,4),np.float32)],g:[flat]})
    s.c[129]=(8,)*4; s.c[130]=(0,)*4; s.c[218]=(7,3.4,-.45,0)
    im,_,hit=s.shot(eye,(40.45,0,1.6),(90,90),weight=lambda X,Z:0*X+weight,fov=26,ao=False); assert hit.all(); v=im[...,1]; return v/v.mean()


rough=lambda v:np.abs(v[1:-1,2:]+v[1:-1,:-2]-2*v[1:-1,1:-1]).mean()


@unittest.skipUnless((GAME/'gfx_sh/546f0258.ps').exists(),'needs the shaders of the installed game')
class Loops(unittest.TestCase):
    def test_smooth_picture_stays_smooth(self):
        rnd=np.random.default_rng(5); grain=lambda k:np.clip(.5+k*rnd.standard_normal((N,N)),0,1); mid=np.full((N,N),.5)
        with tempfile.TemporaryDirectory() as t:
            S=[]
            for name in ('old','new'):
                g=Path(t)/name; shutil.copytree(ROOT/'upstream/gfx',g); [overlay(g,ROOT/'upstream'/v) for v in ('y8','y9')]
                for layer in ('flame','redraw','surfaces','plaster')+(('loops',) if name=='new' else ()): runpy.run_path(str(HERE.parent/layer/'apply.py'))['apply'](g)
                s=view.Scene(g,GAME,[],Path(t)/(name+'.exe'),on=False); S.append(s)
                for q in ('code','shadow'): d=defined(s.v[q]); self.assertEqual(len(d),len(set(d))); self.assertEqual(ps3.valid(s.v[q],t),'')
            sharp,front=(40.1,-.2,1.75),(40.45,-1.2,1.6)
            for what,alpha,high,weight,eye,most in (('share',grain(.08),.4*mid,.5,sharp,.35),('height',mid,grain(.12),0,sharp,.6),('front',mid,grain(.12),0,front,None)):
                a,b=(rough(wall(s,alpha,high,weight,eye)) for s in S); print('%s: roughness %.4f>%.4f'%(what,a,b))
                if most: self.assertLess(b,most*a)
                else: self.assertAlmostEqual(b,a,delta=.05*a)
            (n,k),(m,l)=(ps3.count(s.v['code']) for s in S); self.assertEqual(k,l); self.assertLessEqual(m-n,8); print('wall program %d>%d instructions'%(n,m))


if __name__=='__main__': unittest.main()
