#!/usr/bin/env python3
"""Fallen plaster: the generated wall program is run on the CPU over synthetic walls.
test_plaster.py [GAME] also validates the variants of the owner's local programs."""
from pathlib import Path
import sys,tempfile
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'next/plaster')]
import next as layers
from baseline import DEFAULT,prepare
import importlib.util
import ps3


def gfx(folder):
    folder,_=prepare(folder,DEFAULT)
    for name in layers.LAYERS:
        s=importlib.util.spec_from_file_location('layer_'+name,ROOT/'next'/name/'apply.py'); m=importlib.util.module_from_spec(s); s.loader.exec_module(m); m.apply(folder)
    return folder


R=lambda n,mask=15:0x80000000|mask<<16|n                      # destination
def V(kind,n,sw=0xE4,mod=0):return (0x80000000|(kind&7)<<28|(kind>>3)<<11|mod<<24|sw<<16|n)
def source(extra=False):
    """Two layers as in the game: normals s0 s1, colours s2 s3, weight in texcoord1.x."""
    o=[0xFFFF0300]
    for usage,n,mask in ((0x5,0,3),(0xA,1,15),(0x10005,3,1),(0x20005,4,15),(0x30005,5,7),(0x40005,6,7),(0x50005,7,7)):
        o+=[0x0200001F,0x80000000|usage,0x90000000|mask<<16|n]
    for s in range(4): o+=[0x0200001F,0x90000000,0xA00F0800|s]
    o+=[0x03000042,R(1),V(1,0),0xA0E40800, 0x03000005,R(0,12),V(2,128,0x44),V(1,0,0x44), 0x03000042,R(2),V(0,0,0xEE),0xA0E40801]
    o+=[0x03000042,R(3),V(1,0),0xA0E40802, 0x03000042,R(4),V(0,0,0xEE),0xA0E40803, 0x03000002,R(5,7),V(2,12),V(1,4,0xE4,1)]
    if extra: o+=[0x03000042,R(6),V(0,0,0xEE),0xA0E40803]
    o+=[0x04000012,R(3),V(1,3,0),V(0,4),V(0,3), 0x04000012,R(1),V(1,3,0),V(0,2),V(0,1), 0x03000005,R(3,8),V(0,1,0),V(1,1,0), 0x03000008,R(3,8),V(0,1),V(2,52), 0x02000001,0x800F0800,V(0,3), 0xFFFF]
    return np.array(o,np.uint32).tobytes()


def flat(*c): return [np.array(c,np.float32).reshape(1,1,4)]
class Wall:
    def __init__(s,exe,raw):
        s.exe=exe; s.plain=ps3.variant(exe,raw,3); s.holes=ps3.variant(exe,raw,3|16)
        a,b,c=s.plain['walls']; p=s.holes['plaster']; g=np.random.default_rng(3); noise=lambda:ps3.box(g.random((64,64,4)))
        s.tex={0:noise(),1:noise(),2:noise(),3:noise(),a:flat(.42,.42,.42,.42),b:flat(.42,.42,.42,.42),c:flat(.5,.5,.5,.5),p[0]:flat(1,0,0,1),p[1]:noise(),p[2]:ps3.mask_mips(exe)}
        s.p=p
    def shade(s,code,P,cam,T=(1,0,0),N=(0,-1,0),weight=1,world=(1,0,0,0,0,1,0,0,0,0,1,0),low=0,box=(0,0,0,0),fade=1,tex={},ao=1):
        H,W=P.shape[:2]; f=lambda v:np.broadcast_to(np.asarray(v,np.float32),(H,W,4)); X=P@np.array(T); B=np.cross(T,N)*-1
        k={0:np.stack([X/3,-P[...,2]/3,0*X,0*X],2).astype(np.float32),1:f(ao),3:f(weight),4:np.concatenate([P,np.ones((H,W,1))],2).astype(np.float32),5:f((*T,0)),6:f((*B,0)),7:f((*N,0))}
        n=ps3.numbers(s.exe,world,low,(1,1,1),box); m=.04
        c={12:(*cam,0),52:(*(np.array(N)*.77+np.array(T)*.4+(0,0,.5)),0),128:(1,)*4,129:(4,)*4,130:(0,)*4,220:(m/18,-m/18,1/18,0),221:(.42,22,.5,1),222:(1,1,1,1),223:(0,1,8.8,8.8),219:(1.8,.1,7,.5),218:(7,3.4,-.45,0),217:(.4,.4,9.9,-.36),
           206:(*n[0][:3],n[0][3]*fade),207:n[1],210:n[2],211:n[3],199:n[4]}
        return ps3.run(s.__dict__[code]['code'],(H,W),k,c,{**s.tex,**tex})
    def mask(s,place=(0,0),width=20,height=9,angle=0,step=.1,**k):
        """Brick share over a wall seen square on, from the building's own corner."""
        X,Z=np.meshgrid(np.arange(0,width,step)+step/2,np.arange(height,0,-step)-step/2); c,q=np.cos(angle),np.sin(angle); T=np.array((c,q,0)); N=np.array((q,-c,0))
        P=X[...,None]*T+np.array((*place,0))+Z[...,None]*(0,0,1); cam=np.array((*place,0))+T*width/2+N*22+(0,0,height/2)
        im=s.shade('holes',P,cam,T,N,world=(c,-q,0,place[0],q,c,0,place[1],0,0,1,0),tex={3:flat(0,1,0,1),s.p[0]:flat(1,0,0,1)},**k)
        return im[...,0]>im[...,1]


