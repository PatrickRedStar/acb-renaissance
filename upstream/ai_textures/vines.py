"""Атлас GEN_Plants_01A (924c53e2) — плющ на стенах и перилах всего города. Каждый лист считается по точкам: форма, жилки, выпуклость, глянец, тень на нижних. vines.py [save] -> показ S/vines.jpg; рельеф пишется в пару, если она есть"""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from PIL import Image; from covers import hd,M; from ezio import gs,nz
K='924c53e2'; W,H=2048,4096; S='/tmp/acb-graphics-lab/'; R=np.random.default_rng(5); sm=lambda x,a,b: np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1))
C=np.zeros((H,W,3),np.float32); A=np.zeros((H,W),np.float32); Z=np.zeros((H,W),np.float32); N1=nz((1024,1024),1.2,4,1); N2=nz((1024,1024),10,40,2); N3=nz((1024,1024),2.5,8,3)
def put(cx,cy,rad,fn):      # fn(x,y) в долях rad -> цвет, прозрачность, высота; 2x2 пробы на точку
    x0,x1,y0,y1=int(max(cx-rad*1.15,0)),int(min(cx+rad*1.15,W)),int(max(cy-rad*1.15,0)),int(min(cy+rad*1.15,H)); 
    if x1-x0<4 or y1-y0<4: return
    y,x=np.mgrid[y0*2:y1*2,x0*2:x1*2]; c,a,h=fn(((x+.5)/2-cx)/rad,((y+.5)/2-cy)/rad); q=lambda v: v.reshape(y1-y0,2,x1-x0,2,-1).mean((1,3)); a2=q(a)[...,0]; c2=q(c*a[...,None])/np.maximum(a2,1e-4)[...,None]; h2=q(h*a)[...,0]/np.maximum(a2,1e-4); s=(slice(y0,y1),slice(x0,x1))
    sh=np.roll(np.roll(np.pad(a2,8),int(rad*.05)+2,0),int(rad*.04)+1,1); sh=gs(sh.astype(np.float32),rad*.045+1)[8:-8,8:-8]; C[s]*=(1-.55*np.clip(sh,0,1)*A[s])[...,None]      # тень на том, что под листом
    C[s]=C[s]*(1-a2[...,None])+c2*a2[...,None]; Z[s]=Z[s]*(1-a2)+(h2*rad+Z[s].max()*.0+rad*.10)*a2; A[s]=np.maximum(A[s],a2)
def shade(h,rad):      # мягкий свет по рельефу листа: основной свет даст игра
    gx,gy=np.gradient(h,axis=1),np.gradient(h,axis=0); k=2*rad; nx,ny=-gx*k,-gy*k; n=1/np.sqrt(1+nx*nx+ny*ny); l=(nx*-.42+ny*-.55+.72)*n; sp=np.clip((nx*-.25+ny*-.33+.91)*n,0,1)**26; return .60+.52*np.clip(l,0,1.2),sp
def tex(n,x,y,k,o):
    X,Y=x*k+o[0],y*k+o[1]; i,j=np.floor(X).astype(int),np.floor(Y).astype(int); u,v=X-i,Y-j; g=lambda a,b: n[(j+b)%1024,(i+a)%1024]; return (g(0,0)*(1-u)+g(1,0)*u)*(1-v)+(g(0,1)*(1-u)+g(1,1)*u)*v
