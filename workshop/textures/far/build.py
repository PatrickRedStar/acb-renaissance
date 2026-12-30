"""build.py [KEY...]: KEY/tN/new.png -> maps/KEY.tex. Aligns every tile to the old map, matches brightness and
part of the colour locally, joins the tiles, puts the plain background back. CPU only."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True;sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
import fan
from far_prompts import tiles
from mask import back,SEED
# never repainted: sign boards with lettering, pictures, a statue, spots the painter got wrong (y0,x0,y1,x1 of the old map)
KEEP={'ebf92f10':[(2312,0,2454,682),(3624,1426,3726,1524),(3700,1674,3766,1728)],'6cede788':[(1040,1855,1220,2030),(1705,1980,1775,2030)],
 # a blind niche, the dark cabin picture, two brown plates: the painter changed them
 '61064932':[(385,264,556,322),(756,156,998,618),(998,156,1056,242),(1086,146,1170,310)]}
# old hue kept (roofs stay the old grey), then walls and trims alone move as far as the near walls did; other maps: .6 of the painted hue
WARM=('f9ab42ef','ebf92f10','202ac87c','6cede788');SHIFT=np.array([5,-.86,-9.])   # luminance unchanged
def lum(a):return a@np.array([.3,.59,.11])
def edges(l):
    g=np.hypot(np.roll(l,-1,1)-np.roll(l,1,1),np.roll(l,-1,0)-np.roll(l,1,0));return np.minimum(g,60)
def shift(a,b,most):
    """Offset of b against a, texels, and how clear the peak is."""
    w=np.hanning(a.shape[0])[:,None]*np.hanning(a.shape[1])[None];f=np.fft.rfft2((a-a.mean())*w);g=np.fft.rfft2((b-b.mean())*w)
    x=np.fft.fftfreq(a.shape[0])[:,None]**2+np.fft.rfftfreq(a.shape[1])[None]**2
    p=np.conj(f)*g;c=np.fft.irfft2(p/np.maximum(np.abs(p),1e-3*np.abs(p).max())**.7*np.exp(-60*x),a.shape)
    q=np.roll(c,(most,most),(0,1))[:2*most+1,:2*most+1];i,j=np.unravel_index(q.argmax(),q.shape);s=(q[i,j]-q.mean())/q.std()
    return i-most,j-most,s if 0<i<2*most and 0<j<2*most else 0
def field(a,b,win,step,most):
    """Smooth offsets on a grid of nodes: local peaks, outliers replaced by the affine fit of the clear ones."""
    n=a.shape[0];c=np.arange(0,n-win+1,step);P=[];V=[];S=[]
    for y in c:
        for x in c:
            i,j,s=shift(a[y:y+win,x:x+win],b[y:y+win,x:x+win],most);P.append((1,y+win/2,x+win/2));V.append((i,j));S.append(s)
    P,V,S=np.array(P,float),np.array(V,float),np.array(S);ok=S>4.5
    if ok.sum()<6:return None,0
    for _ in range(4):
        k=np.linalg.lstsq(P[ok],V[ok],rcond=None)[0];e=np.hypot(*(V-P@k).T);ok=(S>4.5)&(e<max(3,2*np.median(e[ok])))
    A=P@k;return (c+win/2,np.where(ok[:,None],V,A).reshape(len(c),len(c),2),k),float(np.median(e[ok]))
def warp(im,f,n):
    """Move the picture back by the smooth field."""
    c,V,k=f;t=np.arange(0,n+1,64)
    def at(y,x):
        base=np.array([1,y,x])@k;yy,xx=np.clip(y,c[0],c[-1]),np.clip(x,c[0],c[-1]);s=c[1]-c[0]
        i,j=min(int((yy-c[0])/s),len(c)-2),min(int((xx-c[0])/s),len(c)-2);u,v=(yy-c[i])/s,(xx-c[j])/s
        R_=lambda a,b:V[a,b]-np.array([1,c[a],c[b]])@k
        return base+(1-u)*((1-v)*R_(i,j)+v*R_(i,j+1))+u*((1-v)*R_(i+1,j)+v*R_(i+1,j+1))
    N={(y,x):at(y,x)+(y,x) for y in t for x in t};m=[]
    for y in t[:-1]:
        for x in t[:-1]:
            q=[N[y,x],N[y+64,x],N[y+64,x+64],N[y,x+64]];m.append(((int(x),int(y),int(x+64),int(y+64)),[float(v) for p in q for v in p[::-1]]))
    # edge texels are repeated outside, so that a shift leaves no black rim
    pad=64;a=np.pad(np.asarray(im),((pad,pad),(pad,pad),(0,0)),'edge');m=[(b,[v+pad for v in q]) for b,q in m]
    return Image.fromarray(a).transform((n,n),Image.Transform.MESH,m,Image.Resampling.BICUBIC)
def soft(a,w,s):return R.blur(a*w,s)/np.maximum(R.blur(w,s),1e-3)
def tone(c,o,w,part,s=40):
    """Brightness of the old map, a part of the painted colour, both only as broad fields."""
    B=np.stack([soft(c[...,i],w,s) for i in range(3)],2);O=np.stack([soft(o[...,i],w,s) for i in range(3)],2)
    B,O=np.maximum(B,4),np.maximum(O,4);t=part*B*(lum(O)/lum(B))[...,None]+(1-part)*O
    return c*np.clip(t/B,.4,2.2)
def walls(o,w):
    """1 on walls and trims, 0 on roofs, grass, wood, windows, cloth; from the broad colour of the old map."""
    r,g,b=(soft(o[...,i],w,8) for i in range(3));l=.3*r+.59*g+.11*b;up=lambda v,a,z:np.clip((v-a)/(z-a),0,1)
    dull=np.maximum(up(l,95,108),up(r-g,2,5)*up(r-b,5,9)*(1-up(r-b,14,22)*(1-up(r-g,4,9))))   # dark and not reddish: lead, wood; olive: grass
    return up(l,68,82)*dull*(1-up(r-g,28,40))
def band(o,w):return soft(o,w,2.5)-soft(o,w,40)
def holds(c,o,w):
    """Climbing holds stay visible: where a ledge, frame or beam stood out from the wall in the old map, it stands out no less."""
    d=band(lum(o),w);strong=np.clip((np.abs(d)-4)/4,0,1)
    for _ in range(2):   # the correction widens the soft wall level a little: a second pass closes the rest
        n=lum(c);lack=np.maximum(np.abs(d)-np.sign(d)*band(n,w),0)*np.sign(d)*strong;c=c*np.clip((n+lack)/np.maximum(n,8),.4,2)[...,None]
    return c
def contrast(k):
    """Share of the strong old details that keep at least 90% of their contrast, and the median ratio; read from the finished file."""
    o,_=R.read(G/(k+'.tex'));n,_=R.read(D/'maps'/(k+'.tex'));w=1-(back(k,o[...,:3]) if k in SEED else np.zeros(o.shape[:2]))+1e-3
    d=band(lum(o[...,:3].astype(float)),w);e=band(lum(n[...,:3].astype(float)),w);m=(np.abs(d)>12)&(w>.5);q=(e*np.sign(d)/np.abs(d))[m];return '%.0f%% kept, median %.2f'%(100*(q>=.9).mean(),np.median(q))
def paint(k,old,bg):
    h,w=old.shape[:2];s_=np.zeros((h,w,3));W=np.zeros((h,w,1))
    for i,(y,x,s) in enumerate(tiles(w,h)):
        o=old[y:y+s,x:x+s];im=Image.open(D/k/f't{i}/new.png').convert('RGB').resize((s,s),3);log=[]
        for win,step,most in ((384,192,48),(256,128,16)):
            f,e=field(edges(R.blur(lum(o),1.2)),edges(R.blur(lum(np.asarray(im).astype(float)),1.2)),win,step,most)
            if f is None:log.append('no fit');continue
            log.append('max %.1f mean %.1f rest %.1f'%(np.abs(f[1]).max(),np.abs(f[1]).mean(),e))
            if np.abs(f[1]).max()>1.5:im=warp(im,f,s)   # a needless resampling only blurs
        a=np.asarray(im).astype(float);print(k,i,'|'.join(log),flush=True)
        b=bg[y:y+s,x:x+s];p=np.zeros(b.shape,bool)
        if b.any():p=(np.abs(a-np.median(a[b],0)).max(2)<14)&grow(b,10)   # painted background: exact old colour
        a=tone(a,o,(~b).astype(float)+1e-3,0 if k in WARM else .6)
        a=holds(a,o,(~b).astype(float)+1e-3)
        if b.any():a[p]=SEED[k]
        def ramp(p,full,over):
            r=np.ones(s);t=np.linspace(0,1,over+2)[1:-1]
            if p>0:r[:over]=t
            if p+s<full:r[-over:]=t[::-1]
            return r
        over=max(1,min(160,s-(1280 if s==1536 else 896)));v=(ramp(y,h,over)[:,None]*ramp(x,w,over)[None])[...,None]+1e-6
        s_[y:y+s,x:x+s]+=a*v;W[y:y+s,x:x+s]+=v
    return s_/W
def finish(k,c,count):
    """Encode, then the exact old alpha blocks."""
    cc=(G/(k+'.tex')).read_bytes()[12:16];f=D/'maps'/(k+'.tex');L=R.mips(c)[:count]
    for l,o in zip(L,fan.levels(G/(k+'.tex'))):   # every mip as bright as the old one
        v=o[...,3]>=96
        if k!='5eaa470a' and v.any():l[...,:3]*=o[v][:,:3].mean()/l[v][:,:3].mean()
    R.encode(T/'pack',f,'bc3' if cc==b'DXT5' else 'bc1',L);b,o=f.read_bytes(),(G/(k+'.tex')).read_bytes()
    assert len(b)==len(o) and b[:20]==o[:20],'header '+k
    if cc==b'DXT5':
        x=np.frombuffer(b,np.uint8,offset=20).reshape(-1,16).copy();x[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+x.tobytes())
def build(k):
    a,_=R.read(G/(k+'.tex'));old=a[...,:3].astype(float);h,w=old.shape[:2];count=head(G/(k+'.tex'))[3]
    if k=='5eaa470a':   # not shipped: cyan in the game as well, a placeholder. The old colour is an empty cyan fill: take the painting as it is, material spread under the holes
        c=np.asarray(Image.open(D/k/'t0/new.png').convert('RGB').resize((w,h),3)).astype(float);vis=a[...,3]>=96
        src=vis&~grow((c.max(2)<26)&grow(~vis,8),2);print(k,'painted share of the mask',src.sum()/vis.sum());c=bleed(c,src)*.8   # as dark as the boat it belongs to
    else:
        bg=back(k,a[...,:3]) if k in SEED else np.zeros((h,w),bool);c=paint(k,old,bg)
        if k in WARM:
            m=walls(old,(~bg)+1e-3)*np.clip((lum(c)-40)/30,0,1);m[grow(bg,1)]=0
            if k=='6cede788':m[:1312,:1402]=0   # rock face, partly over the colour limit: a shift in patches
            c+=m[...,None]*SHIFT
        inner=~grow(~bg,4)
        for y,x,Y,X in KEEP.get(k,[]):c[y:Y,x:X]=old[y:Y,x:X]
        c*=old.mean()/c.mean()
        c[inner]=old[inner]
    finish(k,np.concatenate([c,a[...,3:].astype(float)],2),count);fan.check(k)
    if k!='5eaa470a':print(k,'holds',contrast(k),flush=True)
if __name__=='__main__':
    # self-check: a known shift is found and undone
    r=np.random.default_rng(1);t=R.blur(r.normal(size=(512,512)),3)*900+128;u=np.roll(t,(5,-7),(0,1));i,j,s=shift(t,u,16);assert (i,j)==(5,-7) and s>4.5
    (D/'maps').mkdir(exist_ok=True)
    for k in sys.argv[1:] or [*SEED,'6cede788']:
        g=fan.cpu()
        try:build(k)
        finally:g.close()
