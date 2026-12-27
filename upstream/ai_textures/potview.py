"""Снятые сетки предметов: вид с двух сторон с текстурой. potview.py pots.bin ключ -> S/pots.jpg"""
import sys,numpy as np; sys.path.insert(0,'ai_textures')
from plants_read import read
from hairalpha import hd0
from PIL import Image,ImageDraw
S='/tmp/acb-graphics-lab/'
def draw(P,I,UV,T,ang,W=420,up=.45):
    c,s=np.cos(ang),np.sin(ang); cu,su=np.cos(up),np.sin(up); R=np.array([[c,-s,0],[s*su,c*su,cu],[-s*cu,-c*cu,su]]); C=(P.max(0)+P.min(0))/2; q=(P-C)@R.T; k=.46*W/np.abs(q[:,:2]).max(); x=W/2+q[:,0]*k; y=W/2-q[:,1]*k; z=q[:,2]
    im=np.full((W,W,3),(92,104,118),np.uint8); Z=np.full((W,W),-1e9); L=np.array([.4,.5,.77]); H,Wt=T.shape[:2]
    for t in I:
        a,b,d=t; X=np.array([x[a],x[b],x[d]]); Y=np.array([y[a],y[b],y[d]]); ar=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0])
        if abs(ar)<1e-6: continue
        x0,x1,y0,y1=int(max(X.min(),0)),int(min(X.max()+1,W-1)),int(max(Y.min(),0)),int(min(Y.max()+1,W-1)); gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1))
        w1=((gx-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(gy-Y[0]))/ar; w2=((X[1]-X[0])*(gy-Y[0])-(gx-X[0])*(Y[1]-Y[0]))/ar; w0=1-w1-w2; m=(w0>=-1e-4)&(w1>=-1e-4)&(w2>=-1e-4); zz=w0*z[a]+w1*z[b]+w2*z[d]; sub=Z[y0:y1+1,x0:x1+1]; m&=zz>sub
        if not m.any(): continue
        n=np.cross(P[b]-P[a],P[d]-P[a]); n=n/(np.linalg.norm(n)+1e-12); nr=R@n; front=ar<0; sh=.35+.65*max(0,(nr if nr[2]>0 else -nr)@L); u=(w0*UV[a,0]+w1*UV[b,0]+w2*UV[d,0])%1; v=(w0*UV[a,1]+w1*UV[b,1]+w2*UV[d,1])%1; col=T[(v*H).astype(int)%H,(u*Wt).astype(int)%Wt,:3]*sh
        if not front: col=col*.5+np.array([60,0,60])*.5      # изнанка треугольника — лиловая
        sub[m]=zz[m]; im[y0:y1+1,x0:x1+1][m]=np.clip(col[m],0,255).astype(np.uint8)
    return Image.fromarray(im)
def draw2(P,I,UV,N,C,T,ang,W=420,up=.45,fit=None):      # то же, но с нормалями и цветом вершин, изнанка не рисуется
    c,s=np.cos(ang),np.sin(ang); cu,su=np.cos(up),np.sin(up); R=np.array([[c,-s,0],[s*su,c*su,cu],[-s*cu,-c*cu,su]]); q=(P-fit[0])@R.T; k=.47*W/fit[1]*.85; X_=W/2+q[:,0]*k; Y_=W/2-q[:,1]*k; z=q[:,2]; Nr=N@R.T; L=np.array([-.45,.62,.64]); H,Wt=T.shape[:2]; im=np.full((W,W,3),(92,104,118),float); Z=np.full((W,W),-1e9)
    for a,b,d in I:
        X=X_[[a,b,d]]; Y=Y_[[a,b,d]]; ar=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0])
        if ar>-1e-6: continue
        x0,x1,y0,y1=int(max(X.min(),0)),int(min(X.max()+1,W-1)),int(max(Y.min(),0)),int(min(Y.max()+1,W-1))
        if x1<x0 or y1<y0: continue
        gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1)); w1=((gx-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(gy-Y[0]))/ar; w2=((X[1]-X[0])*(gy-Y[0])-(gx-X[0])*(Y[1]-Y[0]))/ar; w0=1-w1-w2; m=(w0>=-1e-4)&(w1>=-1e-4)&(w2>=-1e-4); zz=w0*z[a]+w1*z[b]+w2*z[d]; sub=Z[y0:y1+1,x0:x1+1]; m&=zz>sub
        if not m.any(): continue
        n=w0[...,None]*Nr[a]+w1[...,None]*Nr[b]+w2[...,None]*Nr[d]; n/=np.linalg.norm(n,axis=2,keepdims=True)+1e-9; u=(w0*UV[a,0]+w1*UV[b,0]+w2*UV[d,0])%1; v=(w0*UV[a,1]+w1*UV[b,1]+w2*UV[d,1])%1; co=w0*C[a]+w1*C[b]+w2*C[d]; col=T[(v*H).astype(int)%H,(u*Wt).astype(int)%Wt,:3]*((.4+.95*np.clip(n@L,0,1))*co)[...,None]; sub[m]=zz[m]; im[y0:y1+1,x0:x1+1][m]=col[m]
    return Image.fromarray(np.clip(im,0,255).astype(np.uint8))
if __name__=='__main__':
    M,E=read(sys.argv[1]); T,_=hd0(int(sys.argv[2],16)); T=np.asarray(T).round().clip(0,255); o=Image.new('RGB',(430*len(M),1300)); d=ImageDraw.Draw(o)
    for j,(i,m) in enumerate(M.items()):
        p=m['A']['pos'][0].astype(float); s=p[:,3:4]; P=p[:,:3]*(s/32767 if m['A']['pos'][1]==10 else 1); UV=m['A']['uv'][0].astype(float)/(32767 if 0 else 2048); print(i,'тр',m['n'],'w',np.unique(p[:,3])[:4],'размер',(P.max(0)-P.min(0)).round(1),'uv',UV.min(0).round(2),UV.max(0).round(2),'опорная точка',P.min(0).round(1),P.max(0).round(1),'масштаб мира',np.linalg.norm(m['W'][:,:3],axis=0).round(3))
        for r,a in enumerate((.6,2.4,4.3)): o.paste(draw(P,m['ix'],UV,T,a),(j*430,r*430+20))
        d.text((j*430+4,4),f"{i}: {m['n']} tr",fill=(255,255,255))
    o.save(S+'pots.jpg',quality=92)
