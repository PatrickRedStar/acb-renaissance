"""boughs.py ПАПКА [ключ...] — кусты и ветки, нарисованные как живые. У игры эти картинки 128-256 точек, при увеличении вышли рваные кляксы, а кора веток после прежней перекраски стала ярко-зелёной.
Веточки растут туда же, куда листва на родной картинке, и только внутри её очертаний; листья сидят на них парами: тёмный верх, светлый низ, жилка, тень на нижних. Средний цвет и густота на каждом мипе как у картинки, что стоит в игре, поэтому вдали куст не меняется."""
import io,struct,sys; sys.path.insert(0,'ai_textures')
import numpy as np, ndlite as nd
from PIL import Image
from covers import orig
from cmpmean import dds
N=2048; F=lambda *c: np.array(c,np.float32); BARK=F(84,72,56)
OLIVE=dict(up=F(79,91,55),low=F(119,125,98),young=F(101,114,64),ln=(.047,.070),wd=(.155,.215),pw=.82,under=.22,reg=1.,cx=.48,stems=([(.497,0),(.495,.07),(.488,.16),(.48,.3),(.478,.5),(.476,.72),(.474,.9)],[(.455,0),(.459,.05),(.472,.09),(.489,.13)],[(.489,.13),(.44,.24),(.39,.36),(.35,.5)],[(.486,.17),(.54,.28),(.59,.4),(.63,.52)]))
LAUREL=dict(up=F(68,86,42),low=F(98,113,70),young=F(98,118,54),ln=(.043,.064),wd=(.23,.31),pw=.74,under=.14,reg=.657,cx=.33,stems=([(.345,0),(.347,.12),(.34,.3),(.335,.5),(.33,.75)],[(.305,0),(.307,.09),(.32,.2),(.334,.3)],[(.342,.2),(.27,.33),(.21,.47)],[(.34,.24),(.41,.37),(.46,.5)]))      # справа в этом атласе цветы, лист и трава, они остаются
KEYS={0x3cc28cea:OLIVE,0x30619f18:OLIVE,0x8397ddab:OLIVE,0x35783006:LAUREL}
TWIG=(0x4428cea0,0x21c25296,0x5beb7a26)      # одна и та же голая ветка оливы
r=np.random.default_rng(11); smooth=lambda x: np.clip(x,0,1)**2*(3-2*np.clip(x,0,1))
def flow(o,cx):      # куда растёт листва: направление мазков родной картинки, знак — от развилки ветвей наружу и вниз
    A=o[...,3]/255; h,w=A.shape; gy,gx=np.gradient(nd.gaussian_filter(o[...,:3].mean(-1)*A,.7)); b=lambda q: nd.gaussian_filter(q,2.5); xx,yy,xy=b(gx*gx),b(gy*gy),b(gx*gy); th=.5*np.arctan2(2*xy,xx-yy)+np.pi/2; coh=np.sqrt((xx-yy)**2+4*xy*xy)/(xx+yy+1e-3)
    y,x=np.mgrid[:h,:w]/w; g=np.stack([x-cx,y+.12],-1); g/=np.linalg.norm(g,axis=-1,keepdims=True); d=np.stack([np.cos(th),np.sin(th)],-1); d*=np.where((d*g).sum(-1)<0,-1,1)[...,None]; d=d*coh[...,None]+.45*g; return A,d/np.linalg.norm(d,axis=-1,keepdims=True)
