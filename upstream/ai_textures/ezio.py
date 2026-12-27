"""Костюм Эцио: рельеф, цвет и блеск с настоящей фактурой. ezio.py [часть ...] [save] — без save только показ S/ezio_ЧАСТЬ.jpg (сверху было, снизу стало, свет сбоку)."""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from multiprocessing import Pool; from PIL import Image
S='/tmp/acb-graphics-lab/'
# часть: рельеф, цвет, блеск (или None), размер, материал по умолчанию, кожаные куски (доли картинки), цвет менять?
P={'down':('ed81a15c','2d2d7a5d','a96d3297',(2048,2048),'ткань',[(.52,.22,.80,.45),(.65,.84,.74,1)],1),'top':('c9b5e791','5cff3641',None,(2048,2048),'ткань',[(0,.55,1,1),(.44,.40,.70,.56)],1),
 'cape':('9e8b94b6','4e80c999',None,(2048,2048),'бархат',[],1),'cape_a':('9e8b94b6','ec919741',None,(2048,2048),'бархат',[],2),'bracer':('e6308d75','9935295c','5da5de14',(2048,2048),'металл',[(0,.90,.25,1),(.70,.80,1,1),(.80,0,1,.16)],1),'boots':('8e477e26','b09fa97d','030893cc',(2048,2048),'кожа',[],1),
 'shoulder':('0798b462','9625e1ea','cfa9abb3',(2048,1024),'кожа',[],1),'blason':('54657590','f386a3f7','c7b773d0',(2048,1024),'кожа',[],1),'pouch':('241eeec7','788c298c','dd575f89',(1024,1024),'кожа',[],1),'poutch':('1a8d8787','a44ad9e1',None,(1024,1024),'кожа',[],1),'gun':('38aa1060','fcba0433',None,(1024,1024),'металл',[],1)}