def main():
    with tempfile.TemporaryDirectory() as t:
        t=Path(t); g=gfx(t/'gfx'); exe=t/'ps3'; ps3.build(g,exe); w=Wall(exe,source())
        assert w.plain['lay']==4 and w.plain['code'] and w.holes['code'], (w.plain,w.holes)
        a,b=ps3.count(w.plain['code']),ps3.count(w.holes['code']); added=(b[0]-a[0],b[1]-a[1]); print('added instructions %d, samples %d'%added); assert added[0]<=96 and added[1]<=6
        # Any second use of the plaster map, or an unknown program, keeps the ordinary wall.
        assert not ps3.variant(exe,source(True),3|16)['code'] and ps3.variant(exe,source(True),3)['code']
        assert ps3.numbers(exe,(0,)*12,0,(1,1,1)) is None and ps3.numbers(exe,(float('nan'),)+(0,)*11,0,(1,1,1)) is None
        X,Z=np.meshgrid(np.arange(0,8,.05),np.arange(6,0,-.05)); P=np.stack([X,0*X,Z],2); near=(4,-9,2)
        def same(**k):
            q=dict(cam=near); q.update(k); p=q.pop('P',P); return np.array_equal(w.shade('plain',p,**q),w.shade('holes',p,**q))
        assert not same()
        assert same(fade=0) and same(cam=(4,-61,2)) and same(weight=0)
        assert same(P=np.stack([X,Z,0*X],2),N=(0,0,1),cam=(4,2,5))
        r=np.random.default_rng(5); places=r.uniform(-400,400,(48,2)); m=[w.mask(p) for p in places]; share=np.array([q.mean() for q in m])
        base=np.mean([q[-15:].mean() for q in m]); mid=np.mean([q[20:60].mean() for q in m])
        print('area mean %.3f, houses under 3%%: %.2f, largest %.3f, base %.3f, middle %.3f'%(share.mean(),(share<.03).mean(),share.max(),base,mid))
        assert .10<=share.mean()<=.20 and .1<(share<.03).mean()<.45 and share.max()<.40 and base>1.5*mid
        assert w.mask(places[0],ao=.3).mean()>w.mask(places[0]).mean()
        x=np.mean([w.mask(p,box=(0,20,-9,9)) for p in places[:24]],0).mean(0)-np.mean(m[:24],0).mean(0); print('corner bonus %.3f, middle %.3f'%(x[:10].mean(),x[30:170].mean())); assert x[:10].mean()>.04 and x[-10:].mean()>.04 and not x[30:170].any()
        # Belongs to the house: turning it moves nothing. Known small loss: edge pixels.
        i=int(np.argmax(share)); assert (w.mask(places[i],angle=.65)!=m[i]).mean()<.02
        # No repeat with the wall map (3 m) or with the noise (17 m, 1.9 m).
        q=w.mask(places[i],width=40)[:60].astype(float); q-=q.mean()
        for shift in (3,17,1.9):
            n=round(shift*10); c=(q[:,n:]*q[:,:-n]).mean()/q.var(); print('repeat at %4.1f m: %.2f'%(shift,c)); assert c<.45
        # Share fades smoothly with distance.
        u=np.concatenate([[abs(w.shade('holes',P,(4,-d,2))-w.shade('plain',P,(4,-d,2))).mean()] for d in np.arange(30,64,2)]); assert u[-1]==0 and np.abs(np.diff(u)).max()<.16*u[0]
        if len(sys.argv)>1:
            for k in ('546f0258','90aab900','2b7b58ba','658bcd4e','7bccb436'):
                raw=(Path(sys.argv[1])/'gfx_sh'/(k+'.ps')).read_bytes(); lay=ps3.variant(exe,raw,3)['lay']
                for h in (1|8,3|8)+((2|16,3|16) if lay==4 else ()):
                    v=ps3.variant(exe,raw,h); assert v['code'],(k,h)
                    for part in ('code','shadow'):
                        e=v[part] and ps3.valid(v[part],t); assert not e,(k,h,part,e)
                    assert bool(v['shadow'])==bool(ps3.variant(exe,raw,h&3)['shadow'])
                print(k,'valid')
    print('plaster ok')

if __name__=='__main__': main()