class Canvas:
    def __init__(s,h,w,pw): s.c=np.zeros((h,w,3),np.float32); s.a=np.zeros((h,w),np.float32); s.wh=(w,h); s.pw=pw
    def leaf(s,x,y,a,ln,wd,bend,col,under,z):
        ca,sa=np.cos(a),np.sin(a); e=np.array([[x,y],[x+ln*ca,y+ln*sa],[x+ln*ca-bend*ln*sa,y+ln*sa+bend*ln*ca]]); p=int(wd/2+12); x0,y0=np.maximum(e.min(0).astype(int)-p,0); x1,y1=np.minimum(e.max(0).astype(int)+p,s.wh)
        if x1-x0<2 or y1-y0<2: return
        Y,X=np.mgrid[y0:y1,x0:x1].astype(np.float32); c,al=s.c[y0:y1,x0:x1],s.a[y0:y1,x0:x1]
        def loc(X,Y): dx,dy=X-x,Y-y; t=(dx*ca+dy*sa)/ln; return t,dy*ca-dx*sa-bend*ln*np.clip(t,0,1)**2,.5*wd*np.sin(np.pi*np.clip(t,0,1)**s.pw)**.85
        t,q,hw=loc(X-4,Y-7); c*=(1-.42*smooth((hw+6-np.abs(q))/12)*smooth((t+.05)/.1)*smooth((1.05-t)/.1))[...,None]      # тень на том, что ниже
        t,q,hw=loc(X,Y); m=np.clip(hw-np.abs(q)+.5,0,1)*((t>0)&(t<1)); u=q/np.maximum(hw,1); f=1-.13*np.tanh(3*u)*ca-.14*smooth((np.abs(u)-.72)/.28)+.022*np.sin((t*24-np.abs(u)*2.2)*2*np.pi)*(np.abs(u)>.12)+.10*(t-.5)
        rib=np.exp(-(q/(.045*wd+.35))**2)*(1-.6*t); f=f*(1+(.05 if under else .30)*rib); g=(0 if under else 13)*np.exp(-((u+.42*np.sign(ca or 1))/.2)**2)*np.sin(np.pi*np.clip(t,0,1))**2      # лист кожистый: слабый блик вдоль верхней половины
        k=(col*f[...,None]+g[...,None])*(.50+.62*z); c+=(k-c)*m[...,None]; np.maximum(al,m,out=al)
    def twig(s,P,w0,w1,z,col=BARK):
        n=len(P)-1
        for i in range(n):
            (xa,ya),(xb,yb)=P[i],P[i+1]; w=w0+(w1-w0)*i/n; p=int(w+3); x0,y0=np.maximum([int(min(xa,xb))-p,int(min(ya,yb))-p],0); x1,y1=np.minimum([int(max(xa,xb))+p,int(max(ya,yb))+p],s.wh)
            if x1-x0<2 or y1-y0<2: continue
            Y,X=np.mgrid[y0:y1,x0:x1].astype(np.float32); dx,dy=xb-xa,yb-ya; L=np.hypot(dx,dy)+1e-6; t=np.clip(((X-xa)*dx+(Y-ya)*dy)/L**2,0,1); q=((X-xa-t*dx)*dy-(Y-ya-t*dy)*dx)/L; dist=np.hypot(X-xa-t*dx,Y-ya-t*dy); m=np.clip(w/2-dist+.5,0,1); k=col*(1+.28*np.clip(q/(w/2+.1),-1,1)+.10*np.sin(X*.9+Y*1.7))[...,None]*(.5+.6*z); s.c[y0:y1,x0:x1]+=(k-s.c[y0:y1,x0:x1])*m[...,None]; np.maximum(s.a[y0:y1,x0:x1],m,out=s.a[y0:y1,x0:x1])
