"""stages.py ПАПКА [k=v ...] — слои одного кадра (gfx/stsnap.sh): контраст после каждого шага и пересчёт сведения (giapply.hlsl) с другими силами без игры.
Силы: AO (множитель теней в углах), GIK, GIA, LIM, SAT."""
import sys,os,numpy as np
from PIL import Image
W,H=2560,1440; LW=np.array([.3,.59,.11],np.float32)
def bgrx(p): return np.fromfile(p,np.uint8).reshape(H,W,4)[:,:,2::-1].astype(np.float32)/255
def half(p,w,h,c): return np.fromfile(p,np.float16).reshape(h,w,c).astype(np.float32)
def load(d):
    d=d.rstrip('/')+'/st_'; return dict(c=bgrx(d+'c.raw'),a=half(d+'a.raw',W,H,2),e=half(d+'e.raw',W//2,H//2,4),q=half(d+'q.raw',W//4,H//4,4),g=bgrx(d+'g.raw'),l=bgrx(d+'l.raw'),f=bgrx(d+'f.raw'))
def lin(t,u,v):      # билинейная выборка, u и v в точках текстуры
    h,w=t.shape[:2]; x=np.clip(u-.5,0,w-1); y=np.clip(v-.5,0,h-1); x0=x.astype(np.int32); y0=y.astype(np.int32); x1=np.minimum(x0+1,w-1); y1=np.minimum(y0+1,h-1); fx=(x-x0)[...,None]; fy=(y-y0)[...,None]
    return (t[y0,x0]*(1-fx)+t[y0,x1]*fx)*(1-fy)+(t[y1,x0]*(1-fx)+t[y1,x1]*fx)*fy
def pre(d):
    z=d['a'][...,1]; Y,X=np.mgrid[0:H,0:W].astype(np.float32); u=(X+.5)/2; v=(Y+.5)/2; e=d['e']; x=u-.5; y=v-.5; fx0=np.floor(x); fy0=np.floor(y); fx=x-fx0; fy=y-fy0; s=0; w=1e-4; h=1/(.02*z+.03)
    for i in range(4):
        kx,ky=i&1,i>>1; q=e[np.clip(fy0+ky,0,H//2-1).astype(int),np.clip(fx0+kx,0,W//2-1).astype(int)]; g=(fx if kx else 1-fx)*(fy if ky else 1-fy); t=g*(np.clip(1-np.abs(q[...,3]-z)*h,0,1)+.002); s=s+q[...,:3]*t[...,None]; w=w+t
    d['E']=s/w[...,None]; d['m']=lin(d['q'][...,:3],(X+.5)/4,(Y+.5)/4)@LW; return d
def apply(d,AO=1.,GIK=4.5,GIA=.95,LIM=2.,SAT=1.2,LOW=.45,ACAP=.82):
    c=d['c']; z=d['a'][...,1]; l=c@LW; o=np.clip(d['a'][...,0]*AO,0,1)*np.clip(1-(z-45)/90,0,1); o=o*ACAP*(1-.6*np.clip((l-.42)*2.1,0,1))*np.clip(.45+z*.14,0,1); s=d['E']; m=d['m']; sl=(s@LW)[...,None]; s=sl+(s-sl)*SAT
    g=GIK*s/(m+.045)[...,None]*np.clip(1.15-m*2.2,0,1)[...,None]; g=np.maximum(GIA+g*(LIM/(LIM+np.maximum(0,g.max(-1))))[...,None],LOW); k=np.clip(1.6-z/90,0,1)[...,None]; g=1+(g-1)*k; g[z>400]=1
    r=c*np.sqrt(g); m0=c.max(-1); m1=r.max(-1); r=r*(np.maximum(m0,np.where(m1<.75,m1,1-.0625/np.maximum(m1-.5,1e-3)))/np.maximum(m1,.001))[...,None]
    o=o[...,None]; return np.clip(r*(1-o+o*r*.4),0,1)
def box(a,n):
    c=np.cumsum(np.cumsum(np.pad(a,((n,n),(n,n)),'edge'),0),1); c=np.pad(c,((1,0),(1,0))); k=2*n+1; return (c[k:,k:]-c[:-k,k:]-c[k:,:-k]+c[:-k,:-k])/(k*k)
def st(x,z=None):
    L=(x@LW)*255; ok=np.ones(L.shape,bool) if z is None else z<300; v=L[ok]; p=np.percentile(v,[1,5,50,95,99]); b=box(L[::2,::2].astype(np.float64),16); loc=np.sqrt(np.maximum(box(L[::2,::2].astype(np.float64)**2,16)-b*b,0)).mean()
    return 'ярк %5.1f  разброс %4.1f  местный %4.1f  мелочь %4.2f  чёрное<14 %4.1f%%  p1 %3.0f p5 %3.0f p50 %3.0f p95 %3.0f'%(v.mean(),v.std(),loc,np.abs(np.diff(L,axis=1)).mean(),100*(v<14).mean(),p[0],p[1],p[2],p[3])
if __name__=='__main__':
    d=pre(load(sys.argv[1])); z=d['a'][...,1]; mine=apply(d); print(os.path.basename(sys.argv[1].rstrip('/')),'пересчёт сходится с игрой: средняя ошибка %.2f из 255'%(np.abs(mine-d['g']).mean()*255))
    for n,x in (('кадр игры',d['c']),('+ углы',apply(d,GIK=0,GIA=1)),('+ отражённый',d['g']),('+ лучи, сглаж.',d['l']),('+ детали',d['f'])): print('%-15s'%n,st(x,z))
