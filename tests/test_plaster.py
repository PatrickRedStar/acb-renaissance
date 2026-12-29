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
        s.exe=exe; s.plain=ps3.variant(exe,raw,3); s.holes=ps3.variant(exe,raw,3|16); s.stone=ps3.variant(exe,raw,3|24)
        a,b,c=s.plain['walls']; p=s.holes['plaster']; g=np.random.default_rng(3); noise=lambda:ps3.box(g.random((64,64,4)))
        s.tex={0:noise(),1:noise(),2:noise(),3:noise(),a:flat(.42,.42,.42,.42),b:flat(.42,.42,.42,.42),c:flat(.5,.5,.5,.5),p[0]:flat(1,0,0,1),p[1]:noise(),p[2]:ps3.mask_mips(exe),p[3]:flat(0,0,0,0)}; q=s.stone['plaster']; s.stex={**{k:v for k,v in s.tex.items() if k not in p},q[2]:s.tex[p[2]],q[3]:flat(0,0,0,0)}
        s.p=p
    def shade(s,code,P,cam,T=(1,0,0),N=(0,-1,0),weight=1,world=(1,0,0,0,0,1,0,0,0,0,1,0),low=0,high=9,box=(0,0,0,0),fade=1,tex={},ao=1,relief=0):
        H,W=P.shape[:2]; f=lambda v:np.broadcast_to(np.asarray(v,np.float32),(H,W,4)); X=P@np.array(T); B=np.cross(T,N)*-1
        k={0:np.stack([X/3,-P[...,2]/3,0*X,0*X],2).astype(np.float32),1:f(ao),3:f(weight),4:np.concatenate([P,np.ones((H,W,1))],2).astype(np.float32),5:f((*T,0)),6:f((*B,0)),7:f((*N,0))}
        n=ps3.numbers(s.exe,world,low,(1,1,1),box,high); m=.04
        c={12:(*cam,0),52:(*(np.array(N)*.77+np.array(T)*.4+(0,0,.5)),0),128:(1,)*4,129:(4,)*4,130:(0,)*4,220:(m/18*(1-.8*relief),-m/18*(1-.8*relief),1/18,0),221:(.42,22,.5,1),222:(1,1,1,1),223:(0,1,8.8,8.8),219:(1.8,.1,7,.5),218:(7,3.4,-.45,0),217:(.4,.4,9.9,-.36),
           206:(*n[0][:3],n[0][3]*fade),207:n[1],210:n[2],211:n[3],199:n[4],197:n[5]}
        return ps3.run(s.__dict__[code]['code'],(H,W),k,c,{**(s.stex if code=='stone' else s.tex),**tex})
    def mask(s,place=(0,0),width=20,height=9,angle=0,step=.1,tex={},**k):
        """Brick share over a wall seen square on, from the building's own corner."""
        X,Z=np.meshgrid(np.arange(0,width,step)+step/2,np.arange(height,0,-step)-step/2); c,q=np.cos(angle),np.sin(angle); T=np.array((c,q,0)); N=np.array((q,-c,0))
        P=X[...,None]*T+np.array((*place,0))+Z[...,None]*(0,0,1); cam=np.array((*place,0))+T*width/2+N*22+(0,0,height/2)
        im=s.shade('holes',P,cam,T,N,world=(c,-q,0,place[0],q,c,0,place[1],0,0,1,0),tex={3:flat(0,1,0,1),s.p[0]:flat(1,0,0,1),**tex},**k)
        return im[...,0]>im[...,1]