def draw(o,q,mean):
    o=o.copy(); o[:,int(q['reg']*o.shape[1]):]=0; A,D=flow(o,q['cx']); h=A.shape[0]; S=N/h; M=nd.gaussian_filter(A,.6); C=Canvas(N,int(q['reg']*N),q['pw']); X1=C.wh[0]-3; at=lambda x,y: (int(np.clip(y/S,0,h-1)),int(np.clip(x/S,0,h-1)))
    for P in q['stems']:      # стволы там же, где у игры
        e=np.array(P)*N; t=np.linspace(0,len(e)-1,60); e=np.stack([np.interp(t,range(len(e)),e[:,i]) for i in (0,1)],-1); e[:,0]+=np.cumsum(r.normal(0,.6,60)); C.twig(e,30 if P[0][1]==0 else 16,7,.55)
    seen=np.zeros_like(A); mask=A>.5; n=0; ys,xs=np.nonzero(mask)
    for stage,(z0,z1,goal) in enumerate(((0,.35,.80),(.35,.7,.93),(.7,1.,.0))):
        for it in range(400 if stage<2 else 130):
            z=z0+(z1-z0)*min(it/130,1); free=mask&(seen<.5)
            if stage<2:
                if free.sum()<(1-goal)*mask.sum(): break
                fy,fx=np.nonzero(free); j=r.integers(len(fy)); py,px=fy[j],fx[j]
            else: j=r.integers(len(ys)); py,px=ys[j],xs[j]
            if stage<2 and it%4==0: seen*=0. if stage==1 and it==0 else 1.
            x,y=(px+r.random())*S,(py+r.random())*S; P=[(x,y)]; d=D[at(x,y)]; back=r.uniform(.02,.07)*N; x,y=x-d[0]*back,y-d[1]*back; P=[(x,y)]; L=r.uniform(.10,.19)*N; go=0; turn=r.normal(0,.25)
            while go<L:
                d=D[at(x,y)]; a=np.arctan2(d[1],d[0])+turn; x,y=x+np.cos(a)*12,y+np.sin(a)*12; go+=12
                if M[at(x,y)]<.25 or not (4<x<X1 and 4<y<N-4): break
                P.append((x,y))
            if len(P)<4: continue
            tone=r.normal(1,.07); warm=float(np.clip(r.normal(0,.018),-.03,.03)); step=3; m=len(P); Q=[]
            for i in range(1,m,step):
                a=np.arctan2(P[i][1]-P[i-1][1],P[i][0]-P[i-1][0]); young=smooth((i/m-.72)/.28)
                for side in ((-1,1) if i+step<m else (-1,1,0)):
                    ln=r.uniform(*q['ln'])*N*(1-.25*young)*(1 if side else 1.05); b=a+side*r.uniform(.42,.95)+r.normal(0,.10); bend=-side*r.uniform(0,.16)+r.normal(0,.04); wd=ln*r.uniform(*q['wd']); X,Y=P[i]; ok=1
                    for t in (.35,.7,.93):
                        ex,ey=X+np.cos(b)*ln*t-np.sin(b)*bend*ln*t*t,Y+np.sin(b)*ln*t+np.cos(b)*bend*ln*t*t; ok&=M[at(ex,ey)]>.30 and 3<ex<X1 and 3<ey<N-3
                    if not ok: continue
                    under=r.random()<q['under']; col=(q['low'] if under else q['up']+(q['young']-q['up'])*(.75*young+.25*r.random()))*tone*r.normal(1,.07)*np.array([1+warm,1,1-warm]); col=np.array([128,118,58],np.float32) if r.random()<.012 else col
                    Q.append((i,(X,Y,b,ln,wd,bend,col.astype(np.float32),under,z)))
                    for t in np.linspace(.05,.95,14):
                        ex,ey=X+np.cos(b)*ln*t-np.sin(b)*bend*ln*t*t,Y+np.sin(b)*ln*t+np.cos(b)*bend*ln*t*t; v=at(ex,ey); w=max(int(wd/S*np.sin(np.pi*t)/2+.5),0); seen[max(v[0]-w,0):v[0]+w+1,max(v[1]-w,0):v[1]+w+1]=1
            if len(Q)<3: continue
            C.twig(P[Q[0][0]-1:Q[-1][0]+1],5,2.2,z); n+=len(Q)
            for _,l in Q: C.leaf(*l)
        if stage==0: seen[:]=0
    m=C.a>.5; C.c*=(mean/C.c[m].mean(0)).astype(np.float32); return C.c.clip(0,255),C.a,n
