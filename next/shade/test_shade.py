"""The shipped programs on exact depth: a 5 cm ledge must shade the wall below it, open surfaces and people's outlines must not darken, and a figure gets neither a pale rim nor a second shadow."""
from pathlib import Path
import importlib.util, re, subprocess, sys, tempfile, unittest
import numpy as np
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path.insert(0,str(HERE.parent/'grade'))
from ps3 import count, run
spec=importlib.util.spec_from_file_location('shade_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)
AO=ROOT/'upstream/gfx/ao'; COMMON=(AO/'common.hlsl').read_text()
OLD=ap.compile_ps(COMMON+(AO/'ao.hlsl').read_text()); JOIN=ap.compile_ps(COMMON+(AO/'giapply.hlsl').read_text()); P=ap.programs(AO)
K={m[1]:float(m[2]) for m in re.finditer(r'#define (SH_\w+) ([\d.]+)f?',(HERE/'shade_state.h').read_text())}
W,H,T,F=160,120,(.0474,.03556),(1.0001,-.1)      # a 160x120 piece of the 1440p picture, same metres per pixel
X,Y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*T[0],(1-(np.arange(H)+.5)/H*2)*T[1])


def corner(code,z,day=1,up=1,scale=1440,sun=(0,0,0,0),light=.8,T=T,water=(0,1,0,1e6)):
    H,W=z.shape
    uv=np.stack([*np.meshgrid((np.arange(W)+.5)/W,(np.arange(H)+.5)/H),0*z,0*z+1],-1).astype('f4'); vp=np.stack([*np.meshgrid(np.arange(W),np.arange(H)),0*z,0*z+1],-1).astype('f4'); d=(F[0]+F[1]/z).astype('f4')
    def tex(q):
        v=d[np.clip(np.floor(q[...,1]*H),0,H-1).astype(int),np.clip(np.floor(q[...,0]*W),0,W-1).astype(int)]; return np.repeat(v[...,None],4,-1)
    ring={2:(.35,1.5,.5*H/T[1],.13*scale),3:(1.2,1.8,45,1/90)} if code is OLD else {2:(.3,1.8,.5*H/T[1],.18*scale),3:(K['SH_NS']+(K['SH_S']*K['SH_CORNER']-K['SH_NS'])*day,K['SH_NL']+(K['SH_L']*K['SH_CORNER']-K['SH_NL'])*day,45,1/90),5:(0,-.6*up,.82+.12*day,.45-.1*day),6:sun,7:water}
    return np.nan_to_num(run(code,uv,{0:(*F,0,0),1:(*T,1/W,1/H),**ring},{0:tex,1:lambda q:np.full(q.shape,light,'f4')},vp)[...,0])


def wall(ledge,z=10.,low=.02,high=.08):      # a wall facing the eye with a ledge just above eye level: its front and the underside the eye sees
    near=z-ledge; out=np.full((H,W),z); under=(Y>low/z)&(Y<=low/near); out[under]=low/Y[under]; out[(Y>low/near)&(Y<high/near)]=near; return out


def figure(W=640,H=360,ty=.427,pitch=.28,eye=1.8):      # a person 1.8 m tall 4 m ahead on flat ground, the whole picture; world: x right, y ahead, z up
    x,y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*ty*W/H,(1-(np.arange(H)+.5)/H*2)*ty); c,s=np.cos(pitch),np.sin(pitch)
    ray=np.stack([x,c+y*s,y*c-s],-1); view=lambda v:(v[0],v[1]*s+v[2]*c,v[1]*c-v[2]*s)      # world to camera axes
    with np.errstate(all='ignore'):
        ground=np.where(ray[...,2]<0,-eye/ray[...,2],1e4); lo,hi=np.array([-.2,4,-eye]),np.array([.2,4.25,1.8-eye]); a,b=lo/ray,hi/ray; n,f=np.minimum(a,b).max(-1),np.maximum(a,b).min(-1)
    body=(n<f)&(n<ground); z=np.minimum(np.where(body,n,ground),60.); return z,body,ray*z[...,None],view,(ty*W/H,ty)