def main():
    with tempfile.TemporaryDirectory() as t:
        t=Path(t); g=gfx(t/'gfx'); exe=t/'ps3'; ps3.build(g,exe); w=Wall(exe,source())
        assert w.plain['lay']==4 and w.plain['code'] and w.holes['code'], (w.plain,w.holes)
        a,b=ps3.count(w.plain['code']),ps3.count(w.holes['code']); added=(b[0]-a[0],b[1]-a[1]); print('added instructions %d, samples %d'%added); assert added[0]<=128 and added[1]<=8
        # Any second use of the plaster map, or an unknown program, keeps the ordinary wall.
        assert not ps3.variant(exe,source(True),3|16)['code'] and ps3.variant(exe,source(True),3)['code']
        assert ps3.numbers(exe,(0,)*12,0,(1,1,1)) is None and ps3.numbers(exe,(float('nan'),)+(0,)*11,0,(1,1,1)) is None
        X,Z=np.meshgrid(np.arange(0,8,.05),np.arange(6,0,-.05)); P=np.stack([X,0*X,Z],2); near=(4,-9,2)
        def same(**k):
            q=dict(cam=near); q.update(k); p=q.pop('P',P); return np.array_equal(w.shade('plain',p,**q),w.shade('holes',p,**q))
        assert not same()
        assert same(fade=0) and same(weight=0)
        assert same(P=np.stack([X,Z,0*X],2),N=(0,0,1),cam=(4,2,5))
        # Beyond the holes only the tone of the plaster stays: a few per cent, not tied to the wall map.
        X2,Z2=np.meshgrid(np.arange(0,40,.1),np.arange(9,0,-.1)); far=np.stack([X2,0*X2,Z2],2); q=dict(cam=(20,-90,4),tex={3:flat(.5,.5,.5,1)}); a=w.shade('holes',far,**q)[...,:3]/w.shade('plain',far,**q)[...,:3]
        l=a.mean(2)-a.mean(); hue=a[...,0]/a[...,2]; print('tone %.3f..%.3f, deviation %.3f, red to blue %.3f..%.3f'%(a.mean(2).min(),a.mean(2).max(),l.std(),hue.min(),hue.max()))
        assert abs(a.mean()-1)<.03 and .015<l.std()<.05 and np.abs(a-1).max()<.16 and (l[:,30:]*l[:,:-30]).mean()<.3*l.var()
        r=np.random.default_rng(5); places=r.uniform(-400,400,(48,2)); m=[w.mask(p) for p in places]; share=np.array([q.mean() for q in m])
        base=np.mean([q[-15:].mean() for q in m]); mid=np.mean([q[20:60].mean() for q in m])
        print('area mean %.3f, houses under 3%%: %.2f, largest %.3f, base %.3f, middle %.3f'%(share.mean(),(share<.03).mean(),share.max(),base,mid))
        assert .10<=share.mean()<=.22 and .1<(share<.03).mean()<.45 and share.max()<.45 and base>1.35*mid
        assert w.mask(places[0],ao=.3).mean()>w.mask(places[0]).mean()
        wet=np.where(share>=.03)[0][:24]; x=np.mean([w.mask(places[i],box=(0,20,-9,9)) for i in wet],0).mean(0)-np.mean([m[i] for i in wet],0).mean(0); print('corner bonus %.3f, middle %.3f'%(x[:10].mean(),x[30:170].mean())); assert x[:10].mean()>.04 and x[-10:].mean()>.04 and not x[30:170].any()
        # A frame and a ledge on the wall: whole, evenly toned plaster within 9 cm, more loss below, all else as before.
        def bar(x0,x1,z0,z1,y=-.2): return [[(x0,y,z0),(x1,y,z0),(x1,y,z1)],[(x0,y,z0),(x1,y,z1),(x0,y,z1)]]
        size=(0,20,0,6); held=ps3.holds(exe,(0,0,0,20,6,9),bar(4,5.2,3,5)+bar(9,19,6,6.15)); q=dict(box=size); c=(np.arange(200)+.5)*.1; z=9-(np.arange(90)+.5)*.1
        d=np.minimum.reduce([np.hypot(np.maximum(np.maximum(x0-c,c-x1),0)[None],np.maximum(np.maximum(z0-z,z-z1),0)[:,None]) for x0,x1,z0,z1 in ((4,5.2,3,5),(9,19,6,6.15))])
        a=np.array([w.mask(p,**q) for p in places[:24]]); b=np.array([w.mask(p,tex={w.p[3]:held},**q) for p in places[:24]])
        under=(np.abs(c-14)<4.5)[None]&(np.abs(z-4.7)<.5)[:,None]; print('brick within 9 cm of a hold: %d, before %d. below %.3f, before %.3f'%(b[:,d<.09].sum(),a[:,d<.09].sum(),b[:,under].mean(),a[:,under].mean()))
        # The upper edge of the holes below the ledge must wander, not run along it.
        top=np.array([[z[np.argmax(q[:,i]&(z<6))] for i in np.where((c>9.6)&(c<18.4))[0] if (q[:,i]&(z<6)).any()] for q in b],dtype=object); top=np.concatenate([np.array(t_,float) for t_ in top if len(t_)]); near=top[top>4.6]; print('upper edge of holes below the ledge: spread %.2f m'%near.std()); assert near.std()>.10
        assert a[:,d<.09].any() and not b[:,d<.09].any() and b[:,(d>.35)&(d<.6)].mean()>.6*a[:,(d>.35)&(d<.6)].mean() and b[:,under].mean()>a[:,under].mean()+.05 and (a==b)[:,:,(c>6.4)&(c<7.8)].all()
        g=np.stack(np.meshgrid(c,z),2); g=np.stack([g[...,0],0*g[...,0],g[...,1]],2); q=dict(cam=(10,-22,4.5),box=size); same_tone=np.array_equal(w.shade('holes',g,tex={w.p[3]:held},**q)[d<.09],w.shade('plain',g,**q)[d<.09]); assert same_tone
        assert not (ps3.holds(exe,(0,0,0,20,6,9),bar(4,5.2,3,5))[0][:,:128,:3]>0).any() and (ps3.holds(exe,(0,0,0,20,6,9),[[(0,0,4),(20,0,4),(20,.3,4)]],1)[0][...,0]>.9).any()      # one side only, own ledge tops count
        # A front crowded with windows still loses plaster on every house: one of this size is never clean, away from the frames.
        tris=sum((bar(x,x+1.2,z,z+1.8) for x in (1.5,5.5,9.5,13.5,17.3) for z in (1,5)),[]); d2=np.minimum.reduce([np.hypot(np.maximum(np.maximum(x-c,c-x-1.2),0)[None],np.maximum(np.maximum(z0-z,z-z0-1.8),0)[:,None]) for x in (1.5,5.5,9.5,13.5,17.3) for z0 in (1,5)])
        crowd=np.array([w.mask(p,tex={w.p[3]:ps3.holds(exe,(0,0,0,20,6,9),tris+bar(0,20,0,9,0),[0]*len(tris)+[1,1],p)},box=size) for p in places[:24]]); part=crowd.mean((1,2)); print('front with ten windows: brick %.3f, least %.3f'%(part.mean(),part.min()))
        assert not crowd[:,d2<.09].any() and part.min()>.06
        # The game's 6 x 11 metre houses: three of thirteen stayed whole. The size decides now, wherever such a house stands.
        front=[w.mask(p,width=6,height=11,high=11,box=(0,6,0,6),tex={w.p[3]:ps3.holds(exe,(0,0,0,6,6,11),bar(0,6,0,11,0),[1,1],p)}).mean() for p in places[:24]]; print('6 x 11 m fronts: brick %.3f, least %.3f'%(np.mean(front),min(front))); assert min(front)>.06
        # Dirt under a ledge: none in the first 9 cm, uneven threads below, gone after two metres. The ledge stands out no less, from near and far.
        a,b=ps3.count(w.plain['code']),ps3.count(w.stone['code']); print('stone walls: added instructions %d, samples %d'%(b[0]-a[0],b[1]-a[1])); assert b[0]-a[0]<=40 and b[1]-a[1]==2
        g=np.stack(np.meshgrid(np.arange(9,19,.05),np.arange(7,2.5,-.05)),2); g=np.stack([g[...,0],0*g[...,0],g[...,1]],2); z=g[:,0,2]; map_=ps3.holds(exe,(0,0,0,20,6,9),bar(9,19,6,6.15)); q=dict(cam=(14,-12,4),box=size); luma=np.array((.299,.587,.114),np.float32)
        assert np.array_equal(w.shade('stone',g,**q)[...,:3],w.shade('plain',g,**q)[...,:3])
        dry=[np.stack([map_[0][...,0],map_[0][...,1],0*map_[0][...,2],map_[0][...,3]],2)]
        for code in ('stone','holes'):
            p=(w.stone if code=='stone' else w.holes)['plaster'][3]; u,v=(w.shade(code,g,tex={p:t},**q)[...,:3] for t in (map_,dry)); r=np.where(v.min(2,keepdims=True)>1e-4,u/np.maximum(v,1e-4),1); l=r@luma/luma.sum()      # the brick of this test is partly black
            body=l[(z<5.6)&(z>5.0)]; print('%s streaks: first 9 cm %.3f, 0.4 to 1 m %.3f, spread across %.3f, darkest %.2f, after 2 m %.3f'%(code,l[(z>5.91)&(z<6)].min(),body.mean(),body.mean(0).std(),l.min(),l[z<3.9].min()))
            assert l[(z>5.91)].min()>.999 and .80<body.mean()<.95 and body.mean(0).std()>.03 and l.min()>.6 and l[z<3.9].min()>.999 and (r[...,0]>=r[...,2]-1e-6).all()
            for far in (3,10,25):      # rows as high as a pixel at 1440 lines and 45 degrees
                step=far*.828/1440; rows=6-step*(np.arange(max(8,int(.3/step)//2*2))+.5); wall=lambda t:float((w.shade(code,np.stack([np.broadcast_to(np.arange(10,18,.1),(len(rows),80)),np.zeros((len(rows),80)),np.repeat(rows[:,None],80,1)],2),cam=(14,-far,1.7),box=size,tex={p:t})[...,:3]@luma)[rows>5.91].mean())
                u,v=wall(dry),wall(map_); print('  %2d m: wall next to the ledge %.4f before, %.4f after'%(far,u,v)); assert abs(u-v)<.002*u
        # The same wall drawn as a stone relief mesh: 35 mm of blocks, parallax handed over as in swSubmit. Same holes.
        ro=np.stack([g[...,0],-.035*((np.floor(g[...,0]/.5)+np.floor(g[...,2]/.3))%2),g[...,2]],2); q=dict(cam=(10,-12,4.5),box=size,tex={3:flat(0,1,0,1),w.p[0]:flat(1,0,0,1)}); u=w.shade('holes',g,**q); v=w.shade('holes',ro,relief=1,**q)
        moved=((u[...,0]>u[...,1])!=(v[...,0]>v[...,1])).mean(); print('holes changed by the relief mesh: %.4f of the wall, brick %.3f'%(moved,(v[...,0]>v[...,1]).mean())); assert moved<.02 and (v[...,0]>v[...,1]).mean()>.03
        # Belongs to the house: turning it moves nothing. Known small loss: edge pixels.
        i=int(np.argmax(share)); assert (w.mask(places[i],angle=.65)!=m[i]).mean()<.02
        # No repeat with the wall map (3 m) or with the noise (17 m, 1.9 m).
        q=w.mask(places[i],width=40)[:60].astype(float); q-=q.mean()
        for shift in (3,17,1.9):
            n=round(shift*10); c=(q[:,n:]*q[:,:-n]).mean()/q.var(); print('repeat at %4.1f m: %.2f'%(shift,c)); assert c<.45
        # Share fades smoothly with distance.
        red={2:flat(0,1,0,1),3:flat(0,1,0,1),w.p[0]:flat(1,0,0,1)}; u=np.concatenate([[(w.shade('holes',P,(4,-d,2),tex=red)[...,0]).mean()] for d in np.arange(30,64,2)]); assert u[-1]==0 and np.abs(np.diff(u)).max()<.16*u[0]
        if len(sys.argv)>1:
            for k in ('546f0258','90aab900','2b7b58ba','658bcd4e','7bccb436'):
                raw=(Path(sys.argv[1])/'gfx_sh'/(k+'.ps')).read_bytes(); lay=ps3.variant(exe,raw,3)['lay']
                for h in (1|8,3|8)+((2|16,3|16) if lay==4 else ())+(1|24,3|24):
                    v=ps3.variant(exe,raw,h); assert v['code'],(k,h)
                    for part in ('code','shadow'):
                        e=v[part] and ps3.valid(v[part],t); assert not e,(k,h,part,e)
                    assert bool(v['shadow'])==bool(ps3.variant(exe,raw,h&3)['shadow'])
                print(k,'valid')
    print('plaster ok')

if __name__=='__main__': main()
