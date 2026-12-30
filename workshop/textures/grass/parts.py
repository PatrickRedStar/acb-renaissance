"""parts.py prep|paint|build|sheet: like fan.py, but large tiles are painted as N x N overlapping parts that wrap around the
tile (so its own edges have no seam), cut along the least visible line. The flower strip is painted as 2 x 2 cells."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
import fan,core;from core import *;from concurrent.futures import ThreadPoolExecutor
N={'329d5179':3,'4ed71250':2};OV=256;SAME={'ad2142e5':'329d5179'};CELLS=((0,3,4,5),(6,7,0,3))   # cells 1 and 2 of the strip are empty
def crop(a,y,x,s):return np.roll(a,(-y,-x),(0,1))[:s,:s]
def old(k):return R.read(G/(k+'.tex'))[0]
def cut(e):
    """Least-cost top-to-bottom path through e."""
    c=e.copy();h,w=c.shape
    for y in range(1,h):
        p=np.pad(c[y-1],1,constant_values=np.inf);c[y]+=np.minimum(np.minimum(p[:-2],p[1:-1]),p[2:])
    s=np.empty(h,int);s[-1]=c[-1].argmin()
    for y in range(h-2,-1,-1):
        l=max(0,s[y+1]-1);s[y]=l+c[y,l:s[y+1]+2].argmin()
    return s
def join(ps,size):
    """Parts side by side along axis 1, each OV wider than its step, wrapped into a ring of `size`."""
    n=len(ps);at=[round(i*size/n) for i in range(n+1)];out=np.zeros((ps[0].shape[0],size,3),np.float32);xs=np.arange(OV)[None]
    for i,p in enumerate(ps):
        step=at[i+1]-at[i];out[:,at[i]:at[i+1]]=p[:,:step]
    for i,p in enumerate(ps):
        q=ps[i-1];step=at[i]-at[i-1] if i else size-at[-2];a,b=q[:,step:step+OV].astype(np.float32),p[:,:OV].astype(np.float32)
        e=((a-b)**2).sum(2);e[:,:8]=e[:,-8:]=1e9;w=np.clip((xs-cut(e)[:,None])/4+.5,0,1)[...,None]
        out[:,at[i]:at[i]+OV]=a*(1-w)+b*w
    return out
WHITE=((368,752),(1936,1264),(3600,1360),(1872,2000),(1136,208),(3824,208))   # white flowers that would repeat with the tile
def hide(t,r=24):
    """Cover each flower with the nearby grass that fits its rim best."""
    t=t.copy();g=np.hypot(*np.mgrid[-r:r,-r:r]);w=np.clip((r-g)/6,0,1)[...,None];rim=g>r-7
    for y,x in WHITE:
        m=t[y-40:y+40,x-40:x+40].min(2)>150;assert m.any(),(y,x);d=np.argwhere(m)-40;d=d[np.hypot(*d.T)<30];y,x=(np.median(d,0)+(y,x)).astype(int)
        cut=lambda b,a:t[y+b-r:y+b+r,x+a-r:x+a+r].astype(float);here=cut(0,0)
        c=[cut(b,a) for b in range(-150,151,10) for a in range(-150,151,10) if max(abs(a),abs(b))>2*r]
        best=min((q for q in c if q.min(2).max()<140),key=lambda q:((q-here)[rim]**2).sum())
        t[y-r:y+r,x-r:x+r]=(here*(1-w)+best*w+.5).astype(np.uint8)
    return t
def tile(k):   # one row in memory at a time: the owner is playing
    n=N[k];o=old(k)[...,:3].copy();S=len(o);s=-(-S//n)+OV;at=[round(i*S/n) for i in range(n)]
    pic=lambda y,x:Image.open(D/k/f'q{y}{x}/new.png').convert('RGB')
    mean=np.mean([np.asarray(pic(y,x)).mean((0,1)) for y in range(n) for x in range(n)],0);om=o.mean((0,1))
    low=lambda a:np.stack([np.asarray(Image.fromarray(a[...,i]).resize((4,4),4).resize((s,s),2)) for i in range(3)],2)
    def part(y,x):
        p=np.asarray(pic(y,x).resize((s,s),3)).astype(np.float32);q=low(crop(o,at[y],at[x],s).astype(np.float32)) if k!='4ed71250' else om.astype(np.float32)   # the old field has seams as broad stripes
        return p*np.clip(q*(mean/om).astype(np.float32)/low(p),.6,1.6)   # one tone for all parts
    u8=lambda a:(a+.5).clip(0,255).astype(np.uint8)
    rows=[u8(join([part(y,x) for x in range(n)],S)).transpose(1,0,2) for y in range(n)]
    t=u8(join(rows,S)).transpose(1,0,2)
    return hide(t) if k=='329d5179' else t
def strip():
    o=old('c9c6c572');c=o[...,:3].astype(float)
    for j,q in enumerate(CELLS):
        a=np.asarray(Image.open(D/f'c9c6c572/q{j}/new.png').convert('RGB').resize((1024,1024),3)).astype(float)
        for i,n in enumerate(q):
            if j and i>1:continue   # filler
            z=np.s_[n*512:n*512+512];p=a[i//2*512:i//2*512+512,i%2*512:i%2*512+512];v=o[z][...,3]>=96
            m,t=p[v].mean(0),o[z][...,:3][v].mean(0);c[z]=p*(.4+.6*t/m)*t.mean()/((.4+.6*t/m)*m).mean()
    return c
def paint(k):
    k=SAME.get(k,k)
    if k in N or k=='c9c6c572':return Image.fromarray(tile(k) if k in N else (strip()+.5).clip(0,255).astype(np.uint8))
    return PAINT(k)
PAINT,core.paint=core.paint,paint
RUN=subprocess.run
def run(a,**kw):
    if 'lit/2d38ef06.jpg' not in a:
        w='w_'+Path(a[3]).stem+'.tex'   # no height map in the game: the preview must not cast shadows from one either
        if not (G/w).exists():shutil.copyfile(D/'old'/w,D/'maps'/w)
        return RUN(a,**kw)
    s=Image.new('RGB',(910,1820))   # lit.py needs a normal of 900 texels or more, this one has 512: show the colour only
    for i,p in enumerate((G,D/'maps')):s.paste(Image.fromarray(R.read(p/'2d38ef06.tex')[0][:900,:900,:3]),(0,i*910))
    s.save(a[3],quality=92)
subprocess.run=run
def put(d,rgb,text):d.mkdir(parents=True,exist_ok=True);Image.fromarray(rgb.astype(np.uint8)).resize((1536,1536),3).save(d/'old.png');(d/'prompt.txt').write_text(text+'\n')
def prep():
    prep_strip();fan.prep(['2d38ef06','6123f783'])
    for k,n in N.items():
        o=old(k)[...,:3];S=len(o)
        for y in range(n):
            for x in range(n):put(D/k/f'q{y}{x}',crop(o,round(y*S/n),round(x*S/n),-(-S//n)+OV),fan.TILE+spec[k]['text'])
def prep_strip():
    o=old('c9c6c572');m=o[...,3]>=96;c=[]
    for i in range(8):   # smooth fill between the leaves, no squares and no dark backing for the painter to copy
        z=np.s_[i*512:i*512+512];v=m[z].astype(float)[...,None];p=o[z][...,:3]*v
        low=lambda a:np.stack([R.blur(a[...,j],25) for j in range(a.shape[2])],2)
        c.append(np.where(v>0,o[z][...,:3],low(p)/np.maximum(low(v),1e-4)))
    c=np.concatenate(c).clip(0,255)
    for j,q in enumerate(CELLS):
        e=[c[n*512:n*512+512] for n in q];put(D/f'c9c6c572/q{j}',np.concatenate([np.concatenate(e[:2],1),np.concatenate(e[2:],1)]),fan.ATLAS+spec['c9c6c572']['text'])
def dirs():return sorted(p.parent for p in D.glob('*/**/prompt.txt'))
if __name__=='__main__':
    t=np.random.default_rng(0).random((600,900,3));assert np.allclose(join([np.roll(t,-i*300,1)[:,:300+OV] for i in range(3)],900),t,atol=1e-6)   # equal parts give the picture back
    c,ks=sys.argv[1],sys.argv[2:] or list(M)
    if c=='prep':prep();print(len(dirs()),'paintings')
    if c=='paint':
        with ThreadPoolExecutor(17) as e:r=list(e.map(lambda d:subprocess.run([str(fan.F/'run1.sh'),str(d)]).returncode,dirs()))
        sys.exit(int(any(r)))
    if c=='build':sys.exit(fan.make(ks))
    if c=='sheet':fan.sheet()