def ivyleaf(a,L,col,seed,lob=1.,dead=0.):
    r=np.random.default_rng(seed); ca,sa=np.cos(a),np.sin(a); T=[0,.98*lob+r.normal(0,.05),-.98*lob+r.normal(0,.05),1.95+r.normal(0,.06),-1.95+r.normal(0,.06)]; G=[1.,.74+r.normal(0,.05),.74+r.normal(0,.05),.46,.46]; o=r.integers(0,1024,2); bend=r.normal(0,.12); tone=r.normal(0,1)
    def f(x,y):
        u=(x*ca+y*sa)+.42; v=(-x*sa+y*ca); v=v+bend*u*u; rho=np.hypot(u,v)+1e-6; th=np.arctan2(v,u); sc=1.42; ta=np.abs(th); q=np.where(th>0,1.,-1.)      # контур плюща: широкие лопасти, неглубокие вырезы; к концам лопастей остро, во вырезах плавно
        e=np.zeros(rho.shape)
        for side in (1,-1):
            KT=np.array([0,.46,abs(T[1] if side>0 else T[2]),1.48,abs(T[3] if side>0 else T[4]),2.62,np.pi+.02]); KR=np.array([1.,.67*(2-lob),.86*(G[1] if side>0 else G[2])/.74,.62,.66,.46,.10]); m=q==side; x_=ta[m]; ii=np.clip(np.searchsorted(KT,x_,side='right')-1,0,len(KT)-2); f_=(x_-KT[ii])/(KT[ii+1]-KT[ii]); a_,b_=KR[ii],KR[ii+1]; pk=a_>b_; w_=np.where(pk,1-(1-(1-f_)**1.45),f_**1.45); e[m]=np.where(pk,b_+(a_-b_)*w_,a_+(b_-a_)*w_)
        e=e*(1+.010*np.sin(th*31+seed)+.008*tex(N2,x,y,200,o))*sc*.72; al=sm(e-rho,-.004,.010)
        D=np.full(rho.shape,9.); V2=np.full(rho.shape,9.)
        near=np.full(rho.shape,9.); M1=np.zeros(rho.shape)
        for t,g in zip(T,G):
            p=rho*np.cos(th-t); q=rho*np.sin(th-t); le=g*sc*.72; an=np.abs(np.angle(np.exp(1j*(th-t)))); f1=sm(1-p/le,0,.35)*(p>0); M1=np.maximum(M1,np.exp(-(q/(.0125*(1.35-np.clip(p/le,0,1))))**2)*f1); D=np.minimum(D,np.where(p>0,np.abs(q)/.016,9)); aq=np.abs(q); sv=(p-.80*aq-.35*aq*aq)/.150+.23*np.sign(q)+.37*t; dv=np.abs(sv%1-.5)*.150*.78; ok=(an<near)&(p>.03); near=np.where(ok,an,near); V2=np.where(ok,.058-dv,V2)
        m1=M1; fd=sm(e-rho,.0,.10); m2=np.exp(-(V2/.0052)**2)*(1-m1)*fd; h=.030*(1-np.exp(-D*.22))+.010*np.sin(np.clip(V2,0,.058)/.058*np.pi*.5)*fd-.045*(rho/np.maximum(e,.1))**4-.05*rho**2+.0006*tex(N3,x,y,330,o)+.010*tex(N2,x,y,90,o); l,sp=shade(h.astype(np.float32),L)
        b=np.array(col,np.float32)*(1+.10*tone); g=b[None,None]*(1+.09*tex(N2,x,y,120,o)+.025*tex(N1,x,y,520,o))[...,None]; vein=np.array([1.55,1.42,1.30])*b+np.array([26,24,12]); g=g*(1-(m1*.80+m2*.42)[...,None])+vein*(m1*.80+m2*.42)[...,None]; ed=np.exp(-((e-rho)/.05)**2); g*=(1-.16*ed)[...,None]; g+=np.array([26,16,-4])*(ed*np.clip(tex(N2,x,y,210,o)-.3,0,1.5))[...,None]
        br=np.clip(tex(N3,x,y,150,o)-1.9,0,1)[...,None]; g=g*(1-br)+np.array([88,66,34])*br; g=g*l[...,None]+np.array([205,220,215])*(sp*.30*(1-dead))[...,None]; return g,al,h
    return f
def ovate(a,L,col,seed):
    r=np.random.default_rng(seed); ca,sa=np.cos(a),np.sin(a); o=r.integers(0,1024,2); bend=r.normal(0,.16); tone=r.normal(0,1)
    def f(x,y):
        u=(x*ca+y*sa)*.5+.5; v=(-x*sa+y*ca)*.5+bend*(u-.5)**2-bend*.12; uu=np.clip(u,0,1); w=.31*np.sin(np.pi*uu**.72)**.86*(1-.10*uu); w=w*(1+.035*np.abs(((u*19)%1)*2-1)); al=sm(w-np.abs(v),-.003,.007)*(u>0)*(u<1); D=np.abs(v)/(.011*(1.3-uu)); s=((u-.62*np.abs(v))/.095)%1; V2=np.abs(s-.5)*.095; m1=np.exp(-D**2*.7); m2=np.exp(-((.0475-V2)/.0045)**2)*(1-m1)*sm(w-np.abs(v),.0,.05)
        h=.034*(1-np.exp(-D*.16))+.011*np.sin(V2/.0475*np.pi*.5)-.10*(np.abs(v)/np.maximum(w,.02))**3*.4-.05*(u-.4)**2+.0006*tex(N3,x,y,330,o)+.008*tex(N2,x,y,90,o); l,sp=shade(h.astype(np.float32),L); b=np.array(col,np.float32)*(1+.08*tone); g=b[None,None]*(1+.08*tex(N2,x,y,120,o)+.025*tex(N1,x,y,520,o))[...,None]; vein=b*1.45+np.array([22,22,10]); k=(m1*.78+m2*.42)[...,None]; g=g*(1-k)+vein*k; return g*l[...,None]+np.array([205,220,210])*(sp*.28)[...,None],al,h
    return f
