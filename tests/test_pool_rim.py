"""Reflections in a puddle: no light lines along outlines, and the open sky stays in place.

Runs the real FilmP bytecode over a flat wet square with houses and people and compares it with an exact mirror."""
from pathlib import Path
import re,runpy,sys
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'next/plaster'))
import ps3
W,H=640,360; F=.43; ASP=W/H; TILT=-.13; NEAR=(1.,-.1)
eye=np.float32([0,0,1.9]); fw=np.float32([0,np.cos(TILT),np.sin(TILT)]); rt=np.float32([1,0,0]); up=np.cross(rt,fw)
x,y=np.meshgrid((np.arange(W)+.5)/W*2-1,1-(np.arange(H)+.5)/H*2)
view=(fw+x[...,None]*ASP*F*rt+y[...,None]*F*up).astype('f4')
SKY=np.float32([.62,.7,.8]); ROAD=np.float32([.36,.33,.31]); GREY=np.float32([.3,.59,.11])
def person(px): return lambda a,b:((abs(a-px)<.24)&(b<1.45)|((a-px)**2+(b-1.62)**2<.018))&(b>0)
SHAPES=[(28,lambda a,b:(b<5+2*(abs(a+4)<2)+1.5*(abs(a-6)<1))&(b>0)&(abs(a-1.5)>1.2)&(abs(a+9)>1),(.42,.4,.38)),
        (46,lambda a,b:(b<7+3*(abs(a)<3))&(b>0),(.34,.31,.27))]
SHAPES+=[(d,person(px),c) for px,d,c in ((-1.6,9,(.55,.12,.1)),(1.2,12,(.2,.24,.14)),(3.4,8,(.5,.4,.2)),(-4,14,(.12,.12,.16)),
        (.1,17,(.4,.2,.1)),(5.5,19,(.2,.2,.3)),(-7,20,(.45,.4,.3)),(-2.6,24,(.3,.1,.1)))]


def trace(start,ray,far,colour):
    seen=np.zeros(far.shape,bool)
    for depth,shape,c in SHAPES:
        t=(depth-start[...,1])/ray[...,1]; q=start+ray*t[...,None]
        m=shape(q[...,0],q[...,2])&(t>1e-3)&(t<far); far[m]=t[m]; colour[m]=c; seen|=m
    return seen


def point(image):
    return lambda q:image[np.clip((np.nan_to_num(q[...,1])*H).astype(int),0,H-1),np.clip((np.nan_to_num(q[...,0])*W).astype(int),0,W-1)]


def flat(*v): return lambda q:np.broadcast_to(np.float32(v),q.shape[:-1]+(4,))


def reflect(code):
    """Picture with the puddle over the whole ground, its share, and what a perfect mirror shows."""
    dist=np.where(view[...,2]<-1e-4,-eye[2]/np.minimum(view[...,2],-1e-4),1e5); ground=dist<9e4
    scene=np.where(ground[...,None],ROAD,SKY).astype('f4'); ground&=~trace(np.broadcast_to(eye,view.shape),view,dist,scene)
    place=(eye+view*np.where(ground,dist,1)[...,None]).astype('f4'); one=np.ones((H,W,1),'f4')
    m=np.zeros((3,4),'f4'); m[0,:3]=rt/(ASP*F); m[1,:3]=up/F; m[2,:3]=fw; m[:,3]=-m[:,:3]@eye
    consts={190:m[0],191:m[1],192:m[2],193:(*eye,1),194:(*NEAR,1,1),195:(.025,.55,1,1/45),196:(.6,.62,.66,1)}
    inputs={'vPos':np.stack([(x+1)*W/2-.5,(1-y)*H/2-.5,0*x,0*x],-1).astype('f4')}; a=np.frombuffer(code,np.uint32); i=1
    while a[i]!=0xFFFF:
        t=int(a[i]); n=t>>16&0x7FFF if t&0xFFFF==0xFFFE else t>>24&15
        if t&0xFFFF==0x1F and int(a[i+2])>>28&7==1:
            use,index=int(a[i+1])&31,int(a[i+1])>>16&15
            inputs[int(a[i+2])&0x7FF]=np.concatenate([place,one],-1) if (use,index)==(5,1) else np.concatenate([place[...,:2]*.3,0*place[...,:2]],-1) if use==5 else np.ones((H,W,4),'f4')
        i+=1+n
    depth=np.repeat((NEAR[0]+NEAR[1]/dist).astype('f4')[...,None],4,-1)
    r=ps3.run(code,(H,W),inputs,consts,{0:flat(1,1,1,1),1:point(depth),2:point(np.concatenate([scene,one],-1)),3:flat(.49,.49,1,1),
        4:flat(1,1,1,.8),5:flat(*SKY,1),6:flat(0,0,0,0)})
    share=np.clip(np.nan_to_num(r[...,3:]),0,1)*ground[...,None]; mirror=np.broadcast_to(SKY,view.shape).copy(); ray=view.copy(); ray[...,2]*=-1
    seen=trace(place,ray,np.full(dist.shape,1e5),mirror)
    return scene*(1-share)+np.nan_to_num(r[...,:3])*share,scene*(1-share)+mirror*share,ground,seen


def faults(code):
    got,want,ground,seen=reflect(code); got,want=got@GREY,want@GREY; near=lambda v:np.maximum(np.roll(v,3,1),np.roll(v,-3,1))
    middle=ground&(abs(x)<.6)       # at the sides of the frame the reflection fades into the surroundings map
    deep=seen.copy()                # not beside the true edge of the sky: dither makes that edge ragged
    for step in range(1,17):
        for way in (step,-step): deep&=np.roll(seen,way,0)|~np.roll(ground,way,0); deep&=np.roll(seen,way,1)|~np.roll(ground,way,1)
    line=middle&deep&(got-want>.04)&(got-near(got)>.04)
    return int(line.sum()),int((middle&~seen&(want-got>.04)).sum())


def teeth(code):
    """A dark dovecote on a pole before a bright wall: the picture jumps along the rows and columns of its mirror only at true edges."""
    keep=SHAPES[:]; box=lambda x0,w,lo,hi:lambda a,b:(abs(a-x0)<w)&(b>lo)&(b<hi)
    SHAPES[:]=[(15,box(0,99,0,6),(.42,.33,.27)),(9,box(.4,.2,0,2),(.07,.07,.08)),(9,box(.4,.9,2,4),(.1,.09,.08))]
    try: got,want,ground,_=reflect(code)
    finally: SHAPES[:]=keep
    below=(ground&(abs(x)<.2))[1:]; return [int(((abs(np.diff(v@GREY,axis=0))>.04)&below).sum()) for v in (got,want)]


if __name__=='__main__':
    layer=runpy.run_path(str(ROOT/'next/pools/apply.py'))
    film=layer['variant'](ROOT/'upstream/gfx'); base=(ROOT/'upstream/gfx/ao_sh.h').read_text()
    lines,sky=faults(layer['code'](film,'FilmP')); before,sky0=faults(layer['code'](base,'WetP'))
    print('light lines along outlines: %d px, WetP %d px; sky lost: %d px, WetP %d px'%(lines,before,sky,sky0))
    assert before>20,'the scene no longer shows the fault'
    assert lines<=2 and sky<=sky0+60
    torn,clean=teeth(layer['code'](film,'FilmP')); print('jumps in the mirror of a dovecote: %d, exact mirror %d'%(torn,clean)); assert torn<700
