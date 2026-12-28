#!/usr/bin/env python3
"""make.py --holds T/holds --out holds.bin [--maps DIR]... [--mesh ID]: edge strips for the holds layer, from the owner's own game archive.
DIR holds the maps that will be installed: the brightness of hold and wall decides what helps each edge.
The result is game data: it goes to gfx_r01 on the owner's machine, never to Git."""
import argparse,struct,sys
from pathlib import Path
import numpy as np
VERSION=3                               # also in holds_d9.h and tools/redraw/bundle.py
MUL=0x01000193
STEP=3.81481368e-6                      # c4.x of the game's vertex program
LIGHT,DARK=.030,.10                     # height of the worn edge, reach of the shade, metres
GROOVE=.038                             # the shade on the ledge itself starts here

def words(b):
    """Position words of a mesh resource exactly as the vertex buffer holds them."""
    st=b[0x2e]; n,=struct.unpack_from('<I',b,0x2f); q=0x33+32*n; g,=struct.unpack_from('<I',b,q); q+=4+32*g; size,=struct.unpack_from('<I',b,q)
    return np.frombuffer(b,'u1',size,q+4).reshape(-1,st)[:,:8].copy().view('<u4')
def key(w,faces):
    """h=h*MUL+word over both position words of every index, in draw order."""
    x=w[faces.reshape(-1)].reshape(-1).astype(np.uint64); p=np.empty(len(x),np.uint64); p[-1]=1
    k=1
    for i in range(len(x)-2,-1,-1): k=k*MUL&0xffffffff; p[i]=k
    return int((x*p&0xffffffff).sum()&np.uint64(0xffffffff))

LIP,UNDER,FRONT,PALE=1,2,4,8
def choose(e,above,below,front,out):
    """What helps the edge e: LIP lighter edge, UNDER shade on the wall below, FRONT shade or PALE light on the ledge's front below its lip.
    Brightness of the maps alone. The light is unknown, except that a ledge can only darken the wall under it, so an edge which is
    darker than the wall in the maps may still be the lighter one in the sun: it is never darkened, nor lightened.
    UNDER, FRONT and PALE leave the lip itself alone, so no other border of it loses contrast."""
    if e is None: return 0
    e+=.005; how=0; sure=1.5 if out<.05 else 1.25      # a shallow moulding casts no shadow: its bevel decides, which the maps do not show
    if below:
        y=e/(below+.005); x=e/(above+.005) if above else 0
        if y>(1.25 if out<.05 else 1.02): how=UNDER
        if y>sure and (x>sure or x*y>2*sure): return LIP|UNDER      # the upper border may lose only beside a much stronger lower one
    if front and out>=.025: how|=FRONT if front+.005<e*1.25 else PALE if front+.005>e*1.6 else 0
    return how
def strips(H,h,tri,owner,how):
    """[(submesh, 4 corners, 4 v)] of one ledge. v 0..1 lightens with the peak at .4, 2..3 shades, strongest at 2."""
    A,B,n=h['a'],h['b'],h['n']; up=np.array([0,0,1.]); out=[]; L=h['len']; m=max(1,int(np.ceil(L/1.2)))
    lo,hi=np.minimum(A,B)-1,np.maximum(A,B)+1; k=((tri.max(1)>=lo)&(tri.min(1)<=hi)).all(1); near=tri[k]; own=owner[k]
    def hit(P,d,reach):
        r,j=H.ray(np.asarray(P,'f4'),np.broadcast_to(np.asarray(d,'f4'),np.shape(P)),near,reach); return r,j
    for i in range(m):
        a,b=A+(B-A)*(i/m),A+(B-A)*((i+1)/m); s=a+(b-a)*np.array([.15,.5,.85])[:,None]
        def level(z):                   # front surface z below the edge, as distance out from the edge plane
            d,j=hit(s-up*z+n*.25,-n,1.); return (None,None) if (j<0).any() or np.ptp(d)>.015 else (.25-float(np.median(d)),int(own[j[1]]))
        f0,k0=level(.006); f1,k1=level(LIGHT)
        if f0 is None or f1 is None or k0!=k1 or f0-f1>.04 or abs(f0)>.03: continue
        q=lambda o0,z0,o1,z1:np.array([a+n*o0-up*z0,b+n*o0-up*z0,b+n*o1-up*z1,a+n*o1-up*z1])
        if how&LIP: out+=[(k0,q(-.018,-.004,f0+.004,-.004),(0,0,.4,.4)),(k0,q(f0+.004,-.004,f1+.004,LIGHT),(.4,.4,1,1))]
        front=min(h['front'],.3); lip=min(GROOVE,front/2)
        for bit,z,y,v in ((UNDER,front+.012,DARK,(2,3)),(FRONT,lip,min(DARK,front-lip),(2,3)),(PALE,lip,min(DARK,front-lip),(.4,1))):
            if not how&bit or y<.028: continue
            g0,m0=level(z); g1,m1=level(z+y-.004)
            if g0 is not None and g1 is not None and m0==m1 and abs(g0-g1)<.03 and (bit!=UNDER or f0-g0>.015): out.append((m0,q(g0+.004,z,g1+.004,z+y),(v[0],v[0],v[1],v[1])))
    return out

