"""What a hold and the wall around it are made of: both layers of the material, their blend weight and the brightness of the maps.
The second layer's share is the fourth normal byte. The game bends that share by a height term, which is left out."""
import collections, io, struct
from pathlib import Path
import numpy as np
from PIL import Image
import holds as H, extract
LUMA=np.array([.2126,.7152,.0722],'f4')

def tex(p,s):
    """One level of a DXT map as linear RGB, not larger than s."""
    b=Path(p).read_bytes(); _,w,h,f,m=struct.unpack_from('<5I',b); four=struct.pack('<I',f); bs=8 if four==b'DXT1' else 16; at=20
    while w>s and m>1: at+=(w+3)//4*((h+3)//4)*bs; w=max(w//2,1); h=max(h//2,1); m-=1
    d=b'DDS '+struct.pack('<7I',124,0x1007,h,w,0,0,1)+b'\0'*44+struct.pack('<2I4s5I',32,4,four,0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
    return (np.asarray(Image.open(io.BytesIO(d+b[at:at+(w+3)//4*((h+3)//4)*bs])).convert('RGB'),'f4')/255)**2.2

class Maps:
    """Installed maps, or the first of the given folders that has the key."""
    def __init__(s,*folders,size=512): s.f=[Path(x) for x in folders]+[extract.GAME/'gfx_hd']; s.c={}; s.size=size
    def __call__(s,k):
        if k not in s.c:
            s.c[k]=None
            for f in s.f:
                try: s.c[k]=tex(f/(k+'.tex'),s.size); break
                except (OSError,struct.error): pass
        return s.c[k]
    def new(s,k): return any((f/(k+'.tex')).exists() for f in s.f[:-1])
    def at(s,k,uv):
        a=s(k); return None if a is None else a[(uv[:,1]%1*a.shape[0]).astype(int)%a.shape[0],(uv[:,0]%1*a.shape[1]).astype(int)%a.shape[1]]

class Skin:
    """Triangles of one mesh with uv, both layers and the share of the second."""
    def __init__(s,i):
        s.name,s.tri,s.key=H.mesh(i); r,st,_=H._mesh; m=s.m=extract.mesh(r[extract.MESH][i][1]); s.uv=m['uv'][m['faces']]; s.w=m['normal'][m['faces']][:,:,3].astype('f4')/255
        s.second=np.zeros(len(s.key),'U8')
        for q,a in zip(m['sub'],m['material'].tolist()):
            name,b=r[extract.MAT].get(a,('',b'')); k=[st.get(x,'') for x in extract.ids(b,r[extract.SET])]
            if 'Multi' in name and len(k)>1 and k[1]: s.second[q[2]:q[2]+q[3]]=k[1]
    def near(s,h,pad=1.2):
        lo,hi=np.minimum(h['a'],h['b'])-pad,np.maximum(h['a'],h['b'])+pad; return np.nonzero(((s.tri.max(1)>=lo)&(s.tri.min(1)<=hi)).all(1))[0]
    def look(s,h,z,idx,x=None):
        """Points z below the edge, seen from in front: triangle (-1 none), uv, second share, distance out of the edge plane."""
        p=H.samples(h['a'],h['b'],.1) if x is None else x; P=(p+h['n']*.3-np.array([0,0,z])).astype('f4'); d,j=H.ray(P,np.broadcast_to(-h['n'],P.shape).astype('f4'),s.tri[idx],2.); g=j>=0; t=np.full(len(P),-1); t[g]=idx[j[g]]
        uv=np.zeros((len(P),2)); w=np.zeros(len(P))
        if g.any():
            X=P[g]-h['n']*d[g,None]; A,B,D=s.tri[t[g]].transpose(1,0,2); e,f,x=B-A,D-A,X-A; ee,ef,ff,xe,xf=[(a*b).sum(1) for a,b in ((e,e),(e,f),(f,f),(x,e),(x,f))]; q=ee*ff-ef*ef+1e-12
            v,u=(ff*xe-ef*xf)/q,(ee*xf-ef*xe)/q; b=np.stack([1-v-u,v,u],1); uv[g]=(s.uv[t[g]]*b[...,None]).sum(1); w[g]=(s.w[t[g]]*b).sum(1)
        return t,uv,w,.3-d
    def luma(s,look,maps):
        """Mean brightness of looked-at points and the main map, None without maps."""
        t,uv,w,_=look; out=[]; names=collections.Counter()
        for k in np.unique(s.key[t[t>=0]]):
            for k2 in np.unique(s.second[t[t>=0]]):
                g=(t>=0)&(s.key[t]==k)&(s.second[t]==k2)
                if not g.any(): continue
                a=maps.at(k,uv[g])
                if a is None: continue
                a=a@LUMA
                if k2:
                    b=maps.at(k2,uv[g])
                    if b is not None: a=a*(1-w[g])+(b@LUMA)*w[g]; names[k2]+=w[g].sum(); names[k]+=(1-w[g]).sum()
                    else: names[k]+=g.sum()
                else: names[k]+=g.sum()
                out.append(a)
        return (float(np.concatenate(out).mean()),names.most_common(1)[0][0]) if out else (None,'')
