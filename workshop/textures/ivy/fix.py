"""Colour fix of three paintings: KEY/new1.png -> KEY/new.png. CPU only."""
import sys;sys.dont_write_bytecode=True
sys.path[:0]=['..']
from core import *
from PIL import ImageFilter as F
W=np.array([.3,.59,.11])
def flt(m,f):return np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(f))/255.
def step(x,a,b):x=np.clip((x-a)/(b-a),0,1);return x*x*(3-2*x)
def sat(c,s):l=(c@W)[...,None];return l+s*(c-l)
def ratio(col):col=np.array(col,float);return col/(col@W)
def load(k):
    c=np.asarray(Image.open(D/k/'new1.png').convert('RGB')).astype(float);n=c.shape[0]
    vis=np.asarray(Image.fromarray(R.read(G/(k+'.tex'))[0][...,3]).resize((n,n),3))>=96
    return c,grow(vis,3)
def fill(c,vis):   # mask the painter left black: nearest painted colour, softened
    dark=vis&(c.max(2)<30);ok=(c.max(2)>=30)&~grow(dark,2);f=bleed(c,ok)
    soft=np.stack([R.blur(f[...,i],3) for i in range(3)],2);return np.where((vis&~ok)[...,None],soft,c)
def vine(k):
    c,vis=load(k);r,g,b=c.transpose(2,0,1)
    leaf=(g>r*1.04)&(g>b*1.25)&vis
    core=flt(leaf,F.MaxFilter(9))>.5                                   # close veins
    for _ in range(5):core=flt(core,F.MinFilter(9))>.5                 # stems vanish
    for _ in range(7):core=flt(core,F.MaxFilter(9))>.5
    lf=np.clip(R.blur((core&vis).astype(float),1.5),0,1)[...,None]
    c=fill(c,vis);l=c@W;n=len(c);row=np.arange(n)[:,None]
    top=core&vis&(row<.27*n);low=core&vis&(row>=.27*n);assert top.sum()>.1*low.sum()
    # top leaf: brightness and hue of the three lower ones, a touch lighter
    mt,ml=c[top].mean(0),np.median(c[low],0);st,sl=l[top].std(),l[low].std()
    t=((l-l[top].mean())*sl/st*.6+l[low].mean()*1.1)[...,None]*(.9*ratio(ml)+.1*ratio(mt))
    out=np.where((row<.27*n)[...,None],t,c)
    # red or brown rims of a leaf become leaf green
    red=step(out[...,0]/np.maximum(out[...,1],1),.9,1.02)*(sat_of(out)>.2);lo=out@W
    out=out+red[...,None]*(lo[...,None]*ratio(ml)*.95-out)
    # stem and stalks: one olive brown, light and shade compressed
    s=vis&~core;lm=np.median(l[s]);st=(62*np.clip(l/lm,.4,2.2)**.45)[...,None]*ratio((98,94,62))
    return sat(st*(1-lf)+out*lf,1),vis
def sat_of(c):return 1-c.min(2)/np.maximum(c.max(2),1)
def net(k):
    c,vis=load(k);c=fill(c,vis);l=c@W;x=(c[...,0]-c[...,1])/np.maximum(l,1);brown=step(x,.0,.14)
    green=(x<-.06)&vis;b=(brown>.5)&vis
    thick=b.copy()
    thick=flt(thick,F.MinFilter(7))>.5
    for _ in range(3):thick=flt(thick,F.MaxFilter(5))>.5
    hole=grow(~vis,9)   # old wall colour sits only along the mask edge; vis is 3 px wider than the mask
    near=hole&(flt(R.blur(green.astype(float),7)>.33,F.MaxFilter(5))>.5)
    rim=np.clip(R.blur((b&~thick&near).astype(float),1)*1.4,0,1)[...,None]
    mg=c[green].mean(0);gl=R.blur(l*green,6)/np.maximum(R.blur(green.astype(float),6),.05)
    leaf=(.5*l+.5*np.minimum(gl,90))[...,None]*ratio(mg)
    wood=(l*.92)[...,None]*ratio((86,71,54))
    out=c+brown[...,None]*(wood-c);out=out+rim*(leaf-out)
    lime=step(c[...,0]/np.maximum(c[...,1],1),.62,.85)*step(c[...,1],110,170)*(1-brown)   # calm the brightest young leaves
    return out*(1-.18*lime[...,None]),vis
for k,fn in (('62e8a17a',vine),('03e54c74',vine),('aa762694',net)):
    c,vis=fn(k);old=np.asarray(Image.fromarray(R.read(G/(k+'.tex'))[0][...,:3]).resize(c.shape[:2],3)).astype(float)
    ch=lambda q:np.abs(q-(q@W)[...,None])[vis].mean()/(q[vis]@W).mean()
    a,b=ch(old),ch(c);c=sat(c,min(1,(a+b)/2/b) if fn is vine else .85)
    print(k,'chroma old %.2f painting %.2f now %.2f'%(a,b,ch(c)))
    Image.fromarray(np.where(vis[...,None],c,0).clip(0,255).astype(np.uint8)).save(D/k/'new.png')
