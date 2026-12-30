"""CPU simulation of the grade on real frames (T/live/shots): undo the installed shader, run the edited one."""
import sys,numpy as np
from pathlib import Path
from PIL import Image
from importlib import util
D=Path(__file__).resolve().parent;T=D.parents[1]
sys.path.insert(0,str(T.parent/'next/grade'))
from ps3 import run,count
def load(p):
    s=util.spec_from_file_location('a'+str(abs(hash(str(p)))),p);m=util.module_from_spec(s);s.loader.exec_module(m);return m
AO=T.parent/'upstream/gfx/ao'
BASE,PREV=load(D/'prev_apply.py').programs(AO,'GrPs')
NEW=load(T.parent/'next/grade/apply.py').programs(AO,'GrPs')[1]
SPLIT=1.;ROOF=.75;OUT=1.
LW=np.array([.2126,.7152,.0722],np.float32)
lin=lambda c:np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)
luma=lambda c:lin(c)@LW
def sh(code,rgb,force,mean=.2,dist=8.):
    pad=np.concatenate([rgb,np.zeros_like(rgb[...,:1])],-1).astype(np.float32);uv=np.zeros(rgb.shape[:-1]+(4,),np.float32)
    P=(1.0001,-.1);d=np.broadcast_to(P[0]+P[1]/np.maximum(np.asarray(dist,np.float32),.11),rgb.shape[:-1])
    f=lambda v:lambda q:np.broadcast_to(np.asarray(v,np.float32),q.shape)
    return run(code,uv,{0:(1,)*4,1:(0,)*4,200:(0,0,0,force),201:(*P,SPLIT,ROOF),202:(.003,.06,.27,.8)},{0:lambda q:pad,1:lambda q:q,2:f((1.5,OUT,.7,1+mean)),3:lambda q:np.repeat(d[...,None],4,-1).astype(np.float32)})[...,:3]
def img(p,w=1280): return np.asarray(Image.open(p).convert('RGB').resize((w,w*9//16),Image.LANCZOS),np.float32)/255
def mean(a): y=luma(a);w=np.clip((y-.004)*50,0,1)*np.clip((.9-y)*5,0,1);return float((w*y).mean())
def undo(a,force,dist=8.):
    z=a.copy();m=mean(a)
    for i in range(14): z=np.clip(z+a-sh(PREV,z,force,m,dist),0,1);m=mean(z)
    return z,m
def band(z,k,sun=0,roof=0):
    """Extra middle band k and the shoulder on the local mean, as in ClPs (radius 6 to 45 px at 1440, then 75 and 125)."""
    l=z@np.array([.3,.59,.11],np.float32);s=z.shape[0]/1440;P=np.pad(l,1,mode='edge');n=(P[1:-1,:-2]+P[1:-1,2:]+P[:-2,1:-1]+P[2:,1:-1])/4;a=0
    N=130;E=np.pad(l,N,mode='edge');tap=lambda t,r:E[N+int(round(np.sin(t)*r*s)):,N+int(round(np.cos(t)*r*s)):][:l.shape[0],:l.shape[1]]
    for i in range(16):a=a+tap(i*2.3999632,6+i*2.6)
    b=sum(tap(p*.7854+.4,75 if p&1 else 125) for p in range(8));m=n-a/16;lo=(a*.25+b)/12;m=m/(1+4*abs(m));t=l+m*k*np.clip(l*7,0,1);g=np.maximum(lo-.5,0);u=roof*np.clip(2.6-z[...,0]/np.maximum(z[...,2],.01),0,1);e=np.maximum(lo-.25,0);t*=1-(sun*g*g/(g+.12)+u*e*e/(e+.15))/np.maximum(lo,.01);t=np.clip(t-.0,.55*l,1);r=z*(t/np.maximum(l,.004))[...,None];x=np.clip((lo-.2)/.3,0,1);u=(1-u*x*x*(3-2*x))[...,None];m=(r@np.array([.3,.59,.11],np.float32))[...,None];return np.clip(m+(r-m)*u,0,1)
def edges(X,box=None):
    y=luma(X);s=X.shape[0]/1440;h=max(2,int(12*s));w=int(40*s);g=int(28*s);c=np.pad(y.cumsum(0).cumsum(1),((1,0),(1,0)))
    B=(c[h:,w:]-c[:-h,w:]-c[h:,:-w]+c[:-h,:-w])/(h*w);a,b=B[:-g:3,::5],B[g::3,::5];return np.log2((a+.005)/(b+.005)),np.sqrt(a)-np.sqrt(b)
def sky(a): h=a.shape[0];return (a[...,2]>a[...,0]-.03)&(a.mean(-1)>.45)&(np.arange(h)[:,None]<h*.45)