def stem(P,w,col):      # ветка по точкам: цилиндр с корой
    P=np.array(P,float); t=np.linspace(0,len(P)-1,len(P)*60); i=np.minimum(t.astype(int),len(P)-2); f=(t-i)[:,None]; f=f*f*(3-2*f); q=P[i]*(1-f)+P[i+1]*f; q=q+np.stack([np.sin(t*7.1),np.cos(t*5.3)],1)*w*.45; x0,y0=np.maximum(q.min(0)-w*2,0).astype(int); x1,y1=np.minimum(q.max(0)+w*2+1,[W,H]).astype(int); y,x=np.mgrid[y0:y1,x0:x1].astype(np.float32); d=np.full(x.shape,1e9,np.float32); sg=np.zeros(x.shape,np.float32)
    for a,b in zip(q[:-1],q[1:]):
        lx,ly=int(max(min(a[0],b[0])-w*2-x0,0)),int(max(min(a[1],b[1])-w*2-y0,0)); hx,hy=int(max(a[0],b[0])+w*2-x0)+1,int(max(a[1],b[1])+w*2-y0)+1; X,Y=x[ly:hy,lx:hx],y[ly:hy,lx:hx]; v=b-a; L2=v@v+1e-9; k=np.clip(((X-a[0])*v[0]+(Y-a[1])*v[1])/L2,0,1); dx,dy=X-a[0]-k*v[0],Y-a[1]-k*v[1]; e=np.hypot(dx,dy); m=e<d[ly:hy,lx:hx]; d[ly:hy,lx:hx][m]=e[m]; sg[ly:hy,lx:hx][m]=((dx*v[1]-dy*v[0])/np.sqrt(L2))[m]
    a=np.clip(w-d+.5,0,1); z=np.sqrt(np.clip(1-(d/w)**2,0,1)); s=(slice(y0,y1),slice(x0,x1)); n=nz((1024,1024),1.5,5,9)[(y%1024).astype(int),(x%1024).astype(int)]; g=np.array(col,np.float32)*(.45+.65*z+.10*n-.18*sg/w)[...,None]; C[s]=C[s]*(1-a[...,None])+g*a[...,None]; Z[s]=Z[s]*(1-a)+(z*w)*a; A[s]=np.maximum(A[s],a)
k=W/1100.
LV=[(862,1205,130),(727,1243,95),(705,1357,85),(838,1380,120),(920,1365,120),(940,1292,62),(757,1458,92),(840,1520,125),(932,1470,68),(1055,1483,85),(647,1535,72),(728,1540,92),(1027,1558,78),(917,1580,115),(688,1620,78),(665,1672,78),(803,1645,100),(895,1645,98),(828,1738,120),(945,1710,102),(1010,1780,85),(715,1815,110),(875,1838,125),(992,1870,90),(915,1930,110),(700,1950,102),(815,2010,115),(770,2075,110),(870,2100,120),(1062,2015,75),(1055,2145,88),(752,2160,95)]
ST=[[(860,1118),(853,1240),(845,1420),(855,1560),(828,1700),(835,1900),(830,2192)],[(712,1180),(733,1280),(740,1440),(765,1610),(815,1700)],[(915,1250),(930,1440),(928,1530),(905,1650),(905,1800),(880,1960),(840,2080)],[(672,1560),(690,1720),(722,1860),(742,1980),(775,2192)],[(975,1700),(992,1850),(1030,1980),(1058,2150)]]
def strand(dy,col,cs,dead):
    for p in ST: stem([(x*k,(y+dy)*k) for x,y in p],5.2,cs)
    pts=np.array([q for p in ST for a,b in zip(p[:-1],p[1:]) for q in [(a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t) for t in np.linspace(0,1,12)]])
    for i,(x,y,d) in enumerate(LV): j=np.argmin((pts[:,0]-x)**2+(pts[:,1]-(y-d*.30))**2); p=pts[j]; stem([(p[0]*k,(p[1]+dy)*k),((p[0]*.5+x*.5)*k,((p[1]+y-d*.3)*.5+dy-4)*k),(x*k,(y-d*.12+dy)*k)],3.2,cs)
    for i in np.argsort([-y for _,y,_ in LV]):
        x,y,d=LV[i]; r=np.random.default_rng(100+i); j=np.argmin(np.abs(pts[:,1]-y)+.3*np.abs(pts[:,0]-x)); o=np.clip((x-pts[j,0])/60,-1,1); a=np.pi/2-o*.75+r.normal(0,.28); put(x*k,(y+dy)*k,d*.66*k,ivyleaf(a,d*.66*k,np.array(col)*r.uniform(.84,1.16)*np.array([r.uniform(.92,1.12),1,r.uniform(.85,1.1)]),100+i,r.uniform(.92,1.08),dead))
