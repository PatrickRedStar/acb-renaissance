"""Правая часть текстуры кустов GEN_Bushes_01A (35783006): соцветие, цветок, ветка с листьями, пучок травы. Родные 256 точек увеличены в кляксы, поэтому рисуем заново по тем же местам и цветам.
bushside.py [save] — превью S/bush2.jpg; save пишет gfx/hd (прежний файл в gfx/hd_was)"""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from cmpmean import dds
from PIL import Image,ImageDraw,ImageFilter
K='35783006'; N=2048; Q=2; Z=N*Q; S='/tmp/acb-graphics-lab/'
p=f'gfx/hd_was/{K}.tex'; p=p if os.path.exists(p) else f'gfx/hd/{K}.tex'; b=open(p,'rb').read(); A=np.asarray(dds(N,N,b'DXT5',b[20:20+N*N])).astype(np.uint8); al=A[...,3]>128
def box(x0,y0,x1,y1):      # где на самом деле лежит деталь в области
    m=al[int(y0*N):int(y1*N),int(x0*N):int(x1*N)]; ys,xs=np.nonzero(m); return xs.min()/N+x0,ys.min()/N+y0,xs.max()/N+x0,ys.max()/N+y0
def tone(x0,y0,x1,y1): m=al[int(y0*N):int(y1*N),int(x0*N):int(x1*N)]; return A[int(y0*N):int(y1*N),int(x0*N):int(x1*N),:3][m].astype(float).mean(0)
im=Image.fromarray(A[...,:3]).resize((Z,Z),Image.BICUBIC); M=Image.fromarray(A[...,3]).resize((Z,Z),Image.BICUBIC); D,E=ImageDraw.Draw(im),ImageDraw.Draw(M); r=np.random.default_rng(5); X=int(.662*Z)
import flora; from flora import c3,leaf,petal,flower; flora.pen(D,E,r)
B=dict(cl=box(.662,0,.80,.18),fl=box(.80,0,1,.19),sp=box(.67,.192,1,.618),gr=box(.665,.62,1,1)); T={k:tone(*v) for k,v in B.items()}; print({k:np.round(v,3).tolist() for k,v in B.items()},{k:v.round().tolist() for k,v in T.items()})
# прежнее стираем: цвет остаётся подложкой, прозрачность — ноль
E.rectangle([X,0,Z,Z],fill=0)
for k,v in B.items(): x0,y0,x1,y1=[int(q*Z) for q in v]; D.rectangle([x0-30,max(y0-30,0),min(x1+30,Z),min(y1+30,Z)],fill=c3(T[k],.8))
x0,y0,x1,y1=[q*Z for q in B['fl']]; flower((x0+x1)/2,(y0+y1)/2,min(x1-x0,y1-y0)*.52,T['fl']*1.12,n=6,a0=.05,wd=.46)
x0,y0,x1,y1=[q*Z for q in B['cl']]; cx=(x0+x1)/2; w=(x1-x0)/2; yt=y0+(y1-y0)*.24
for s,f in ((9,.55),(6,.95)): D.line([(cx,0),(cx,y0+(y1-y0)*.55)],fill=c3((96,120,62),f),width=int(s*Q/2)); 
E.line([(cx,0),(cx,y0+(y1-y0)*.55)],fill=255,width=9*Q//2)
cy=(yt+y1)/2; h=(y1-yt)/2; P=[(cx+w*.80*d*np.cos(a)+r.normal(0,w*.05),cy+h*.80*d*np.sin(a)+r.normal(0,h*.05),d) for a,d in ((i*2.39996+.4,np.sqrt((i+.35)/15)) for i in range(15))]      # рыхлое соцветие: сплошной шар издали читался кляксой
for x,y,d in P: D.line([(cx,cy-h*.6),(x,y)],fill=c3((96,120,62),.75),width=3*Q//2); E.line([(cx,cy-h*.6),(x,y)],fill=255,width=3*Q//2)
for i in range(7): a_=r.uniform(0,6.28); leaf(cx+w*.35*np.cos(a_),cy+h*.35*np.sin(a_),a_,w*.55,w*.17,np.array([84,104,50.])*r.uniform(.6,1.),veins=2)
for x,y,d in sorted(P,key=lambda q:-q[2]): flower(x,y,w*r.uniform(.15,.215),T['cl']*r.uniform(.72,1.38),n=5,a0=r.uniform(0,1.2),wd=.74)
x0,y0,x1,y1=[q*Z for q in B['sp']]; H=y1-y0; G=T['sp']; st=[(x0+(x1-x0)*(.50+.07*np.sin(t*4.2)),y0+H*(.03+.86*t)) for t in np.linspace(0,1,40)]      # стебель сверху вниз
sx=lambda t:st[int(np.clip(t*39,0,39))]
for wd,f in ((11,.5),(7,.95)): D.line(st,fill=c3((104,92,52),f),width=wd*Q//2)
E.line(st,fill=255,width=11*Q//2); n=0
for t in np.linspace(.95,.04,11):
    for sd in (-1,1):
        x,y=sx(t); t_=t+sd*.022; x,y=sx(t_); a=np.pi/2-sd*r.uniform(.95,1.5)*(1.0-.3*t); L=(x1-x0)*r.uniform(.33,.44)*(1-.33*t); px,py=x+np.cos(a)*L*.16,y+np.sin(a)*L*.16; D.line([(x,y),(px,py)],fill=c3((110,112,56)),width=5*Q//2); E.line([(x,y),(px,py)],fill=255,width=5*Q//2); g=G*r.uniform(.78,1.22)*np.array([r.uniform(.94,1.12),1,r.uniform(.85,1.05)]); leaf(px,py,a+r.normal(0,.12),L,L*r.uniform(.42,.52),g,veins=6,wave=.012,tip=1.45,bend=r.normal(0,.12)); n+=1
x,y=sx(1); leaf(x,y,np.pi/2,(x1-x0)*.27,(x1-x0)*.14,G*1.1,veins=5,wave=.03)
x0,y0,x1,y1=[q*Z for q in B['gr']]; cx=(x0+x1)/2; H=y1-y0; W=(x1-x0)/2; g0=T['gr']
for i in range(46):      # травинки веером вниз, сужаются к концу
    f=r.uniform(-1,1); L=H*r.uniform(.45,1.0)*(1-.28*abs(f)); u=np.linspace(0,1,30); bx=cx+W*.10*f+W*1.22*f*u**.62*(L/H)**.6+W*.05*np.sin(u*3+i)*u; by=y0+L*(u*(1-.10*abs(f))+.06*abs(f)*u*u); wd=(6.4+4.0*r.random())*Q/2*(1-u)**.65+1.2; g=g0*r.uniform(.8,1.45)*np.array([r.uniform(.72,1.1),1.08,1.25]); nx,ny=np.gradient(by),-np.gradient(bx); q=np.hypot(nx,ny); nx,ny=nx/q,ny/q; l=list(zip(bx+nx*wd,by+ny*wd)); m=list(zip(bx,by)); e=list(zip(bx-nx*wd,by-ny*wd))
    D.polygon([(x+5,y+3) for x,y in l+e[::-1]],fill=c3(g,.4)); D.polygon(l+m[::-1],fill=c3(g,1.12)); D.polygon(e+m[::-1],fill=c3(g,.8)); E.polygon(l+e[::-1],fill=255)
E.rectangle([X-60,0,X-1,Z],fill=None); R=np.dstack([np.asarray(im.resize((N,N),Image.BOX)),np.asarray(M.resize((N,N),Image.BOX))]); xc=int(.662*N); R[:,:xc]=A[:,:xc]
# цвет под прозрачным: ближайшие непрозрачные точки, иначе на дальних уровнях будет кайма
a=R[...,3:]/255.; c=R[...,:3]*a; k=a.copy(); im2=R[...,:3].astype(float); F=lambda q,s:np.dstack([np.asarray(Image.fromarray(q[...,i].astype(np.float32)).resize((N//s,N//s),Image.BOX).resize((N,N),Image.BILINEAR)) for i in range(q.shape[2])])
fill=None
for s in (64,16,4): cc,kk=F(c,s),F(k,s); v=cc/np.maximum(kk,1e-3); ok=np.clip(kk*20,0,1); fill=v*ok+(fill if fill is not None else T['sp'])*(1-ok)
new=im2*(a>.02)+fill*(a<=.02); sel=np.arange(N)>=xc; O=R.copy(); O[:,sel,:3]=np.clip(new,0,255).astype(np.uint8)[:,sel]
print('непрозрачно справа: было %.3f, стало %.3f'%(al[:,xc:].mean(),(O[:,xc:,3]>128).mean()))
bg=np.array([60,60,90.]); vw=lambda q:(q[...,:3]*(q[...,3:]/255.)+bg*(1-q[...,3:]/255.)).astype(np.uint8)[:,xc:]; w=N-xc; pv=Image.new('RGB',(2*w+10,N)); pv.paste(Image.fromarray(vw(A)),(0,0)); pv.paste(Image.fromarray(vw(O)),(w+10,0)); pv.save(S+'bush2.jpg',quality=92); np.save(S+'bush2.npy',O)

if 'save' in sys.argv:
    os.makedirs('gfx/hd_was',exist_ok=True)
    if not os.path.exists(f'gfx/hd_was/{K}.tex'): shutil.copy2(f'gfx/hd/{K}.tex',f'gfx/hd_was/{K}.tex')
    base=(A[...,3]>128)[:,xc:].mean(); d=[]; w=N; q=O.astype(np.float32); old=20; src=open(f'gfx/hd_was/{K}.tex','rb').read(); m=struct.unpack_from('<I',src,16)[0]
    for l in range(m):      # левая половина — прежние байты уровней: листья уже настроены; меняем только правые блоки
        sz=max(w//4,1)**2*16; lv=bytearray(src[old:old+sz]); old+=sz
        if w>=8:
            t=io.BytesIO(); u=q.copy(); 
            if l: a0=(O[:,xc:,3]>128).mean(); k_=1.0; z=u[:,int(np.ceil(.662*w)):,3]; k_=next((k for k in np.linspace(1,2.4,29) if (z*k>128).mean()>=a0*.98),2.4); u[:,int(.662*w):,3]=np.clip(u[:,int(.662*w):,3]*k_,0,255)      # доля непрозрачного не тает вдали
            Image.fromarray(u.round().clip(0,255).astype(np.uint8)).save(t,'DDS',pixel_format='DXT5'); e=t.getvalue()[128:]; bw=w//4; x=int(np.ceil(xc/N*bw))
            for y in range(bw): lv[(y*bw+x)*16:(y+1)*bw*16]=e[(y*bw+x)*16:(y+1)*bw*16]
        d.append(bytes(lv)); w=max(w//2,1); q=q.reshape(q.shape[0]//2,2,q.shape[1]//2,2,4).mean((1,3)) if q.shape[0]>1 else q
    b=src[:20]+b''.join(d); assert len(b)==len(src); p=f'gfx/hd/{K}.tex'; open(p+'.tmp','wb').write(b); os.replace(p+'.tmp',p); print('записано',len(b))
