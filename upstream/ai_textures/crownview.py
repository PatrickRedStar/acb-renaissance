"""crownview.py ВЫХОД.jpg [вершин в кроне: 356] [солнце, град] [высота солнца, град] — кипарис на процессоре: родная сетка кроны из plants/e.bin и свет вершинного шейдера игры 7e5d0e14.
Слева как сейчас (крону затеняют плоские заготовки, 6 штук через ствол), посередине без них, справа без них и со своим мягким затенением (gfx/crownlit.h)."""
import sys,os,numpy as np; os.nice(15); os.environ.setdefault('AC','acb'); sys.path.insert(0,'ai_textures')
from PIL import Image
from plants_read import read
from covers import hd
G=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_hd')
def mesh(nv,key=0xdf55fd95):
    M,_=read('plants/e.bin'); return max((m for m in M.values() if m['vs']==0x7e5d0e14 and m['T'][0]==key and m['nv']==nv),key=lambda m:m['n'])
def crown(m):
    c=lambda j:m['V'][j-76]; a=m['s0']; p=m['s1'][:,:8].copy().view('<i2')/32767.; o=np.stack([a[:,6],a[:,5],a[:,4]],1)/255.*2-1; P=p[:,:3]*c(120)[1]+c(120)[0]+o*(a[:,8:12].copy().view('<f4')[:,0]*p[:,3])[:,None]; uv=np.stack([a[:,0],a[:,3]],1)/255.
    r=P-c(212)[:3]; l=np.linalg.norm(r,axis=1); return P,uv,r/l[:,None]+c(106)[:3],np.minimum(np.maximum(np.minimum(l/c(212)[3],1)*c(119)[0]+c(119)[1],c(119)[2]),1)
def soft(P,L,a0=.24,a1=.26,b=.74,e=.16,lo=.03,hi=.86):   # доля солнца: по стороне кроны (к солнцу или от него), у ствола плавно; то же считает crownlit.h
    h=np.hypot(L[0],L[1])+1e-4; d=P[:,:2]; k=(d@L[:2])/h/np.sqrt((d*d).sum(1)+e*e); return np.clip(a0+a1*L[2]+b*h*k,lo,hi)
def raster(P,uv,at,tex,eye,at_z,W,H,span,ss=2):
    W*=ss; H*=ss; f=np.array([0,0,at_z])-eye; f=f/np.linalg.norm(f); r=np.cross(f,[0,0,1.]); r/=np.linalg.norm(r); u=np.cross(r,f); q=P-eye; z=q@f; x=(q@r/z/span*.5*H/W+.5)*W; y=(.5-q@u/z/span*.5)*H; Z=np.full((H,W),1e9); O=np.zeros((H,W,at.shape[1]+2)); T=tex.shape[0]
    for t in np.arange(len(P)).reshape(-1,4)[:,[3,2,0,3,1,2]].reshape(-1,3):
        X,Y=x[t],y[t]; d=(Y[1]-Y[2])*(X[0]-X[2])+(X[2]-X[1])*(Y[0]-Y[2])
        if abs(d)<1e-6 or z[t].min()<.1: continue
        x0,x1=max(int(X.min()),0),min(int(X.max())+1,W); y0,y1=max(int(Y.min()),0),min(int(Y.max())+1,H)
        if x0>=x1 or y0>=y1: continue
        gx,gy=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); a=((Y[1]-Y[2])*(gx-X[2])+(X[2]-X[1])*(gy-Y[2]))/d; b=((Y[2]-Y[0])*(gx-X[2])+(X[0]-X[2])*(gy-Y[2]))/d; w=np.stack([a,b,1-a-b],-1); k=w.min(-1)>=0
        w=w/z[t]; iz=w.sum(-1); w/=iz[...,None]; zz=1/iz; U=w@uv[t]; tx=tex[np.clip((U[...,1]*T).astype(int),0,T-1),np.clip((U[...,0]*T).astype(int),0,T-1)]; k&=(tx[...,3]>.5)&(zz<Z[y0:y1,x0:x1]); Z[y0:y1,x0:x1][k]=zz[k]; O[y0:y1,x0:x1][k]=np.concatenate([w@at[t],U],-1)[k]
    return Z.reshape(H,W),O
def show(m,sun,elev,mode,dist=9.,eyez=1.7,at_z=5.5,W=430,H=900,span=.62,sunc=(1.55,1.45,1.15),amb=(.42,.5,.62),K=None,half=1.55):
    P,uv,N,ao=crown(m); e=np.radians(elev); s=np.radians(sun); L=np.array([np.cos(e)*np.sin(s),-np.cos(e)*np.cos(s),np.sin(e)]); nl=np.clip(N@L,0,1); R=np.quantile(np.hypot(P[:,0],P[:,1]),.8); n=N/np.linalg.norm(N,axis=1)[:,None]; am=(.62+.38*n[:,2])*ao
    if mode==2: nl=nl*soft(P,L,*(K or ()))
    tex=np.asarray([t for t in hd(0xdf55fd95,G) if t.shape[1]==1024][0]).astype(np.float32); tex=tex/(255. if tex.max()>2 else 1); eye=np.array([0,-dist,eyez]); Z,O=raster(P,uv,np.concatenate([P,nl[:,None],am[:,None]],1),tex,eye,at_z,W,H,span); T=tex.shape[0]; sh=np.ones(Z.shape)
    if mode==0:
        p=O[...,:3]; top=P[:,2].max()
        for a in np.radians([20,50,80,110,140,170]):
            nr=np.array([np.cos(a),np.sin(a)]); tg=np.array([-nr[1],nr[0]]); dn=L[:2]@nr; t=-(p[...,:2]@nr)/(dn if abs(dn)>1e-4 else 1e-4); q=p+L*t[...,None]; v=q[...,2]/top; hw=half*np.clip(np.minimum(v*9,(1-v)*2.2),0,1)**.6; sh*=~((t>.12)&(v>.04)&(v<1)&(np.abs(q[...,:2]@tg)<hw))
    c=tex[np.clip((O[...,-1]*T).astype(int),0,T-1),np.clip((O[...,-2]*T).astype(int),0,T-1),:3]; o=c*(np.array(amb)*O[...,4:5]+np.array(sunc)*(O[...,3]*sh)[...,None])*2*.75; o[Z>1e8]=(.62,.7,.82); o=np.clip(o,0,1); return Image.fromarray((o*255).astype(np.uint8)).resize((W,H),Image.LANCZOS)
if __name__=='__main__':
    if len(sys.argv)<4:
        m=mesh(int(sys.argv[2]) if len(sys.argv)>2 else 356); V=[(-70,35),(-20,40),(60,60),(160,35)]; far=float(os.environ.get('D','9')); I=[show(m,q,e,k,W=300,H=760,span=float(os.environ.get('SPAN','.42')),dist=far,at_z=float(os.environ.get('Z','5.5')),half=float(os.environ.get('HALF','1.55'))) for q,e in V for k in (0,int(os.environ.get('M','2')))]
        o=Image.new('RGB',(300*len(I),760)); [o.paste(i,(300*j,0)) for j,i in enumerate(I)]; o.save(sys.argv[1],quality=92); sys.exit()
    m=mesh(int(sys.argv[2]) if len(sys.argv)>2 else 356); s,e=[float(x) for x in (sys.argv[3:5] or (-70,35))]; I=[show(m,s,e,k) for k in range(3)]; o=Image.new('RGB',(sum(i.width for i in I),I[0].height)); x=0
    for i in I: o.paste(i,(x,0)); x+=i.width
    o.save(sys.argv[1],quality=92)
