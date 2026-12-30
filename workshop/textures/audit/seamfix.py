"""seamfix.py [СБОРКА/maps [КЛЮЧ...]] : прямая линия на стыке карты (осыпь, скала раскопок). Полоса у края берётся из той же карты со сдвигом на половину, граница полосы рваная;
перекодируются только блоки цвета в полосе, на всех уровнях; альфа и всё остальное байт в байт. -> maps/ """
import sys,re,os; from scan import *; sys.path[:0]=[str(D/'../../../tools/redraw')]; import redraw as R
OUT=D/'maps'; B=56; VEG=re.compile('veg|tree|olivier|liere|root|grass|treil|fougere|alpha|rock_debris_alpha|hair|jewel|bijoux',re.I)
ss=lambda t:(t:=np.clip(t,0,1))*t*(3-2*t)
def blur(a,s):      # с заворотом: край и противоположный край соседи
    for x in (0,1): n=a.shape[x]; g=np.exp(-2*(np.pi*s*np.fft.rfftfreq(n))**2); a=np.fft.irfft(np.fft.rfft(a,axis=x)*g.reshape((-1,1,1) if x==0 else (1,-1,1)),n,axis=x)
    return a
def size(f,x,y): return x*y if f==b'2\0\0\0' else ((x+3)//4)*((y+3)//4)*(8 if f==b'DXT1' else 16)
def fix(k):
    src=IN/f'{k}.tex'; b=src.read_bytes(); w,h,f,n=struct.unpack('<2I4sI',b[4:20]); L=list(levels(b)); a=L[0][...,:3]
    c=a.copy(); z=np.random.default_rng(int(k,16)); rough=blur(z.normal(size=(h,w,1)),5.)[...,0]; rough/=rough.std()
    for x in (0,1):      # полоса у края: та же карта, сдвинутая на половину, там она непрерывна; граница полосы рваная, иначе видна прямая
        m=(h,w)[x]; e=np.roll(c,m//2,x); d=np.minimum(np.arange(m),np.arange(m)[::-1]).reshape((-1,1) if x==0 else (1,-1)); W=1-ss((d-10-22*(1+.45*rough).clip(.2,1.9))/7); W=np.where(d<4,1,W); f0=blur(c,60.)-blur(e,60.); c=c+(e+f0-c)*W[...,None]
    dl=c-a; out=[]; lv=[]
    for i,p in enumerate(L):
        if i: H,Z=dl.shape[0]//2*2,dl.shape[1]//2*2; dl=dl[:H,:Z].reshape(H//2,2,Z//2,2,3).mean((1,3)) if min(dl.shape[:2])>1 else dl
        if dl.shape[:2]!=p.shape[:2]: break
        z=p.copy(); z[...,:3]+=dl; lv.append(z.clip(0,255)); out.append(np.abs(dl).max(2)>.5)
    lv+=L[len(lv):]; OUT.mkdir(exist_ok=True); t=OUT/f'{k}.tmp'; full=n>1
    N_=R.mips(np.zeros((h,w,4)))[len(L):n] if full else []; R.encode(D/'../../pack',t,'bc3' if f==b'DXT5' else 'bc1',[*lv,*N_][:n]); g=t.read_bytes(); assert g[4:20]==b[4:20] and len(g)==len(b),k
    y=bytearray(b); p=20
    for l in range(n):
        u,v=max(w>>l,1),max(h>>l,1); s=size(f,u,v)
        if l<len(out) and min(u,v)>=4:
            T=8 if f==b'DXT1' else 16; m=out[l][:v//4*4,:u//4*4].reshape(v//4,4,u//4,4).any((1,3)).reshape(-1); A=np.frombuffer(bytes(y[p:p+s]),'u1').reshape(-1,T).copy(); C=np.frombuffer(g[p:p+s],'u1').reshape(-1,T); A[m,T-8:]=C[m,T-8:]; y[p:p+s]=A.tobytes()
        p+=s
    t.write_bytes(bytes(y)); M=list(levels(bytes(y))); assert all(np.array_equal(i[...,3],j[...,3]) for i,j in zip(L,M)) or f==b'DXT1',k; S=seam(M[0]); os.replace(t,OUT/f'{k}.tex')
    return k,'исправлено',*S
if __name__=='__main__':
    K=sys.argv[2:] or ['f81b6a2a','d35c0687']      # осыпь и скала раскопок: только у них линия видна глазом (visible.py)
    with ProcessPoolExecutor(2) as ex: Y=list(ex.map(fix,K))
    for k,w,*s in Y: b=seam(next(levels((IN/f'{k}.tex').read_bytes()))); print(k,N[k][0],'было %.2f %.2f стало %.2f %.2f'%(*b,*s)); assert max(s)<1.5,k
