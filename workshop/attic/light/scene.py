"""Exact depth of real house meshes (metres) by a small CPU rasteriser; runs the pack's own corner and contact shaders on it."""
import sys,numpy as np,glob,struct,subprocess
from pathlib import Path
from PIL import Image
T=Path(__file__).resolve().parents[2];R=T.parent;sys.path.insert(0,str(R/'next/grade'))
from ps3 import run
BIAS=.3      # the game's sun map misses ledges under about 30 cm
TY=.427;TX=TY*16/9;P=(1.0001,-.1)
def hlsl(s,pre=''):
    b=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],input=(pre+(R/'upstream/gfx/ao/common.hlsl').read_text()+s).encode(),stdout=-1,check=True).stdout
    return struct.unpack('<%dI'%(len(b)//4),b)
def box(a,b):
    a,b=np.array(a,float),np.array(b,float);v=np.array([[(a,b)[i>>k&1][k] for k in range(3)] for i in range(8)])
    f=[(0,1,3),(0,3,2),(4,6,7),(4,7,5),(0,4,5),(0,5,1),(2,3,7),(2,7,6),(0,2,6),(0,6,4),(1,5,7),(1,7,3)];return v[np.array(f)]
def mesh(name,rot=0,at=(0,0,0)):
    z=np.load(glob.glob(str(T/'meshes/data'/(name+'*LOD0*.npz')))[0]);p=z['p'].astype(float);c,s=np.cos(rot),np.sin(rot);p=p@np.array([[c,s,0],[-s,c,0],[0,0,1]])+np.array(at,float);return p[z['faces'].astype(int)]
def view(eye,look):
    f=np.array(look,float)-eye;f/=np.linalg.norm(f);r=np.cross(f,(0,0,1.));r/=np.linalg.norm(r);return np.array([r,np.cross(r,f),f])
def raster(tris,V,eye,W,H,ortho=None):
    """1/w (perspective) or nearest height (ortho = half size in metres) and triangle number."""
    q=(tris-np.array(eye))@V.T;Z=np.full((H,W),-1e9 if ortho else 0.,float);I=np.full((H,W),-1)
    if ortho: sx=(q[...,0]/ortho+1)*W/2;sy=(1-q[...,1]/ortho)*H/2;zi=-q[...,2]
    else:
        ok=[];                                     # clip by the near plane
        for i,t in enumerate(q):
            d=t[:,2]-.1
            if (d>0).all(): ok.append((i,t));continue
            if (d<=0).all(): continue
            o=[]
            for a in range(3):
                b=(a+1)%3
                if d[a]>0:o.append(t[a])
                if (d[a]>0)!=(d[b]>0):o.append(t[a]+(t[b]-t[a])*d[a]/(d[a]-d[b]))
            for k in range(1,len(o)-1):ok.append((i,np.array([o[0],o[k],o[k+1]])))
        ids=np.array([i for i,_ in ok]);q=np.array([t for _,t in ok]);w=q[...,2];sx=(q[...,0]/w/TX+1)*W/2;sy=(1-q[...,1]/w/TY)*H/2;zi=1/w
    for n in range(len(q)):
        x,y,z=sx[n],sy[n],zi[n];x0,x1=max(0,int(x.min()-.5)),min(W-1,int(x.max()+.5));y0,y1=max(0,int(y.min()-.5)),min(H-1,int(y.max()+.5))
        A=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0])
        if x1<x0 or y1<y0 or abs(A)<1e-9: continue
        X,Y=np.arange(x0,x1+1)+.5,np.arange(y0,y1+1)[:,None]+.5
        b=((X-x[0])*(y[2]-y[0])-(x[2]-x[0])*(Y-y[0]))/A;c=((x[1]-x[0])*(Y-y[0])-(X-x[0])*(y[1]-y[0]))/A;a=1-b-c
        v=a*z[0]+b*z[1]+c*z[2];S=Z[y0:y1+1,x0:x1+1];m=(a>=0)&(b>=0)&(c>=0)&(v>S);S[m]=v[m];I[y0:y1+1,x0:x1+1][m]=n if ortho else ids[n]
    return Z,I