o=hd(int(K,16),'gfx/hd_was' if os.path.exists(f'gfx/hd_was/{K}.tex') else 'gfx/hd')[0].astype(np.float32); up=lambda a,m=Image.BICUBIC: np.asarray(Image.fromarray(a).resize((W,H),m)); oa=up(o[...,3]); oc=np.dstack([up(o[...,i]) for i in range(3)])
def mean(b): s=tuple(slice(int(b[i]*(H,W)[i//2]),int(b[i+1]*(H,W)[i//2])) for i in(0,2)); m=oa[s]>140; return oc[s][m].mean(0)
gr,dk,br=mean((.5,1,.56,1)),mean((0,.5,.56,1)),mean((.64,1,0,.44)); gr0,dk0,br0=gr,dk,br; gr,dk,br=gr*np.array([.66,.72,.70]),dk*.85,br*np.array([.74,.80,.74]); print('средний цвет: плющ',gr.round(),'сухой',dk.round(),'ветка',br.round())
# крупный лист, черешок, цветок, ягоды: контур без лесенки, цвет с подчёркнутыми жилками и мелкой фактурой
sa_=gs(np.clip(oa,0,255),7.); keep=np.zeros((H,W),bool); keep[:int(.64*H),:int(.50*W)]=True; al=np.clip((sa_-118)/22,0,1)*keep; L=oc.mean(2); f=gs(L,1.5)-gs(L,9); n=nz((H,W),1.2,4,21)*.012+nz((H,W),12,50,22)*.04; C[keep]=np.clip(gs3:=np.dstack([gs(oc[...,i],1.6) for i in range(3)])*(1+n)[...,None]+f[...,None]*.9,0,255)[keep]; A[keep]=al[keep]; Z[keep]=(gs(L,2.5)*.10)[keep]
strand(0,gr*1.04,(96,84,52),0.); strand(-1100,dk*1.04,(70,60,46),1.)
stem([(250*k,1420*k),(205*k,1600*k),(215*k,1760*k),(200*k,1950*k),(260*k,2170*k)],5,(92,104,50)); stem([(270*k,1500*k),(330*k,1640*k),(300*k,1800*k),(350*k,1960*k)],4,(92,104,50))
for i,(x,y,d,a) in enumerate([(280,1478,150,-1.2),(203,1545,130,-1.9),(88,1605,150,3.0),(318,1580,150,.35),(108,1740,125,2.8),(205,1650,120,1.6),(392,1692,112,.45),(330,1730,100,1.4),(212,1765,110,1.8),(272,1782,110,-.4),(112,1897,125,2.95),(204,1868,110,1.5),(288,1862,125,.7),(352,1877,95,-.1),(200,1950,100,1.7),(338,1968,100,1.5),(410,1972,105,.35),(168,2070,90,2.5),(240,2060,120,1.2),(268,2158,85,1.5)]): r=np.random.default_rng(300+i); put(x*k,y*k,d*.56*k,ovate(a+r.normal(0,.12),d*.56*k,br*r.uniform(.88,1.14),300+i))
# цвет под прозрачным: растекание, чтобы мипы не темнели по краю
F=C.copy(); w=A.copy()
for s in (4,16,64):
    g=np.dstack([gs(C[...,i]*A,s) for i in range(3)]); q=gs(A,s); m=(A<.5)&(w<.5)&(q>.01); F[m]=(g/np.maximum(q,1e-3)[...,None])[m]; w[m]=1
F[w<.5]=gr
for b,m0 in (((.5,1,.56,1),gr0),((0,.5,.56,1),dk0),((.64,1,0,.44),br0)):
    q=tuple(slice(int(b[i]*(H,W)[i//2]),int(b[i+1]*(H,W)[i//2])) for i in(0,2)); kf=np.clip(m0*.92/C[q][A[q]>.5].mean(0),.6,1.5); C[q]*=kf; F[q]*=kf
O=np.dstack([np.where(A[...,None]>.5,C,F),A*255]).clip(0,255); print('непрозрачного было %.3f стало %.3f'%((oa>128).mean(),(A>.5).mean()))
bg=np.array([120,90,140.]); Image.fromarray((O[...,:3]*A[...,None]+bg*(1-A[...,None])).astype(np.uint8)).resize((1100,2200),Image.LANCZOS).save(S+'vines.jpg',quality=92); Image.fromarray((O[...,:3]*A[...,None]+bg*(1-A[...,None])).astype(np.uint8)).crop((1100,2100,2048,3000)).save(S+'vines_c.jpg',quality=92)
np.save(S+'vines_o.npy',O.astype(np.uint8)); np.save(S+'vines_z.npy',Z.astype(np.float32))