def pack(c,a,L,own=False):      # густота на каждом мипе — как у родной картинки того же размера; у ветки она своя, листьев там не было
    H,W=a.shape; cov={x.shape[0]:float((a>.5).mean() if own else (x[...,3]>127).mean()) for x in L}; top=max(cov); w=a+1e-4; q=c*w[...,None]; fill=c.copy(); hole=a<.5; g=[nd.gaussian_filter(q[::4,::4,i],6)/(nd.gaussian_filter(w[::4,::4],6)+1e-5) for i in range(3)]; up=np.dstack([np.asarray(Image.fromarray(x).resize((W,H),Image.BILINEAR)) for x in g]); edge=np.clip(a*2,0,1)[...,None]; fill=c*edge+up*(1-edge)      # под прозрачностью — цвет соседних листьев
    w=a; col=fill; out=[]; n=H; pool=lambda v: (lambda u: (u[:,::2]+u[:,1::2])/2 if u.shape[1]>1 else u)((v[::2]+v[1::2])/2 if len(v)>1 else v)
    while 1:
        t=np.sort(w,None)[min(int((1-cov[min((k for k in cov if k>=min(n,top)),default=top)])*w.size),w.size-1)]; al=np.clip(w*(128/255)/max(t,1e-3),0,1) if n<H else w
        rgba=np.dstack([col,al*255]).round().clip(0,255).astype(np.uint8)
        # В неполном блоке DXT5 виден верхний левый прямоугольник. Растяжка
        # 2×2 до 4×4 оставляла в нём четыре копии первого пикселя.
        h0,w0=w.shape
        if min(h0,w0)<4:
            rgba=np.pad(rgba,((0,max(0,4-h0)),(0,max(0,4-w0)),(0,0)),mode='edge')
        b=io.BytesIO(); Image.fromarray(rgba).save(b,'DDS',pixel_format='DXT5'); out.append(b.getvalue()[128:])
        if max(w.shape)==1: break
        q=w+.02; col=pool(col*q[...,None])/pool(q)[...,None]; w=pool(w); n//=2
    return struct.pack('<4s2I4sI',b'HD01',W,H,b'DXT5',len(out))+b''.join(out)
# оси голой ветки у игры, в точках родной картинки 128x256
LINES=([(63.4,1),(64.5,16),(66.5,32),(68.3,48),(69.8,60),(70.6,72),(71.4,84),(72.8,100),(73.9,118),(74.2,136),(73.4,152),(72.6,176),(70.6,192),(68.5,208),(66,222),(61.6,240),(58,252)],[(70,57),(72.6,68),(76.5,80),(80.7,96),(84.5,112),(89.4,128),(94.5,144),(100.1,160),(104.9,176),(108,192),(109.3,208),(108.9,224),(108.3,238)],[(71.4,99),(68.5,107),(63.3,120),(55,136),(49.6,144),(43,152),(33.9,160),(19.6,168),(10.5,176),(3,182)],[(73.7,149),(69,160),(64.1,168),(58,176),(51,184),(45.4,192),(40.5,200),(36.5,208),(31,219)],[(89.6,128),(97.1,136),(104.1,144),(111,152),(116.6,160),(124,167)],[(103,169),(100.3,176),(97,192),(93,208),(89,217)],[(68.3,216),(71.4,224),(75.5,232),(79,240),(85,249)])
def twigs(mean):      # та же ветка с корой и с листьями: игра втыкает её в крону, голой она торчала зелёной трубкой
    W,H=N//2,N; k=H/256; C=Canvas(H,W,OLIVE['pw']); Q=[]
    for j,P in enumerate(LINES):
        e=np.array(P)*k; t=np.linspace(0,1,int(np.hypot(*np.diff(e,axis=0).T).sum()/12)); l=np.r_[0,np.cumsum(np.hypot(*np.diff(e,axis=0).T))]; e=np.stack([np.interp(t*l[-1],l,e[:,i]) for i in (0,1)],-1); e[2:-2]+=np.cumsum(r.normal(0,.35,(len(e)-4,2)),0)*np.sin(np.linspace(0,np.pi,len(e)-4))[:,None]; w=(26 if j==0 else 18 if j==1 else 12)
        C.twig(e,w,6,.75,F(98,88,72)); m=len(e); i=int(m*(.42 if j==0 else .2))
        while i<m:
            a=np.arctan2(*(e[i]-e[i-1])[::-1]); f=i/m
            for side in ((-1,1) if i<m-4 else (-1,1,0)):
                if r.random()<.10: continue
                ln=r.uniform(.060,.088)*H*(1-.2*f); b=a+side*r.uniform(.45,1.)+r.normal(0,.12); bend=-side*r.uniform(0,.16)+r.normal(0,.04); wd=ln*r.uniform(.16,.215); under=r.random()<.22; X,Y=e[i]; ex,ey=X+np.cos(b)*ln-np.sin(b)*bend*ln,Y+np.sin(b)*ln+np.cos(b)*bend*ln
                if not (4<ex<W-4 and 4<ey<H-4): continue
                y=smooth((f-.75)/.25); col=(OLIVE['low'] if under else OLIVE['up']+(OLIVE['young']-OLIVE['up'])*(.7*y+.25*r.random()))*r.normal(1,.08); Q.append((r.random(),(X,Y,b,ln,wd,bend,col.astype(np.float32),under)))
            i+=int(r.integers(5,8))
    for z,l in sorted(Q,key=lambda q:q[0]): C.leaf(*l,.55+.45*z)
    m=C.a>.5; g=mean/C.c[m].mean(0); C.c*=g.astype(np.float32); return C.c.clip(0,255),C.a,len(Q)