class Scene:
    def __init__(s,tris,eye,look,sun,W=1280,skylim=60,smap=3000):
        H=W*9//16;s.W,s.H=W,H;s.tris=tris;s.eye=np.array(eye,float);s.V=view(eye,look);iz,s.id=raster(tris,s.V,eye,W,H);s.z=1/np.maximum(iz,1e-4)
        n=np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0]);n/=np.maximum(np.linalg.norm(n,axis=1),1e-12)[:,None];N=n[s.id]
        X=((np.arange(W)+.5)/W*2-1)*TX;Y=(1-(np.arange(H)+.5)/H*2)*TY;C=np.stack([X[None]*s.z,Y[:,None]*s.z,s.z],-1);s.world=C@s.V+s.eye
        N*=np.where((N*(s.world-s.eye)).sum(-1,keepdims=True)>0,-1,1);s.n=N;s.sun=np.array(sun,float)/np.linalg.norm(sun)
        L=view((0,0,0),-s.sun);mid=np.array([look[0],look[1],2.]);h=18.;m,_=raster(tris,L,mid,smap,smap,h);q=(s.world+N*.02-mid)@L.T
        u=np.clip(((q[...,0]/h+1)*smap/2).astype(int),0,smap-1);v=np.clip(((1-q[...,1]/h)*smap/2).astype(int),0,smap-1);s.lit=((-q[...,2])>m[v,u]-BIAS)*np.clip(N@s.sun,0,1);s.sky=s.id<0;s.lit[s.sky]=0
        s.d=(P[0]+P[1]/s.z).astype('f4');s.up=s.V@np.array([0,0,1.]);s.sv=s.V@s.sun
        s.uv=np.stack([*np.meshgrid((np.arange(W)+.5)/W,(np.arange(H)+.5)/H),np.zeros((H,W)),np.ones((H,W))],-1).astype('f4');s.vp=np.stack([*np.meshgrid(np.arange(W),np.arange(H)),np.zeros((H,W)),np.ones((H,W))],-1).astype('f4')
    def tex(s,a,lin=False):
        a=np.asarray(a,'f4');a=np.repeat(a[...,None],4,-1) if a.ndim==2 else a;H,W=a.shape[:2]
        def f(q):
            x,y=np.nan_to_num(q[...,0]*W),np.nan_to_num(q[...,1]*H)
            if not lin:return a[np.clip(np.floor(y),0,H-1).astype(int),np.clip(np.floor(x),0,W-1).astype(int)]
            x-=.5;y-=.5;i,j=np.floor(x),np.floor(y);u,v=(x-i)[...,None],(y-j)[...,None];g=lambda b,c:a[np.clip(b,0,H-1).astype(int),np.clip(c,0,W-1).astype(int)]
            return (g(j,i)*(1-u)+g(j,i+1)*u)*(1-v)+(g(j+1,i)*(1-u)+g(j+1,i+1)*u)*v
        return f
    def go(s,code,c,t):
        k={0:(*P,0,0),1:(TX,TY,1/s.W,1/s.H)};k.update(c);return run(code,s.uv,k,t,s.vp)
    def base(s,alb=.62):
        """Linear light like the game's: flat ambient plus sun, stored as the game's display colour."""
        a=np.full(s.z.shape+(3,),alb,'f4')*np.array([1,.86,.68]);c=a*(np.array([.17,.17,.18])+s.lit[...,None]*np.array([.85,.74,.55]));c[s.sky]=(.6,.68,.75);return np.sqrt(np.clip(c,0,1)).astype('f4')