def step(dist=4,lift=.1,bump=.008,eye=1.8):      # a foot in mid-step over cobbles, the axis of the eye meets the ground under it
    c,s=np.cos(np.arctan2(eye-.05,dist)),np.sin(np.arctan2(eye-.05,dist)); ray=np.stack([X,c+Y*s,Y*c-s],-1); o=np.array([0,-dist,eye]); z=-eye/ray[...,2]; body=np.full(z.shape,1e9)
    for _ in range(12): x,y=X*z,ray[...,1]*z-dist; z=(bump*(np.sin(48*x+1.3*np.sin(y*9))*np.sin(57*y)+.35*np.sin(x*151+2*np.sin(y*83)))-eye)/ray[...,2]
    for lo,hi in (((-.05,-.14,lift),(.05,.14,lift+.08)),((-.045,.03,lift+.08),(.045,.13,lift+.9))):      # the sole and the leg
        with np.errstate(all='ignore'): a,b=(np.array(lo)-o)/ray,(np.array(hi)-o)/ray
        n,f=np.minimum(a,b).max(-1),np.maximum(a,b).min(-1); body=np.where(n<f,np.minimum(n,body),body)
    return np.minimum(z,body),body<z


class Shade(unittest.TestCase):
    def test_no_rim_on_the_ground_round_a_figure(self):
        # Paving seen at a slant, 3.6 m away; a coat hangs in front of its left half, and a second one leaves a gap 9 pixels wide.
        for gap in (0,9):
            z=3.6/(1-1.6*Y); edge=80; z[:,:edge]=3.3
            if gap: z[:,edge+gap:]=3.3
            a=corner(P['ShPs'],z)[50:70]; near=a[:,edge+1:edge+(gap or 6)-1].mean()
            if not gap: rest=a[:,edge+9:edge+16].mean()
            self.assertGreater(near,.9*rest)
    def test_no_rim_under_a_foot_on_rough_paving(self):
        z,foot=step(); a=corner(P['ShPs'],z); d,cur=np.full(z.shape,99),foot
        for k in range(1,21): near=np.any([np.roll(cur,q,x) for q in (-1,1) for x in (0,1)],0)|cur; d[near&~cur]=k; cur=near
        self.assertGreater(a[d<7].mean(),.9*a[(d>9)&(d<21)].mean())
    def test_no_second_shadow_of_a_figure(self):
        z,body,p,view,t=figure(); e=np.radians(35); away=np.array([.6,-.8,0]); sun=(*view((-.6*np.cos(e),.8*np.cos(e),np.sin(e))),K['SH_SUN'])      # low sun ahead on the left: the shadow comes towards the eye
        f=lambda q:q-corner(P['ShPs'],z,scale=360,T=t); d=f(corner(P['ShPs'],z,scale=360,T=t,sun=sun)); q=p-np.array([.1,4,-1.8]); along=q@away; ground=~body&(abs(p[...,2]+1.8)<1e-3)&(abs(q[...,0]*.8+q[...,1]*.6)<.12)
        self.assertGreater(d[ground&(along>.03)&(along<.2)].mean(),.1); self.assertLess(d[~body&(along>.6)].max(),.02)      # touches the feet, ends long before the 2.6 m of the real one
    def test_water_takes_no_corner_shadow(self):      # a post in the river stood in black smoke
        z,body,p,view,t=figure(); up=view((0,0,1)); f=lambda h:corner(P['ShPs'],z,scale=360,T=t,water=(*up,h)); dry,wet,low=f(1e6),f(1.8),f(1.6); foot=~body&(abs(p[...,2]+1.8)<1e-3)&(np.hypot(p[...,0],p[...,1]-4.1)<.5)
        self.assertGreater(dry[foot].mean(),.1); self.assertLess(wet[~body&(z<50)].max(),1e-3); self.assertLess(abs(wet-dry)[body].max(),1e-3)      # the post itself keeps its shading
        self.assertLess(abs(low-dry).max(),1e-3)      # paving 20 cm below the level of some other water
    def test_small_ledge_shades_wall(self):
        for ledge,least in ((.05,.2),(.14,.33)):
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
    def test_round_bodies_stay_mild(self):
        # An arm of 5 cm radius beside a torso of 15 cm at six metres.
        x=X*6; z=np.full((H,W),30.); t=abs(x+.05)<.15; z[t]=6-np.sqrt(.15**2-(x[t]+.05)**2); a=abs(x-.12)<.05; z[a]=np.minimum(z[a],6-.05-np.sqrt(.05**2-(x[a]-.12)**2))
        flat=wall(.05); body=corner(P['ShPs'],z)[(t|a)&(abs(Y)<.02)].mean(); ledge=corner(P['ShPs'],flat)[(Y*10<.005)&(Y*10>-.04)&(abs(X*10)<.3)].mean(); print('body %.2f, wall by a 5 cm ledge %.2f'%(body,ledge)); self.assertLess(body,.6*ledge)
    def test_faces_close_by_stay_smooth(self):
        # A head of flat facets 3 cm wide, 10 cm in radius, with another head beside it and 10 cm nearer, half a metre before a wall; the whole picture.
        w,h=640,360; t=(.427*w/h,.427); x=np.broadcast_to(((np.arange(w)+.5)/w*2-1)*t[0]*1.05,(h,w)); a=np.round(x/.03)*.03; z=np.full((h,w),1.55); f=abs(x)<.075; z[f]=(1.05+(a*a+2*a*(x-a))/.2)[f]; z[(x<-.085)&(x>-.28)]=.95
        o=corner(P['ShPs'],z,scale=h,light=.6,T=t)[h//2-20:h//2+20].mean(0)[f[0]]; self.assertLess(o.mean(),.22)
        full=corner(P['ShPs'],z*2.2,scale=h,light=.6,T=t)[h//2-20:h//2+20].mean(0)[f[0]]; print('face a metre away: shade %.2f, beyond two metres %.2f'%(o.mean(),full.mean())); self.assertGreater(full.mean(),.3)
    def test_deep_shade_keeps_detail(self):
        z=np.where(abs(X*10)<.06,10.,9.7); m=(abs(X*10)<.03)&(abs(Y)<.02); f=lambda l,**k:corner(P['ShPs'],z,light=l,**k)[m].max()      # a slot 12 cm wide and 30 cm deep
        left=[self.join(P['ShAp'],f(l),np.full((1,3),l)).min() for l in (.08,.12,.2,.3)]; self.assertGreater(left[0],.04); self.assertGreater(min(left[1:]),.048); self.assertTrue((np.diff(left)>0).all())      # dark, not black, and texture keeps its order
        self.assertGreater(f(.42),.92); self.assertEqual(f(.1,day=0),f(.42,day=0))      # half-lit corners and nights keep their strength
    def test_night_as_before(self):
        z=wall(.14); a,b=corner(OLD,z).mean(),corner(P['ShPs'],z,0).mean(); self.assertLess(b-a,.02)
    def test_sun_contact(self):
        sun=(.3,.7,-.648,K['SH_SUN']); z=wall(.14); f=lambda **k:corner(P['ShPs'],z,sun=sun,**k)-corner(P['ShPs'],z); m=(Y*10<0)&(Y*10>-.1)&(abs(X*10)<.3); front=(Y*9.86>.035)&(Y*9.86<.075)&(abs(X*10)<.3)
        self.assertGreater(f()[m].mean(),.2); self.assertGreater(corner(P['ShPs'],z,sun=sun)[m].mean(),.5); self.assertLess(abs(f()[front]).max(),.02)          # below the ledge, not on its lit front
        self.assertLess(abs(corner(P['ShPs'],z,sun=sun,light=.3)-corner(P['ShPs'],z,light=.3)).max(),1e-6)                                                # already in shade: not darkened twice
        away=corner(P['ShPs'],z,sun=(0,.7,.714,.62))-corner(P['ShPs'],z); self.assertLess(abs(away[m]).max(),1e-6)
        for flat in (np.full((H,W),10.),6/(1-9*Y)): self.assertLess(abs(corner(P['ShPs'],flat,sun=sun)-corner(P['ShPs'],flat))[2:-2,2:-2].max(),.01)
        z=np.full((H,W),10.); z[:,60:100]=6.; self.assertLess(corner(P['ShPs'],z,sun=sun).max(),1e-3)
    def join(self,code,o,c):
        n=len(c); uv=np.full((n,4),.5,'f4'); f=lambda v:lambda q:np.broadcast_to(np.asarray(v,'f4'),q.shape)
        return run(code,uv,{3:(4,4.5,45,1/90),4:(0,1,2,1.2),5:(.01,.01,0,0)},{0:f((o,10,0,1)),1:lambda q:np.concatenate([c,c[:,:1]],1).astype('f4'),2:f((0,0,0,10)),3:f((.1,.1,.1,10))},0*uv+7)[:,:3]
    def test_join(self):
        c=np.array([[.2,.2,.2],[.9,.9,.9]]); a,b=self.join(JOIN,0,c),self.join(P['ShAp'],0,c); np.testing.assert_array_equal(a,b)      # no occlusion: the same picture
        r=self.join(P['ShAp'],.5,c); self.assertGreater(r[0,2],r[0,0]); self.assertAlmostEqual(r[1,0],r[1,2],places=5)      # cool shade, neutral in the sun
        self.assertGreater((r[1]/b[1]).mean(),(r[0]/b[0]).mean()); self.assertGreater(self.join(P['ShAp'],.9,c).min(),.02)
    def test_bounce_has_no_specks_on_outlines(self):
        # A bright plank five metres away, 5 pixels wide and slanted, before a dark wall; colour averaged over four samples, depth of the first, buffers sampled as the game's passes do.
        w,h=160,96; x,y=np.meshgrid(np.arange(w)+.5,np.arange(h)+.5); g=lambda a,b:abs((x+a/16-w/2)-(y+b/16-h/2)*.11)<2.5; ins=[g(*o) for o in ((-2,-6),(6,-2),(-6,2),(2,6))]
        c=np.mean([np.where(i[...,None],(.75,.73,.70),(.27,.29,.32)) for i in ins],0); z=np.where(ins[0],5,5.4); at=lambda t,i,j:t[2+j::4,2+i::4]; q=n=0
        for i,j in ((-1,-1),(0,-1),(-1,0),(0,0)): k=np.clip(1-abs(at(z,i,j)-at(z,0,0))/(.05*at(z,0,0)+.1),0,1)+.001; q=q+at(c,i,j)**2*k[...,None]; n=n+k
        half=z[::2,::2]; e=np.concatenate([np.where((half==5)[...,None],.02,.06).repeat(3,-1),half[...,None]],-1); q=np.concatenate([q/n[...,None],at(z,0,0)[...,None]],-1)
        def tex(t,lin=False):
            H,W=t.shape[:2]; p=lambda b,a:t[np.clip(b,0,H-1).astype(int),np.clip(a,0,W-1).astype(int)]
            def f(u):
                a,b=u[...,0]*W-.5*lin,u[...,1]*H-.5*lin; i,j=np.floor(a),np.floor(b)
                if not lin: return p(j,i).astype('f4')
                r,s=(a-i)[...,None],(b-j)[...,None]; return ((p(j,i)*(1-r)+p(j,i+1)*r)*(1-s)+(p(j+1,i)*(1-r)+p(j+1,i+1)*r)*s).astype('f4')
            return f
        uv=np.stack([x/w,y/h,0*x,0*x+1],-1).astype('f4'); o=run(P['ShAp'],uv,{3:(1.2,1.8,45,1/90),4:(4.5,.95,2,1.2),5:(2/w,2/h,0,0)},{0:tex(np.stack([0*z,z,0*z,0*z],-1)),1:tex(np.concatenate([c,c[...,:1]],-1)),2:tex(e),3:tex(q,True)},0*uv+7)[...,:3]@np.array([.3,.59,.11])
        cover=np.mean(ins,0); off=abs(o-(cover*o[h//2,w//2]+(1-cover)*o[h//2,20]))[12:-12,16:-16]; self.assertLess((off>.03).sum()/(h-24),.6)      # was 3 pixels in every row
    def test_cost(self):
        (a,ta),(b,tb)=count(OLD),count(P['ShPs']); print('corner pass %d>%d instructions, reads %d>%d'%(a,b,ta,tb)); self.assertEqual(tb,ta+33); self.assertLess(b-a,1680)
        self.assertEqual(count(JOIN)[1],count(P['ShAp'])[1])
    def test_switch(self):
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['clang','-std=c11','-O1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all',HERE/'test_state.c','-lm','-o',t+'/s'],check=True)
            subprocess.run([t+'/s'],check=True); subprocess.run([t+'/s','0'],check=True)
        a=ap.swap((ROOT/'upstream/gfx/ao.h').read_text(),ap.EDITS['ao.h'][1:]); self.assertIn('if (shOn()) {',a)


if __name__=='__main__': unittest.main()