def now(k):      # что стоит в игре: средний цвет берётся отсюда, а у куста с цветами ещё и правая часть атласа
    b=open('gfx/hd/%08x.tex'%k,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); return dds(w,h,f,b[20:20+w*h]).astype(np.float32)
def one(a):
    k,out=a; L=orig(k); o=L[0].astype(np.float32); b=now(k); global r; r=np.random.default_rng(k)
    if k in TWIG: c,al,n=twigs(F(84,92,63))      # цвет куста 3cc28cea, в который она воткнута; чуть темнее, она в глубине
    else:
        q=KEYS[k]; X=int(q['reg']*N); z=b[:,:int(q['reg']*b.shape[1])]; c,al,n=draw(o,q,z[z[...,3]>127][:,:3].mean(0))
        if X<N: g=np.dstack([np.asarray(Image.fromarray(b[...,i]).resize((N,N),Image.BICUBIC)) if len(b)!=N else b[...,i] for i in range(4)]); c=np.hstack([c,g[:,X:,:3]]).clip(0,255); al=np.hstack([al,g[:,X:,3].clip(0,255)/255])
    d=pack(c,al,L,k in TWIG); open('%s/%08x.tex'%(out,k),'wb').write(d); return k,c,al,n,(o[...,3]>127).mean(),len(d)
if __name__=='__main__':
    from multiprocessing import Pool
    out=sys.argv[1]; K=[int(x,16) for x in sys.argv[2:]] or list(KEYS)+list(TWIG); print('рисую',len(K))
    with Pool(3) as p:
        for k,c,al,n,g,l in p.imap(one,[(k,out) for k in K]):
            print('%08x листьев %d, густота %.3f, у игры %.3f, цвет %s, байт %d'%(k,n,(al>.5).mean(),g,c[al>.5].mean(0).round().astype(int),l),flush=True); im=Image.fromarray(np.dstack([c,al*255]).round().astype(np.uint8)); w,h=im.size; bg=Image.new('RGB',(2000,1000),(200,190,180)); q=im.resize((1000*w//h,1000),Image.LANCZOS); bg.paste(q,(0,0),q.split()[3]); q=im.crop((0,h//2-100,1000,h//2+900)); bg.paste(q,(1000,0),q.split()[3]); bg.save('%s/%08x.png'%(out,k))
