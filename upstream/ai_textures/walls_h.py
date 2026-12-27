"""Высота кладки, кирпича и скал из родных карт рельефа: gfx/hd/w_<ключ картинки>.tex (L8 + мипы) и gfx/wall_keys.h {ключ, глубина в долях ширины текстуры}. Рельеф интегрируется, поэтому глубина в настоящем масштабе."""
import sys,os,re,struct,pickle,numpy as np; sys.path.insert(0,'ai_textures')
from multiprocessing import Pool; from PIL import Image
W=[f'ai_textures/work_v{v}' for v in(3,4,5)]
def src(k):
    for w in W:
        p=f'{w}/in/{k:08x}.npy'
        if os.path.exists(p): return np.load(p).astype(np.float32)
def blur(a,s): return np.fft.irfft2(np.fft.rfft2(a)*np.exp(-2*(np.pi*s)**2*(np.fft.fftfreq(a.shape[0])[:,None]**2+np.fft.rfftfreq(a.shape[1])[None]**2)),a.shape)
GN,SL,TH=4.0,.95,.07      # во сколько раз глубже родной карты и предел крутизны: на отвесных стенках картинка тянется полосами; TH: слабый шум на ровном камне не копим, иначе высота плывёт пятнами
def ext(a,z,f):      # наибольшее или наименьшее в окне z x z с замыканием краёв
    for x in (0,1):
        w=1
        while w<z: t=min(w,z-w); a=f(a,np.roll(a,t,x)); w+=t
        a=np.roll(a,-(z//2),x)
    return a
def slope(a):      # наклоны из RGB или из альфы и зелёного (DXT5nm)
    best=None
    for x in (a[...,0],a[...,3]):
        x=x/127.5-1; y=a[...,1]/127.5-1; z=np.sqrt(np.clip(1-x*x-y*y,.04,1)); e=abs(x.mean())+abs(y.mean())+(9 if x.std()<.004 else 0)
        if best is None or e<best[0]-.02: best=(e,x/z,y/z)
    p,q=-best[1],-best[2]; return p-p.mean(),q-q.mean()
def integ(p,q):
    fx,fy=np.fft.fftfreq(p.shape[1])[None]*2*np.pi,np.fft.fftfreq(p.shape[0])[:,None]*2*np.pi; d=fx**2+fy**2; d[0,0]=1; P,Q=np.fft.fft2(p),np.fft.fft2(q); h=np.real(np.fft.ifft2((-1j*fx*P-1j*fy*Q)/d)); return h,float((np.abs(1j*fy*P-1j*fx*Q)**2/d).sum()/(np.abs(P)**2+np.abs(Q)**2).sum())
def one(t):
    k,n,name,w,h=t; a=src(n)
    if a is None: return None
    p,q=slope(a); H,c1=integ(p,q); H2,c2=integ(p,-q); return k,n,name,c1,c2
def fine(k):      # мелочь из HD-картинки: две полосы, 1..4 и 4..14 точек при 1024
    p=f'gfx/hd/{k:08x}.tex'
    if not os.path.exists(p): return None
    from covers import hd
    a=next((x for x in hd(k) if max(x.shape[:2])<=1024),None)
    if a is None: return None
    L=np.log(np.asarray(Image.fromarray(a[...,:3].astype(np.float32).mean(2)).resize((1024,1024),Image.BICUBIC)).clip(0,255)/255+.06); a_,b_,c_=blur(L,.7),blur(L,3.),blur(L,12.); n=lambda x: (x/(x.std()+1e-6)).clip(-2.5,2.5); return n(a_-b_),n(b_-c_)
ARCH=re.compile('Trim|Door|Windows|Roof_El|Colum|colonne|Relief|GEN_Step',re.I); MID,GA,CA=.58,1.6,.028      # двери, карнизы, окна, колонны: высота ровного места (1-WMID в gfx/walls.h), глубина к родной, предел в долях ширины
def arch(t):      # родной рельеф целиком: заклёпка выпуклая, филёнка утоплена, кромка прямая. make() считал всё впадинами и брал тень с картинки за яму
    k,n,name=t[:3]; a=src(n); p,q=slope(a); w=p.shape[1]/700; p,q=blur(p,w),blur(q,w); m=np.hypot(p,q); f=GA*np.clip(1-TH/np.maximum(m,1e-6),0,1)/(1+GA*m/SL); H,_=integ(p*f,-q*f); W_=H.shape[1]; H=H-.85*blur(H,W_/12.)      # у набора из разных кусков каждый стоит на своей высоте: без этого целая полоса считалась впадиной и темнела
    c,e=np.histogram(H,256); c=np.convolve(c,np.ones(9),'same'); mid=(e[c.argmax()]+e[c.argmax()+1])/2; lo,hi=np.percentile(H,[1,99]); R=max((mid-lo)/MID,(hi-mid)/(1-MID)); from steep import steep,G as WG
    from slopecap import cap
    if not R>0: return k,name,0.
    asp=a.shape[1]/a.shape[0]; amp=R/W_; d=min(amp*WG,CA); amp=d/WG; G=(MID+(H-mid)/W_/d*WG).clip(0,1); G=np.asarray(Image.fromarray(G.astype(np.float32)).resize((1024,1024),Image.BICUBIC)).clip(0,1); s0=steep(G,d,asp)[0][1]
    if s0>1.5: G=cap(G,d*max(1,asp))
    save(k,G); return k,name,float(amp)
def save(k,G):
    im=Image.fromarray((G.clip(0,1)*255).astype(np.uint8)); o=[np.asarray(im.resize((max(1024>>s,1),)*2,Image.BOX)).tobytes() for s in range(11)]; open(f'gfx/hd/w_{k:08x}.tex','wb').write(b'HD01'+struct.pack('<4I',1024,1024,50,11)+b''.join(o))
def table(m):      # gfx/wall_keys.h из списка (ключ, имя, глубина[, 1 — карта из arch])
    P={t[0]:t for f in ('walls.pkl','walls_ex.pkl') for t in pickle.load(open('plants/'+f,'rb'))}; m=sorted(m); pickle.dump(m,open('plants/walls_amp.pkl','wb')); X=set(pickle.load(open('plants/walls_cut.pkl','rb'))); open('gfx/wall_keys.h','w').write('/* сделано ai_textures/walls_h.py: ключ картинки, глубина в десятитысячных ширины, log2(ширина/высота), 1 — ровное место на середине высоты, 2 — в картинке прорези */\nstatic const struct { DWORD k; WORD a; signed char s; BYTE c; } WK[] = { '+', '.join('{ 0x%08x, %d, %d, %d }'%(k,min(round(a*1e4),65535),max(-3,min(2,round(np.log2(P[k][3]/P[k][4])))),bool(c or ARCH.search(n))|2*(k in X)) for k,n,a,c in ((*t,0)[:4] for t in m))+' };\n')
def make(t):
    if ARCH.search(t[2]): return arch(t)
    k,n,name,sg=t; a=src(n); p,q=slope(a); w=p.shape[1]/700; p,q=blur(p,w),blur(q,w); m=np.hypot(p,q); f=GN*np.clip(1-TH/np.maximum(m,1e-6),0,1)/(1+GN*m/SL); H,_=integ(p*f,sg*q*f);      # глубина — только узкие впадины относительно граней рядом; широкие перепады накоплены ошибкой
    z=max(H.shape)//13|1; H=.25*(H-blur(H,z*.9))-(ext(ext(H,z,np.maximum),z,np.minimum)-H); lo,hi=np.percentile(H,[1.5,97]); amp=float(hi-lo)/H.shape[1]; g=((H-lo)/max(hi-lo,1e-6)).clip(0,1); S=(1024,1024)
    G=np.asarray(Image.fromarray(g.astype(np.float32)).resize(S,Image.BICUBIC)); D=fine(k)
    if D is not None: m=blur(G,3.)-blur(G,12.); f=D[1]; c=float((m*f).mean()/(m.std()*f.std()+1e-9)); G=G+D[0]*.085+f*.10*(1 if c>-.05 else -1)*min(1,.35+3*abs(c))      # сколы и трещины из картинки цвета: тёмное глубже, а крупное — как велит родной рельеф
    from steep import steep,CAP,G as WG
    from slopecap import cap
    G=G.clip(0,1); d=min(amp*WG,CAP)
    asp=a.shape[1]/a.shape[0]
    if steep(G,d,asp)[0][1]>1.5: G=cap(G,d*max(1,asp))      # иначе на скалах и черепице сдвиг тянет картинку столбиками
    save(k,G); return k,name,amp
if __name__=='__main__':
    T=pickle.load(open('plants/walls.pkl','rb')); T=list({t[0]:t for t in T}.values())
    with Pool(6) as P:
        r=[x for x in P.map(one,T,4) if x]; v=sum(np.sign(x[4]-x[3]) for x in r); sg=1 if v>0 else -1; print('карт',len(r),'голоса за знак оси',int(v),'несогласных',sum(np.sign(x[4]-x[3])!=sg for x in r))
        m=P.map(make,[(x[0],x[1],x[2],sg) for x in r],4)
    table(m)
    A=np.array([x[2] for x in m]); print('глубина в % ширины: ',np.percentile(A*100,[5,25,50,75,95]).round(2)); m.sort(key=lambda x:-x[2]); print('глубокие',[(x[1][:-11],round(x[2]*100,1)) for x in m[:8]]); print('плоские',[(x[1][:-11],round(x[2]*100,1)) for x in m[-8:]])
