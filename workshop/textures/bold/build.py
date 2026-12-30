"""build.py KEY...: the four 1:1 paintings -> one map; colour, normal and height into maps/. The current maps (build10) give layout, normal and height; the painting adds to them."""
import sys;from pathlib import Path
B=Path(__file__).resolve().parent;sys.path[:0]=[str(B)]
from bold import *
sys.path[:0]=[str(F/'rings'),str(F/'peel')]
import clean,importlib.util as iu
clean.OUT=B/'maps'
lin=lambda a:(np.asarray(a)/255.)**2.2@np.array([.2126,.7152,.0722]);W=np.array([.3,.59,.11])
# normal, share of the painted hue against the game's (the engine tints the maps), spread of colour, spread of brightness, share of broad blotches taken out, relief of new detail
SET={'2b8ea71f':('92030ac5',.35,.75,.9,.35,1.),'f3b755f5':('a0e48ae6',.35,.5,.62,.6,1.2),'0b0e13b5':('f24cd70c',.6,1.,1.,.35,1.),
     'f85e39d8':('47753c95',.6,.9,.9,.4,1.),'5e640629':(None,.7,.9,1.,0.,0),'fc1f7b74':('c3e1033c',.6,.72,.95,.35,1.)}
TONE={'f3b755f5':(1.04,0),'0b0e13b5':(1.07,.6)}   # from tune.txt, tune2.txt: linear tone and share of the game's broad brightness, so that holds stay as clear as in the game
HOLD={'3d35fdda':1.18,'469065ea':.90}   # hold maps, tone only: pale ones a little paler, dark ones a little darker
def shifts(a,b,n=8,win=256,far=12):
    """how far a lies from b, per block: phase correlation of the local contrast; peak clearness"""
    f=lambda l:l-R.blur(l,12);a,b=f(a),f(b);H,V=a.shape;w=np.hanning(win)[:,None]*np.hanning(win)[None];out=[]
    for y in np.linspace(0,H-win,min(n,max(1,H//win)) if H<win*n else n).astype(int):
        for x in np.linspace(0,V-win,n).astype(int):
            X=np.fft.fft2(a[y:y+win,x:x+win]*w)*np.conj(np.fft.fft2(b[y:y+win,x:x+win]*w));q=np.fft.ifft2(X/np.maximum(np.abs(X),1e-6)*np.exp(-2*np.pi**2*4*(np.fft.fftfreq(win)[:,None]**2+np.fft.fftfreq(win)[None]**2))).real
            q=np.roll(q,(far,far),(0,1))[:2*far+1,:2*far+1];i=np.unravel_index(q.argmax(),q.shape);out.append((y+win/2,x+win/2,i[0]-far,i[1]-far,q.max()/(np.abs(q).mean()+1e-9)))
    return np.array(out)
def warp(c,s,wrap=False):
    """moves c back by the smooth field through the block shifts"""
    H,V=c.shape[:2];good=s[:,4]>np.percentile(s[:,4],25);s=s[good];y,x=np.mgrid[0:H:32,0:V:32];r=lambda d,L:(d+L/2)%L-L/2 if wrap else d;w=np.exp(-(r(y[...,None]-s[:,0],H)**2+r(x[...,None]-s[:,1],V)**2)/(2*170.**2))+1e-9
    med=np.median(s[:,2:4],0);d=[(w*np.clip(s[:,i]-med[i-2],-6,6)).sum(2)/w.sum(2)+med[i-2] for i in(2,3)]
    dy,dx=[np.asarray(Image.fromarray(q.astype('f4')).resize((V,H),2)) for q in d];Y,X=np.mgrid[0:H,0:V];Y,X=np.rint(Y+dy).astype(int),np.rint(X+dx).astype(int);Y,X=(Y%H,X%V) if wrap else (Y.clip(0,H-1),X.clip(0,V-1))
    # whole pixels only: a bilinear shift would soften the grain that this trial is about
    return c[Y,X]
def compose(k):
    if k==STRIP:
        a=strip(k);b=np.roll(strip(k,'t0'),512,1);x=np.arange(N);d=np.minimum(x%1024,1024-x%1024);w=np.clip((200-d)/60,0,1)[None,:,None]   # the second picture only around the row ends
        b+=np.stack([R.blur((a-b)[...,i],50) for i in range(3)],2);return a*(1-w)+b*w
    c=canvas(k);S=np.zeros_like(c);A=np.zeros((N,N,1));p=np.arange(P);r=np.clip((np.minimum(p,P-1-p)-70)/90,0,1);w=(r[:,None]*r[None])[...,None]
    for i in range(4):
        y,x=np.arange(P)+i//2*1024-115,np.arange(P)+i%2*1024-115;ref=c[np.ix_(y%N,x%N)];t=np.asarray(Image.open(B/k/f't{i}/new.png').convert('RGB').resize((P,P),3)).astype(float)
        s=shifts(t@W,ref@W);t=warp(t,s);s2=shifts(t@W,ref@W);print(k,i,'tile against canvas: median shift',np.median(np.hypot(s[:,2],s[:,3])),'after',np.median(np.hypot(s2[:,2],s2[:,3])),'90%%: %.1f'%np.percentile(np.hypot(s2[:,2],s2[:,3]),90),flush=True)
        g=lambda q:np.stack([np.asarray(Image.fromarray(q[...,j].astype('f4')).resize((40,40),5).resize((P,P),2)) for j in range(3)],2)
        t=t+g(ref)-g(t);S[np.ix_(y%N,x%N)]+=t*w;A[np.ix_(y%N,x%N)]+=w
    return S/np.maximum(A,1e-6)
def build(k):
    nk,hue,chroma,spread,broad,relief=SET[k];g=G/f'{k}.tex';was=R.read(g)[0].astype(float);old=was[...,:3];c=compose(k).clip(0,255);cu=R.read(CUR/f'{k}.tex')[0][...,:3].astype(float)@W
    if k!=STRIP:c=warp(c,shifts(c@W,cu),True);c=warp(c,shifts(c@W,cu),True)   # joints exactly over the current ones
    if k=='f3b755f5':   # the painter put a net of little bright beads on the plaster
        import clean2;c=clean2.treat2(c,k,.8)
    raw=c@W
    for i in range(3):b=R.blur(c[...,i],N/7);c[...,i]-=(b-c[...,i].mean())*broad
    l=(c@W)[...,None];m=c.mean((0,1));c=l+m-m@W+((c-l)-(m-m@W))*chroma;lm=(c@W).mean();c=lm+(c-lm)*spread+(c.mean((0,1))-lm)*(1-spread)
    m,t=c.mean((0,1)),old.mean((0,1));q=m/m.sum()*hue+t/t.sum()*(1-hue);c=c.clip(1,255)*(q/(m/m.sum()))
    for _ in range(4):c=(c*(lin(old).mean()/lin(c.clip(0,255)).mean())**(1/2.2)).clip(0,255)
    if k in TONE:
        t,p=TONE[k];f=lambda a:R.blur(lin(a),len(a)/100).clip(1e-4);q=(f(old)/f(c))**p;q*=t*lin(old).mean()/(lin(c)*q).mean();c=(c*(q**(1/2.2))[...,None]).clip(0,255);c=(c*(t*lin(old).mean()/lin(c).mean())**(1/2.2)).clip(0,255)
    clean.write(k,c,was[...,3:],g)
    s=shifts(c@W,R.read(CUR/f'{k}.tex')[0][...,:3].astype(float)@W);e=np.hypot(s[:,2],s[:,3]);print(k,'layout against the current map: median %.1f px, 90%% %.1f px'%(np.median(e),np.percentile(e,90)),'linear mean %.4f game %.4f'%(lin(R.read(B/'maps'/g.name)[0][...,:3]).mean(),lin(old).mean()),flush=True)
    if not nk:return
    spec_=iu.spec_from_file_location('pscan',F/'peel/scan.py');ps=iu.module_from_spec(spec_);spec_.loader.exec_module(ps)
    n=ps.xy(CUR/f'{nk}.tex');u=N/2048;h=n.shape[1];lum=R.fit(raw[...,None],h,h)[...,0] if h!=N else raw
    d=R.blur(lum,1.1*h/2048)-R.blur(lum,14*h/2048);sd=np.sqrt(np.median(d*d))*1.48;med=lambda q:float(np.median(ps.slope(q)));cur=n
    f=lambda th:np.tanh(np.sign(d)*np.maximum(np.abs(d)-th*sd,0)/(2.5*sd));gr=lambda z:np.stack([np.roll(z,1,1)-np.roll(z,-1,1),-(np.roll(z,1,0)-np.roll(z,-1,0))])/2
    # relief only for what clearly stands out (cracks, chips, joints, open pores): the threshold rises until the calm half of the surface is no rougher than before ("orange peel")
    for th in np.arange(.6,3.2,.2):
        z=f(th);z=R.blur(z,.7);v=gr(z);z*=.40*relief/max(np.percentile(np.hypot(*v),98),1e-4);n=cur+gr(z)
        if med(n)<=max(1.25*med(cur),.09):break
    print(nk,'threshold %.1f'%th)
    n=cur
    n=n+gr(z);n/=np.maximum(1,np.hypot(*n)/.92)
    G_=G/f'{nk}.tex';b=G_.read_bytes();dx=b[12:16]==b'DXT5';X,Y=(n+1)*127.5;f=np.full(X.shape,255.);out=B/'maps'/f'{nk}.tex'
    R.encode(T/'pack',out,'bc3n' if dx else 'bc1',R.mips(np.stack([f,Y,Y,X] if dx else [X,Y,f,f],2))[:struct.unpack('<4I',b[4:20])[3]]);assert out.stat().st_size==len(b) and out.read_bytes()[:20]==b[:20],nk
    print(nk,'slope median game %.3f current %.3f bold %.3f'%tuple(med(ps.xy(q)) for q in(G_,CUR/f'{nk}.tex',out))+'; strongest 2%%: %.2f %.2f %.2f'%tuple(np.percentile(ps.slope(ps.xy(q)),98) for q in(G_,CUR/f'{nk}.tex',out)),flush=True)
    wp=CUR/f'w_{k}.tex';o=R.read(wp)[0].astype(float);zz=R.fit(z[...,None],o.shape[1],o.shape[0])[...,0];v=(o+zz/np.percentile(np.abs(z),99.5)*22);v=(v-v.mean()+R.read(G/f'w_{k}.tex')[0].mean()).clip(0,255);b=(G/f'w_{k}.tex').read_bytes();lv=R.mips(v[...,None])[:struct.unpack('<4I',b[4:20])[3]]
    r=b[:20]+b''.join(np.clip(x+.5,0,255).astype(np.uint8).tobytes() for x in lv);assert len(r)==len(b),'w_'+k;(B/'maps'/f'w_{k}.tex').write_bytes(r)
if __name__=='__main__':
    for k in sys.argv[1:]:
        if k in HOLD:a=R.read(F/'accepted2/maps'/f'{k}.tex')[0].astype(float);clean.write(k,(a[...,:3]*HOLD[k]**(1/2.2)).clip(0,255),a[...,3:],G/f'{k}.tex');print(k,'tone',HOLD[k])
        else:build(k)
