"""pomview.py ВЫХОД.jpg ПАПКА_НОВЫХ_КАРТ ключ... — рельеф стены так же, как его считает walls.h (18 шагов, 4 уточнения, наименьший косинус .42): слева карта из gfx/hd, справа новая. Плоскость под острым и под прямым углом."""
import os,sys,numpy as np; os.nice(19); sys.path.insert(0,'ai_textures')
from PIL import Image
from covers import hd
from steep import keys,hmap,G,CAP
def samp(t,u,v):
    h,w=t.shape[:2]; x=(u%1)*w-.5; y=(v%1)*h-.5; x0=np.floor(x).astype(int); y0=np.floor(y).astype(int); fx=x-x0; fy=y-y0
    if t.ndim==3: fx=fx[...,None]; fy=fy[...,None]
    g=lambda a,b: t[b%h,a%w]
    return (g(x0,y0)*(1-fx)+g(x0+1,y0)*fx)*(1-fy)+(g(x0,y0+1)*(1-fx)+g(x0+1,y0+1)*fx)*fy
def view(C,H,d,W=620,Hh=430,pitch=62,yaw=25,dist=1.15,span=.62):      # плоскость z=0, единица длины — ширина картинки; pitch 0 — в упор
    p=np.radians(pitch); y=np.radians(yaw); f=np.array([np.sin(p)*np.sin(y),np.sin(p)*np.cos(y),-np.cos(p)]); r=np.cross(f,[0,0,1.]); r/=np.linalg.norm(r); u=np.cross(r,f); X,Y=np.meshgrid(np.linspace(-1,1,W)*span,np.linspace(1,-1,Hh)*span*Hh/W); D=f+X[...,None]*r+Y[...,None]*u; D/=np.linalg.norm(D,axis=-1)[...,None]; o=np.array([.5,.5,0])-f*dist
    t=-o[2]/np.minimum(D[...,2],-1e-3); P=o+D*t[...,None]; V=-D; k=1/np.maximum(V[...,2],.42); sx=-V[...,0]*k*d/18; sy=-V[...,1]*k*d/18; a=P[...,0].copy(); b=P[...,1].copy(); z=np.ones_like(a); st=1/18; hz=1.
    for _ in range(18): q=z>samp(H,a,b); a+=sx*q; b+=sy*q; z-=st*q
    s=1.
    for _ in range(4): s*=.5; q=np.where(z>samp(H,a,b),1,-1)*s; a+=sx*q; b+=sy*q; z-=st*q
    c=samp(C,a,b); far=(t>4)|(D[...,2]>-.02); c=c*(1+(z-.5)*.7)[...,None]; c[far]=90; return c.clip(0,255).astype(np.uint8)
if __name__=='__main__':
    A=dict(keys()); R=[]
    for x in sys.argv[3:]:
        k=int(x,16); C=next(m for m in hd(k) if max(m.shape[:2])<=1024)[...,:3].astype(np.float32); d=min(A[k]*1e-4*G,CAP); h0,h1=hmap(k),hmap(k,sys.argv[2]); R.append(np.concatenate([view(C,h0,d),view(C,h1,d),view(C,h0,d,pitch=30,dist=.8),view(C,h1,d,pitch=30,dist=.8)],1))
    Image.fromarray(np.concatenate(R,0)).save(sys.argv[1],quality=90)