def rd(k,was=True):
    from cmpmean import dds
    p=f'gfx/hd_was/{k}.tex' if was and os.path.exists(f'gfx/hd_was/{k}.tex') else f'gfx/hd/{k}.tex'; b=open(p,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); return dds(w,h,f,b[20:20+((w+3)//4)*((h+3)//4)*(8 if f==b'DXT1' else 16)]).astype(np.float32).clip(0,255),f
def rs(a,s): return np.dstack([np.asarray(Image.fromarray(a[...,i]).resize((s[1],s[0]),Image.BICUBIC if s[0]>=a.shape[0] else Image.BOX)) for i in range(a.shape[2])]) if a.ndim==3 else np.asarray(Image.fromarray(a).resize((s[1],s[0]),Image.BICUBIC if s[0]>=a.shape[0] else Image.BOX))
def gs(a,s):
    f=np.fft.rfft2(a); return np.fft.irfft2(f*np.exp(-2*(np.pi*s)**2*(np.fft.fftfreq(a.shape[0])[:,None]**2+np.fft.rfftfreq(a.shape[1])[None]**2)),a.shape).astype(np.float32)
def gr(h): return (np.roll(h,-1,1)-np.roll(h,1,1))*.5,(np.roll(h,-1,0)-np.roll(h,1,0))*.5
def nz(sh,a,b,sd): r=np.random.default_rng(sd).standard_normal(sh).astype(np.float32); r=gs(r,a)-gs(r,b); return r/r.std()
def weave(sh,p,sd,vel=False):      # саржа: диагональный рубчик, нити чуть гуляют; бархат — ворс без рубчика
    y,x=np.mgrid[:sh[0],:sh[1]].astype(np.float32); wx,wy=nz(sh,9,40,sd)*.35,nz(sh,9,40,sd+1)*.35; x,y=x+wx*p*.12,y+wy*p*.12; k=2*np.pi/p
    if vel: h=nz(sh,.9,3.2,sd+2)*.35+nz(sh,2.5,9,sd+3)*.25
    else: h=np.cos(k*(x+y))*(.62+.38*np.cos(k*(x-y)))*.8+nz(sh,.8,2.5,sd+2)*.12
    return h*(1+.25*nz(sh,14,60,sd+4).clip(-2,2))
def leather(sh,sd):
    a=nz(sh,2.6,7,sd); b=nz(sh,6,17,sd+1); return -np.exp(-(a/.30)**2)*.75-np.exp(-(b/.16)**2)*.55+nz(sh,1,3,sd+2)*.10+.55
def metal(sh,sd):
    r=np.random.default_rng(sd).standard_normal(sh).astype(np.float32); f=np.fft.rfft2(r); fy,fx=np.fft.fftfreq(sh[0])[:,None],np.fft.rfftfreq(sh[1])[None]; o=0
    for t in (.3,1.4,2.5): c,s=np.cos(t),np.sin(t); u,v=fx*c+fy*s,-fx*s+fy*c; q=np.fft.irfft2(f*np.exp(-2*(np.pi*26*u)**2-2*(np.pi*.7*v)**2),sh); q/=q.std(); o=o-np.clip(q-1.6,0,2)*.6
    return (o+nz(sh,9,30,sd+5)*.30+nz(sh,1,3,sd+6)*.06).astype(np.float32)
def base(a):      # наклоны x/z и y/z из DXT5nm и знак оси y
    x,y=a[...,3]*a[...,0]/255/127.5-1,a[...,1]/127.5-1; z=np.sqrt(np.clip(1-x*x-y*y,.05,1)); p,q=-x/z,-y/z; fx,fy=np.fft.fftfreq(p.shape[1])[None],np.fft.fftfreq(p.shape[0])[:,None]; A,B=np.fft.fft2(p-p.mean()),np.fft.fft2(q-q.mean()); return x/z,y/z,(1 if (np.abs(fy*A-fx*B)**2).sum()<(np.abs(fy*A+fx*B)**2).sum() else -1)
def wr(k,q,f):      # .tex с мипами; q — RGBA или RGB
    d=[]; H,W=q.shape[:2]; q=q.astype(np.float32)
    while True:
        t=io.BytesIO(); Image.fromarray(q.round().clip(0,255).astype(np.uint8)).save(t,'DDS',pixel_format=f); d.append(t.getvalue()[128:])
        if q.shape[0]==1 and q.shape[1]==1: break
        a=2 if q.shape[0]>1 else 1; b=2 if q.shape[1]>1 else 1; q=q.reshape(q.shape[0]//a,a,q.shape[1]//b,b,-1).mean((1,3))
    os.makedirs('gfx/hd_was',exist_ok=True)
    if not os.path.exists(f'gfx/hd_was/{k}.tex'): shutil.copy2(f'gfx/hd/{k}.tex',f'gfx/hd_was/{k}.tex')
    p=f'gfx/hd/{k}.tex'; open(p+'.tmp','wb').write(struct.pack('<4s2I4sI',b'HD01',W,H,f.encode(),len(d))+b''.join(d)); os.replace(p+'.tmp',p)
def lit(tx,ty,sg,D,Sp,mk):
    n=np.dstack([-tx*-1,-ty*sg*-1,np.ones_like(tx)]); n/=np.linalg.norm(n,axis=2,keepdims=True); l=np.array([-.62,-.45,.64]); l/=np.linalg.norm(l); v=np.array([0,0,1.]); h=l+v; h/=np.linalg.norm(h); return (D*(.35+1.5*np.clip(n@l,0,1))[...,None]*1.5+255*(Sp/255)[...,None]*(np.clip(n@h,0,1)**22)[...,None]*1.1).clip(0,255).astype(np.uint8)
def one(t):
    name,save=t; kn,kd,ks,sh,mat,lea,chd=P[name]; sd=abs(hash(kn))%1000 if 0 else int(kn[:3],16); N,_=rd(kn); D0,fd=rd(kd); Dk=D0[...,:3]; bx,by,sg=base(N); f=sh[0]/N.shape[0]; bx,by=rs(bx.astype(np.float32),sh),rs(by.astype(np.float32),sh); D=rs(Dk,sh).clip(0,255); L=D.mean(2)/255; sg=-1; lg=np.log(L+.03); u=sh[1]/2048
    Sp=rs(rd(ks)[0][...,:3].mean(2),sh) if ks else L*90; mx,mn=D.max(2),D.min(2); sat=(mx-mn)/(mx+8); y,x=np.mgrid[:sh[0],:sh[1]]; x=x/sh[1]; y=y/sh[0]
    me=gs(((sat<.2)&((Sp>105) if ks else (L>.34))&(L>.18)).astype(np.float32),3*u+1); me=np.clip(me*2.2-.6,0,1); le=np.zeros(sh,np.float32)
    if mat=='кожа': le[:]=1
    if mat=='металл': me=np.maximum(me,(sat<.25).astype(np.float32)*np.clip(L*14-.5,0,1))
    for a,b,c,d in lea: le[(x>=a)&(x<c)&(y>=b)&(y<d)]=1
    if name[:4]=='cape': me*=0
    me=gs(me,1.5); le=le*(1-me); cl=(1-me-le).clip(0,1); hp=gs(lg,.8)-gs(lg,11*u+2); hp=np.clip(hp,-.9,.9); mid=gs(lg,.8*u+.6)-gs(lg,4*u+1)
    W=weave(sh,9 if sh[0]>=2048 else 7,sd,mat=='бархат'); Q=leather(sh,sd+20); Z=metal(sh,sd+40); live=np.clip(L*30-.4,0,1); wr_=nz(sh,18,70,sd+60)*(.28 if mat=='бархат' else .30)
    h=live*(hp*2.4*u**.5+mid*1.6+cl*(W*.62+wr_*1.1)+le*(Q*1.05+wr_*1.0)+me*(Z*.55)); gx,gy=gr(h.astype(np.float32)); tx,ty=bx*1.12-gx,by*1.12-sg*gy
    m=np.sqrt(tx*tx+ty*ty); k=np.where(m>1.5,1.5/np.maximum(m,1e-6)*(1+np.log1p((m-1.5).clip(0))*.2),1); tx,ty=tx*k,ty*k; z=1/np.sqrt(1+tx*tx+ty*ty); o=np.dstack([np.full(sh,255.),(ty*z+1)*127.5,(ty*z+1)*127.5,(tx*z+1)*127.5])
    fu=1+cl*W.clip(-1.5,1.5)*(.05 if mat=='бархат' else .13)+le*(Q-.1).clip(-1,1)*.20+me*(Z.clip(-1,1)*.10)+wr_.clip(-2,2)*.03*(1-me); DS=Dk.shape[:2]; fu=rs(fu.astype(np.float32),DS); dd=Dk*fu[...,None]; dd*=Dk.mean()/max(dd.mean(),1); dl=gs(dd.mean(2),.7)-gs(dd.mean(2),2.2); dd=(dd+dl[...,None]*.5).clip(0,255)
    s2=None
    if ks: s2=(Sp*(1+1.1*hp)*(cl*.75*(1+W*.12)+le*(1.05+Q*.45)+me*(1.3+Z*.35))).clip(0,255)
    if save:
        if chd<2: wr(kn,o,'DXT5')
        wr(kd,dd,'DXT1')
        if ks: wr(ks,np.dstack([s2]*3),'DXT1')
    c=(slice(0,1024),slice(0,1024)) if name not in('bracer',) else (slice(500,1524),slice(400,1424)); D1=rs(dd.astype(np.float32),sh); A=lit(bx[c],by[c],sg,D[c],Sp[c],0); B=lit(tx[c],ty[c],sg,D1[c],(s2 if ks else Sp)[c],0); Image.fromarray(np.vstack([A,B])).save(S+f'ezio_{name}.jpg',quality=90); return name,'знак %d'%sg,'ткань %.2f кожа %.2f металл %.2f'%(cl.mean(),le.mean(),me.mean()),'наклон было %.3f стало %.3f'%(np.hypot(bx,by).mean(),np.hypot(tx,ty).mean())
def detail(k,save):      # мелкая повторяющаяся фактура верха и плаща: была «крокодилья кожа» и пятнала ткань, теперь тонкий ворс той же средней яркости
    a,f=rd(k); A=a[...,3] if f!=b'DXT1' else None; n=1024; W=weave((n,n),1024/28.44,7,k=='88acdf74'); o=a[...,:3].mean((0,1)); g=(W/W.std()*.45+nz((n,n),1,4,9)*.5)*a[...,:3].mean(2).std()*.8; q=np.clip(o+g[...,None],0,255)
    if save: wr(k,np.dstack([q,rs(A,(n,n))]) if A is not None else q,f.decode())
    return k,'фактура: разброс был %.1f стал %.1f'%(a[...,:3].mean(2).std(),q.mean(2).std())
if __name__=='__main__':
    a=[x for x in sys.argv[1:] if x!='save'] or list(P); s='save' in sys.argv
    if s or 'detail' in a: [print(*detail(k,s)) for k in ('be702374','88acdf74')]; a=[x for x in a if x!='detail']
    with Pool(5) as p:
        for r in p.imap_unordered(one,[(x,s) for x in a]): print(*r,flush=True)
