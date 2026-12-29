#!/usr/bin/env python3
"""CPU picture of plastered walls through the generated 546f0258 program.
view.py --gfx PREPARED/gfx --game GAME --out picture.png [--maps DIR]
The wall, its light and occlusion are synthetic, the program and maps are real. Output stays with the owner."""
import argparse,importlib.util,re,sys,tempfile
from pathlib import Path
import numpy as np
from PIL import Image
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import ps3
spec=importlib.util.spec_from_file_location('redraw',HERE.parents[1]/'tools/redraw/redraw.py')
redraw=importlib.util.module_from_spec(spec); spec.loader.exec_module(redraw)


class Scene:
    def __init__(s,gfx,game,maps,exe,plaster='570fea68',normal='f7b6c587',tint=(1.55,1.24,.86),on=True,stone=False):
        ps3.build(gfx,exe); s.exe=exe; s.tint=tint; s.box=(-6,12,0,.1)
        s.v=ps3.variant(exe,(game/'gfx_sh/546f0258.ps').read_bytes(),3|(24 if stone else 16 if on else 0))
        def tex(k):
            for d in (*maps,game/'gfx_r01',game/'gfx_hd'):
                if (d/(k+'.tex')).exists():
                    a,_=redraw.read(d/(k+'.tex')); a=a.astype(np.float32)/255
                    return ps3.box(np.repeat(a[...,None],4,2) if a.ndim==2 else a)
            raise FileNotFoundError(k)
        first,under=('8cf6cf8c','f56101c5') if stone else ('0b0e13b5','f24cd70c')      # stone: weight 0 shows the first layer alone
        w=(gfx/'wall_keys.h').read_text()
        depth=[min(.07,int(re.search(r'0x%s, (\d+)'%k,w).group(1))*1.8e-4) for k in (first,plaster)]
        a,b,c=s.v['walls']; p=s.v['plaster']; one=lambda uv:np.ones(uv.shape,np.float32)
        s.tex={0:tex(under),1:tex(normal),2:tex(first),3:tex(plaster),a:tex('w_'+first),b:tex('w_'+plaster),c:tex('grit'),
               6:[np.full((1,1,4),.5,np.float32)],12:lambda uv:0*one(uv),14:one,15:one}
        if on: s.tex.update({p[0]:s.tex[2],p[1]:s.tex[0],p[2]:ps3.mask_mips(exe),p[3]:[np.zeros((1,1,4),np.float32)]})
        m=max(depth)
        s.c={220:(m/18,-m/18,1/18,0),221:(.42,22,.5,1),222:(1,1,depth[0]/m,depth[1]/m),223:(0,1,8.8,8.8),218:(7,3.4,-.45,.85),219:(1.8,.1,7,.5),217:(.4*m/depth[0],.4*m/depth[1],9.9,-.36)}
        s.c.update({16:(.7,.75,.8,0),17:(0,.005,0,0),53:(1.25,1.12,.92,0),74:(0,1,0,0),86:(1,1,1,1),89:(0,1,0,0),128:(1,1,1,1),129:(4,)*4,130:(0,)*4,131:(1,)*4,132:(*tint,1)})
        for i in (64,65,77,78,79,80,81,82,83,84,85,87,88,115): s.c[i]=(0,)*4
        for i,q in zip(range(24,30),(.30,.30,.30,.30,.42,.22)): s.c[i]=(q*.95,q,q*1.08,1)

    def shot(s,cam,look,shape,world=None,low=0,fov=50,sun=(-.55,-.62,.56),weight=None,ao=True):
        H,W=shape; cam=np.array(cam,float); f=np.array(look,float)-cam; f/=np.linalg.norm(f); r=np.cross(f,(0,0,1)); r/=np.linalg.norm(r); u=np.cross(r,f)
        t=np.tan(np.radians(fov/2)); y,x=np.mgrid[0:H,0:W]; x=(x+.5-W/2)/(H/2)*t; y=-(y+.5-H/2)/(H/2)*t
        d=f+x[...,None]*r+y[...,None]*u; k=-cam[1]/d[...,1]; hit=(k>0)&(k<400); k=np.where(hit,k,1); P=cam+d*k[...,None]
        return s.shade(P,cam,(1,0,0),(0,-1,0),world,low,sun,weight,ao),P,hit

    def shade(s,P,cam,T,N,world=None,low=0,sun=(-.55,-.62,.56),weight=None,ao=True):
        H,W=P.shape[:2]; full=lambda v:np.broadcast_to(np.asarray(v,np.float32),(H,W,4)); X=(P*np.array(T)).sum(-1); Z=P[...,2]
        occ=np.clip(.62+.30*Z,0,1)*np.clip(.70+.5*np.abs(X-np.round(X/12)*12),0,1) if ao else np.ones((H,W))
        v1=np.stack([occ]+[np.ones((H,W))]*3,2); wt=np.ones((H,W)) if weight is None else weight(X,Z)
        i={0:np.stack([X/3,-Z/3,0*X,0*X],2),1:v1,2:full((.5,.5,.5,1)),3:np.stack([wt]*4,2),4:np.concatenate([P,np.ones((H,W,1))],2),5:full((*T,0)),6:full((0,0,1,0)),7:full((*N,0)),8:full((0,)*4),'vPos':full((0,)*4)}
        c=dict(s.c); q=np.array(sun)/np.linalg.norm(sun); c[12]=(*cam,0); c[52]=(*q,0)
        n=ps3.numbers(s.exe,world if world is not None else (1,0,0,0,0,1,0,0,0,0,1,0),low,s.tint,s.box,9)
        s.n=n; c.update({206:n[0],207:n[1],210:n[2],211:n[3],199:n[4],197:n[5]})
        return ps3.run(s.v['code'],(H,W),{k:v.astype(np.float32) for k,v in i.items()},c,s.tex,(15,))