def write(out,E,V):
    """E: (hash, triangles) -> (vertices, first point, quads, edges, low corner, high corner). V: the points as bytes. Read by hoLoad and tools/redraw/bundle.py."""
    with open(out,'wb') as f:
        f.write(struct.pack('<4s3I',b'ACBH',VERSION,len(E),sum(4*e[2] for e in E.values())))
        for (h,n),(vertices,first,quads,edges,lo,hi) in sorted(E.items()): f.write(struct.pack('<6I6f',h,n,vertices,first,quads,edges,*lo,*hi))
        f.write(b''.join(V))

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('--holds',type=Path,required=True); p.add_argument('--out',type=Path,required=True); p.add_argument('--mesh',type=int); p.add_argument('--maps',type=Path,action='append',default=[])
    a=p.parse_args(); sys.path.insert(0,str(a.holds)); import holds as H, extract, collections
    from tone import Maps,Skin
    maps=Maps(*a.maps); tally=collections.Counter()
    H.holds(0); E={}; V=[]; nv=0; used=0; clash=0; small=0
    for i in ([a.mesh] if a.mesh else list(H._by)):
        try: name,tri,ks=H.mesh(i)
        except (ValueError,struct.error,IndexError,KeyError): continue
        if not any(x in name for x in ('LOD0','LOD1')): continue
        hs=[h for h in H.holds(i,tri,ks) if h['kind']=='ledge' and .02<=h['out']<=.6 and h['len']>=.15]
        if not hs: continue
        b=H._mesh[0][extract.MESH][i][1]; m=extract.mesh(b); own=np.zeros(len(m['faces']),int)
        for j,q in enumerate(m['sub']): own[q[2]:q[2]+q[3]]=j
        by={}; skin=Skin(i)
        for e,h in enumerate(hs):
            q=skin.near(h); front=min(h['front'],.3); look=lambda *z:skin.luma([np.concatenate(x) for x in zip(*(skin.look(h,y,q) for y in z))],maps)[0]
            c=choose(look(.008,.016,.024),look(-.08,-.2),look(front+.04,front+.08),look(.045,.06,.08) if front>.08 else look(front*.7,front*.9) if front>.05 else None,h['out']); tally[c]+=1
            for j,p,v in (strips(H,h,tri,own,c) if c else ()): by.setdefault(j,[]).append((p,v,e))
        w=words(b)
        for j,l in by.items():
            q=m['sub'][j]; f=m['faces'][q[2]:q[2]+q[3]]; k=(key(w,f),len(f))
            if len(f)<8: small+=len({e for _,_,e in l}); continue      # the game draws quads all the time, each would be looked at
            if k in E: clash+=1; continue
            P=np.concatenate([c for c,_,_ in l]); r=float(np.abs(P).max()); s=int(np.ceil(r/(32000*STEP)))
            if s>32000: continue
            o=np.zeros(len(P),dtype=[('p','<i2',4),('uv','<i2',2)]); o['p'][:,:3]=np.round(P/(s*STEP)); o['p'][:,3]=s
            along=np.concatenate([[0,x,x,0] for x in (float(np.linalg.norm(c[1]-c[0])) for c,_,_ in l)]); vv=np.concatenate([v for _,v,_ in l])
            seed=np.repeat(np.abs(P[::4].sum(1)*7.31)%9,4); o['uv'][:,0]=np.round((along+seed)*32767/16); o['uv'][:,1]=np.round(vv*32767/16)
            E[k]=(int(q[1]),nv,len(l),len({e for _,_,e in l}),P.min(0),P.max(0)); V.append(o.tobytes()); nv+=len(P)
        used+=1
    write(a.out,E,V)
    print('meshes %d, submeshes %d, quads %d, same submesh again %d, bytes %d'%(used,len(E),sum(e[2] for e in E.values()),clash,a.out.stat().st_size))
    print('edges: '+', '.join('%s %d'%(n,sum(c for k,c in tally.items() if k&b)) for n,b in (('lighter lip',LIP),('shade below',UNDER),('shade on the front',FRONT),('light on the front',PALE)))+', left alone %d, in tiny submeshes %d'%(tally[0],small))
if __name__=='__main__': main()