def show(a):return Image.fromarray((np.clip(a if a.ndim==3 else np.repeat(a[...,None],3,-1),0,1)*255+.5).astype('uint8'))
def street(W=1280):
    g=np.array([[(-40,-40,0),(40,-40,0),(40,40,0)],[(-40,-40,0),(40,40,0),(-40,40,0)]],float)
    t=[g,mesh('RMA_House_121212_R_01A' if glob.glob(str(T/'meshes/data/RMA_House_121212_R_01A*')) else 'RMA_House_6612_R_01A',0,(0,0,3)),mesh('RMA_House_668_R_01A',0,(6.3,0,3)),
       box((-5.5,-5.6,0),(-4.7,-4.9,.7)),box((2,-4.4,0),(2.5,-3.9,.8))]
    for x in(-7.5,-5.5,-3.6): t+=[box((x,-4.6,0),(x+.14,-4.46,4)),box((x,-3.6,0),(x+.14,-3.46,4))]          # scaffold
    for z in(1,2,3,4):t+=[box((-7.6,-4.62,z),(-3.4,-4.58,z+.14))]
    t+=[box((-7.6,-4.7,4),(-3.4,-3.3,4.05))]
    return Scene(np.concatenate(t),(-3.,-13.5,1.75),(.5,-3,3.2),(-.55,-.6,.75),W)
def facade(W=1280,eye=(-1.5,-11,1.75),look=(1.2,0,3.4),sun=(-.55,-.6,.95)):
    """Known sizes in metres: wall y=0, cornice 25 cm, sill 14, frame 6, shutters 5, quoins 4, balcony 80, scaffold planks 5, sacks, cart, person."""
    t=[np.array([[(-40,-40,0),(40,-40,0),(40,40,0)],[(-40,-40,0),(40,40,0),(-40,40,0)]],float),box((-6,0,0),(9,6,9)),box((9,-7,0),(14,6,7))]
    for z,d in((4.6,.12),(4.72,.18),(4.86,.25),(8.4,.3),(.0,.08)):t.append(box((-6,-d,z),(9,0,z+(.12 if z else .7))))
    for x in(-4,-1,2.2):
        for z in(1.6,5.6):
            t+=[box((x-.12,-.06,z),(x,0,z+1.9)),box((x+1,-.06,z),(x+1.12,0,z+1.9)),box((x-.12,-.06,z+1.9),(x+1.12,0,z+2.05)),box((x-.2,-.14,z-.12),(x+1.2,0,z)),box((x-.18,-.16,z+2.05),(x+1.18,0,z+2.13)),
                box((x-.65,-.05,z),(x-.14,0,z+1.9)),box((x+1.14,-.05,z),(x+1.65,0,z+1.9))]
    for i in range(12):
        if i%2:t.append(box((-6,-.04,.7+i*.33),(-5.4,0,1.0+i*.33)))
    t+=[box((4.6,-.8,3.1),(7.4,0,3.25))]+[box((4.6+.35*i,-.78,3.25),(4.68+.35*i,-.7,4.1)) for i in range(8)]+[box((4.6,-.8,4.1),(7.4,-.68,4.18)),box((4.9,-.5,2.75),(5.1,0,3.1)),box((6.9,-.5,2.75),(7.1,0,3.1))]
    for x in(4.4,6,7.6):t+=[box((x,-2.4,0),(x+.13,-2.27,2.7)),box((x,-1.2,0),(x+.13,-1.07,2.7))]
    for z in(.9,1.7,2.6):t.append(box((4.3,-2.45,z),(7.8,-2.4,z+.14)))
    t+=[box((4.3,-2.5,2.7),(7.8,-1,2.75)),box((-3.6,-1.2,0),(-3.1,-.75,.55)),box((-2.9,-1,0),(-2.3,-.4,.4)),box((1,-3.2,.45),(3.2,-2.2,1.05)),box((1.2,-3.25,0),(1.3,-3.2,.8)),box((-.6,-4.2,0),(-.35,-4,.85)),box((-.65,-4.25,.85),(-.15,-3.95,1.5)),box((-.5,-4.2,1.5),(-.28,-4,1.75))]
    return Scene(np.concatenate(t),eye,look,sun,W)
