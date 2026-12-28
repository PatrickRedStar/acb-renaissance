#!/usr/bin/env python3
"""make.py --holds T/holds --out holds.bin [--mesh ID]: edge strips for the holds layer, from the owner's own game archive.
The result is game data: it goes to gfx_r01 on the owner's machine, never to Git."""
import argparse,struct,sys
from pathlib import Path
import numpy as np
MUL=0x01000193
STEP=3.81481368e-6                      # c4.x of the game's vertex program
LIGHT,DARK=.030,.10                     # height of the worn edge, reach of the shade, metres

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

def strips(H,h,tri,owner):
    """[(submesh, 4 corners, 4 v)] of one ledge. v 0..1 lightens with the peak at .4, v 2..3 darkens, strongest at 2."""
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
        out+=[(k0,q(-.018,-.004,f0+.004,-.004),(0,0,.4,.4)),(k0,q(f0+.004,-.004,f1+.004,LIGHT),(.4,.4,1,1))]
        z=min(h['front'],.3)+.012; g0,m0=level(z); g1,m1=level(z+DARK)
        if g0 is not None and g1 is not None and m0==m1 and abs(g0-g1)<.03 and f0-g0>.015: out.append((m0,q(g0+.004,z,g1+.004,z+DARK),(2,2,3,3)))
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('--holds',type=Path,required=True); p.add_argument('--out',type=Path,required=True); p.add_argument('--mesh',type=int)
    a=p.parse_args(); sys.path.insert(0,str(a.holds)); import holds as H, extract
    H.holds(0); E={}; V=[]; nv=0; used=0; clash=0
    for i in ([a.mesh] if a.mesh else list(H._by)):
        try: name,tri,ks=H.mesh(i)
        except (ValueError,struct.error,IndexError,KeyError): continue
        if not any(x in name for x in ('LOD0','LOD1')): continue
        hs=[h for h in H.holds(i,tri,ks) if h['kind']=='ledge' and .02<=h['out']<=.6 and h['len']>=.15]
        if not hs: continue
        b=H._mesh[0][extract.MESH][i][1]; m=extract.mesh(b); own=np.zeros(len(m['faces']),int)
        for j,q in enumerate(m['sub']): own[q[2]:q[2]+q[3]]=j
        by={}
        for h in hs:
            for j,c,v in strips(H,h,tri,own): by.setdefault(j,[]).append((c,v,h['len']))
        w=words(b)
        for j,l in by.items():
            q=m['sub'][j]; f=m['faces'][q[2]:q[2]+q[3]]; k=(key(w,f),len(f))
            if k in E: clash+=1; continue
            P=np.concatenate([c for c,_,_ in l]); r=float(np.abs(P).max()); s=int(np.ceil(r/(32000*STEP)))
            if s>32000: continue
            o=np.zeros(len(P),dtype=[('p','<i2',4),('uv','<i2',2)]); o['p'][:,:3]=np.round(P/(s*STEP)); o['p'][:,3]=s
            along=np.concatenate([[0,x,x,0] for x in (float(np.linalg.norm(c[1]-c[0])) for c,_,_ in l)]); vv=np.concatenate([v for _,v,_ in l])
            seed=np.repeat(np.abs(P[::4].sum(1)*7.31)%9,4); o['uv'][:,0]=np.round((along+seed)*32767/16); o['uv'][:,1]=np.round(vv*32767/16)
            E[k]=(nv,len(l),P.min(0),P.max(0)); V.append(o.tobytes()); nv+=len(P)
        used+=1
    with open(a.out,'wb') as f:
        f.write(struct.pack('<4s3I',b'ACBH',1,len(E),nv))
        for (h,n),(first,quads,lo,hi) in sorted(E.items()): f.write(struct.pack('<4I6f',h,n,first,quads,*lo,*hi))
        f.write(b''.join(V))
    print('meshes %d, submeshes %d, quads %d, same submesh again %d, bytes %d'%(used,len(E),nv//4,clash,a.out.stat().st_size))
if __name__=='__main__': main()