def main():
    p=argparse.ArgumentParser(); [p.add_argument('--'+n,type=Path,required=n!='maps',action='append' if n=='maps' else None) for n in ('gfx','game','out','maps')]
    a=p.parse_args()
    with tempfile.TemporaryDirectory() as t:
        rows=[]; HOLD=((-1.5,.7,2.3,2.45),(5,7,1.9,2.05),(-6,12,5.6,5.8))      # x0 x1 z0 z1 beside the house origin
        for x0,stone in ((40,False),(40,True)):
            s=Scene(a.gfx,a.game,a.maps or [],Path(t)/'x',stone=stone); row=[]
            s.tex[s.v['plaster'][3]]=ps3.holds(s.exe,(-6,0,0,12,.1,9),[q for x,X,z,Z in HOLD for q in ([(x,-.1,z),(X,-.1,z),(X,-.1,Z)],[(x,-.1,z),(X,-.1,Z),(x,-.1,Z)])])
            for d in (3,10,25):
                im,P,hit=s.shot((x0-.45*d,-.9*d,1.7),(x0,0,1.5+.10*d),(512,768),(1,0,0,x0,0,1,0,0,0,0,1,0),weight=(lambda X,Z:0*X) if stone else None)
                on=hit&(P[...,0]>x0-6)&(P[...,0]<x0+12)&(P[...,2]>0)&(P[...,2]<9)      # the wall ends, sky and ground are plain
                for x,X,z,Z in HOLD: im[(P[...,0]>x0+x)&(P[...,0]<x0+X)&(P[...,2]>z)&(P[...,2]<Z),:3]=(.74,.70,.62)
                row.append(np.where(on[...,None],np.clip(im[...,:3],0,1),np.where((P[...,2]>0)|~hit,.72,.38)[...,None]))
            rows.append(np.concatenate(row,1))
        Image.fromarray((np.concatenate(rows)*255+.5).astype(np.uint8)).save(a.out)

if __name__=='__main__': main()
