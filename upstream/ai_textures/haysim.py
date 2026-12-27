"""Стог на процессоре: сетка + соломины по той же схеме, что gfx/straws.h; видно, какие карточки остаются голыми -> S/haysim.png"""
import sys,numpy as np; sys.path.insert(0,'ai_textures')
from haymesh import load; from PIL import Image
P,N,uv,x=load(); a,b,c=P[x[:,0]],P[x[:,1]],P[x[:,2]]; g=np.cross(b-a,c-a); A=np.linalg.norm(g,axis=1)/2; G=g/(2*A[:,None]); rg=np.random.default_rng(1); n=len(x)
def hit(o,r,self):   # Мёллер — Трумбор против всех треугольников
    e,f=b-a,c-a; p=np.cross(r,f); D=(e*p).sum(1); ok=np.abs(D)>1e-7; D=np.where(ok,D,1); t=o-a; u=(t*p).sum(1)/D; q=np.cross(t,e); v=(q@r)/D; l=(f*q).sum(1)/D; ok&=(u>=0)&(v>=0)&(u+v<=1)&(l>.03)&(l<1.5); ok[self]=False; return ok.any()
vis=np.zeros(n)
for j in range(n):
    vv=[a[j],b[j],c[j]]; m=N[x[j]].sum(0); m/=np.linalg.norm(m)
    for q in range(3): o=.2*sum(vv)+.4*vv[q]; vis[j]+=(not hit(o,m,j)) or (m[2]>-.3 and not hit(o,np.array([0,0,1.]),j))
print('видимость',np.bincount(vis.astype(int)),'площадь',[A[vis==k].sum().round(1) for k in range(4)])
def cam(d,up=(0,0,1)): d=np.array(d,float); d/=np.linalg.norm(d); r=np.cross(up,d); r/=np.linalg.norm(r); return r,np.cross(d,r),d
R,U,Dv=cam((.25,-.75,.75)); W,H,sc=1100,800,300
def prj(p): return p@R*sc+W/2,H/2-(p-[0,0,.6])@U*sc,p@Dv
zb=np.full((H,W),-9.); idb=np.full((H,W),-1)
for j in range(n):
    X,Y,Z=prj(np.stack([a[j],b[j],c[j]])); x0,x1,y0,y1=int(max(X.min(),0)),int(min(X.max()+1,W-1)),int(max(Y.min(),0)),int(min(Y.max()+1,H-1))
    if x1<=x0 or y1<=y0: continue
    yy,xx=np.mgrid[y0:y1,x0:x1]; d=(Y[1]-Y[2])*(X[0]-X[2])+(X[2]-X[1])*(Y[0]-Y[2])
    if abs(d)<1e-6: continue
    u=((Y[1]-Y[2])*(xx-X[2])+(X[2]-X[1])*(yy-Y[2]))/d; v=((Y[2]-Y[0])*(xx-X[2])+(X[0]-X[2])*(yy-Y[2]))/d; z=u*Z[0]+v*Z[1]+(1-u-v)*Z[2]; k=(u>=0)&(v>=0)&(u+v<=1)&(z>zb[y0:y1,x0:x1]); zb[y0:y1,x0:x1][k]=z[k]; idb[y0:y1,x0:x1][k]=j
def straws(M,w,lift,mix):
    w=w/w.sum(); t=rg.choice(n,M,p=w); u,y=rg.random(M),rg.random(M); k=u+y>1; u[k],y[k]=1-u[k],1-y[k]; o=1-u-y; p=o[:,None]*a[t]+u[:,None]*b[t]+y[:,None]*c[t]; nn=o[:,None]*N[x[t,0]]+u[:,None]*N[x[t,1]]+y[:,None]*N[x[t,2]]; nn/=np.linalg.norm(nn,axis=1)[:,None]; C=P.mean(0)-[0,0,.35]; B=p-C; B/=np.linalg.norm(B,axis=1)[:,None]; nn=nn*(1-mix)+B*mix; nn/=np.linalg.norm(nn,axis=1)[:,None]; q=rg.normal(size=(M,3)); q-=(q*nn).sum(1)[:,None]*nn; q/=np.linalg.norm(q,axis=1)[:,None]; q+=nn*(rg.random(M)*.2-.05)[:,None]; q/=np.linalg.norm(q,axis=1)[:,None]; return t,p+nn*(lift(M))[:,None],q
def render(t,p,q,L=.15):
    im=np.where(idb[...,None]>=0,np.array([90,70,40]),np.array([30,30,30])).astype(float); im*=(.5+.5*np.where(idb>=0,(G[idb]@Dv).clip(0,1),1))[...,None]; z2=zb.copy(); own=np.zeros((H,W),bool)
    for s in np.linspace(-.4,.6,60)*L: X,Y,Z=prj(p+q*s); X,Y=X.astype(int),Y.astype(int); k=(X>=0)&(X<W-1)&(Y>=0)&(Y<H); X,Y,Z=X[k],Y[k],Z[k]; k=Z>z2[Y,X]; own[Y[k],X[k]]=True; own[Y[k],X[k]+1]=True
    im[own]=[220,200,140]; return im,own
lf=lambda M:.005+.045*rg.random(M)*rg.random(M); out=[]
for nm,w,mix in (('как в игре',A*(vis+1.3),.5),('по карточке',A*(vis+1.3),.15)):
    t,p,q=straws(40000,w,lf,mix); im,own=render(t,p,q); cov=[]
    f=np.abs((G*N[x].mean(1)).sum(1)); B=(a+b+c)/3-P.mean(0); B/=np.linalg.norm(B,axis=1)[:,None]; tilt=(G*B).sum(1)
    for lo,hi in ((-1,.3),(.3,.6),(.6,.8),(.8,1.01)): k=(idb>=0)&(tilt[idb]>=lo)&(tilt[idb]<hi); cov.append((k.sum(),own[k].mean().round(2)))
    print(nm,'покрытие по наклону карточки',cov,'всего',own[idb>=0].mean().round(3)); out.append(im)
Image.fromarray(np.concatenate(out,1).clip(0,255).astype(np.uint8)).save('/tmp/acb-graphics-lab/haysim.png')
