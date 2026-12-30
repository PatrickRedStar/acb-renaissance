"""Shared core: spec.json + KEY/new.png -> maps/*.tex, lit/*.jpg in the current family folder. CPU only.
Wraps tools/redraw/redraw.py: exact alpha blocks, colour under holes, visible-area tone, odd normal sizes."""
import os
for v in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ[v]='2'
import json,shutil,struct,subprocess,sys
from pathlib import Path
sys.dont_write_bytecode=True
D=Path.cwd();T=Path(__file__).resolve().parents[1];sys.path[:0]=[str(T.parent/'tools/redraw')]
import redraw as R,numpy as np
from PIL import Image
G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
# key: normal (None: the game has none), depth, tone, layout, atlas, hole colour in the painting (None: no holes)
spec=json.loads((D/'spec.json').read_text()) if (D/'spec.json').exists() else {}
M={k:(v.get('normal'),v.get('depth',0),v.get('tone',.6),v.get('layout',.75),int(v.get('atlas',0)),v.get('hole')) for k,v in spec.items()}
def head(p):b=p.open('rb').read(20);return struct.unpack('<4I',b[4:20])
def grow(m,n):
    for _ in range(n):m=m|np.roll(m,1,0)|np.roll(m,-1,0)|np.roll(m,1,1)|np.roll(m,-1,1)
    return m
def bleed(c,src):
    """Fill every texel outside src from the nearest level of a weighted pyramid."""
    lev=[(c*src[...,None],src.astype(float)[...,None])]
    while max(lev[-1][0].shape[:2])>1:
        a,w=lev[-1];lev.append(tuple(R.mips(x)[1]*1. for x in (a,w)) if max(a.shape[:2])>1 else None)
    out=None
    for a,w in reversed(lev):
        v=a/np.maximum(w,1e-9)
        if out is not None:
            up=np.repeat(np.repeat(out,-(-a.shape[0]//out.shape[0]),0),-(-a.shape[1]//out.shape[1]),1)[:a.shape[0],:a.shape[1]]
            v=np.where(w>1e-6,v,up)
        out=v
    return out
def flat(k,n,w,h):
    if not (D/'old'/(n+'.tex')).exists():(D/'old'/(n+'.tex')).write_bytes(b'HD01'+struct.pack('<2I4sI',w,h,b'DXT1',1)+struct.pack('<HHI',0x7bef,0x7bef,0)*(w//4*(h//4)))
    if not (D/'old'/('w_'+k+'.tex')).exists():(D/'old'/('w_'+k+'.tex')).write_bytes(b'HD01'+struct.pack('<4I',w,h,50,1)+b'\x80'*(w*h))
def step(l):
    """Soft brightness step across the wrap of axis 0 over the usual step inside; 1 is no seam."""
    l=np.stack([np.convolve(np.r_[r[-20:],r,r[:20]],np.ones(41)/41,'valid') for r in l]);n=len(l)
    s=lambda i:np.abs(l[np.arange(i,i+6)%n].mean(0)-l[np.arange(i-6,i)%n].mean(0)).mean()
    return s(0)/np.median([s(i) for i in range(60,n-60,23)])
def seamless(a,part=.06):
    """Per direction the least visible of: untouched, step of the edge rows (as in redraw.py), step of two edge bands.
    The edge rows alone put a seam into a painting that already wraps: a thread, a joint or grain there counts as a step."""
    for axis in (0,1):
        a=np.moveaxis(a,axis,0);n,m=a.shape[:2];k=max(2,int(n*part));q=max(2,n//50);ramp=(1-np.arange(k)/k)[:,None,None]
        low=np.exp(-(np.fft.rfftfreq(m)*40)**2)[:,None];best=None
        for gap in (None,a[0]-a[-1],np.median(a[:q],0)-np.median(a[-q:],0)):
            c=a.copy()
            if gap is not None:g=np.fft.irfft(np.fft.rfft(gap/2,axis=0)*low,m,axis=0)*ramp;c[:k]-=g;c[-k:]+=g[::-1]
            s=step(R.fit(c@np.array([[.3],[.59],[.11]]),1024,1024)[...,0])
            if best is None or s<best[0]*.95:best=s,c
        a=np.moveaxis(best[1],0,axis)
    return a
R.seamless=seamless
def paint(k):return Image.open(D/k/'new.png').convert('RGB')
def build(k):
    normal,depth,tone,layout,atlas,hole=M[k];n=normal or 'flat_'+k
    for f in (k,n,'w_'+k):
        if (G/(f+'.tex')).exists():shutil.copyfile(G/(f+'.tex'),D/'old'/(f+'.tex'))
    w,h,_,count=head(G/(k+'.tex'));flat(k,n,w,h);was,_=R.read(G/(k+'.tex'));old=was[...,:3].astype(float)
    c=np.asarray(paint(k).resize((w,h),3)).astype(float);vis=np.ones((h,w),bool)
    if hole is not None:
        vis=was[...,3]>=96 if hole!='opaque' else old.max(2)>=10
        # painted hole colour that spilled over a visible edge is not material: refill it
        spill=(c.min(2)>110) if hole==255 else (c.max(2)<26)
        src=vis&~grow(spill&grow(~vis,8),2)
        if hole!='opaque' :assert src.mean()>.5*vis.mean(),'painting left the mask'
        c=bleed(c,src)
    tmp=D/k/'full.png';tmp.parent.mkdir(exist_ok=True);Image.fromarray((c+.5).clip(0,255).astype(np.uint8)).save(tmp)
    enc=R.encode
    def encode(tool,path,mode,levels):
        if path.stem==k:
            c=levels[0][...,:3];mean,target=c[vis].mean(0),old[vis].mean(0);mix=mean*tone+target*(1-tone)
            c=c*(mix/mean*target.mean()/mix.mean());levels=R.mips(np.concatenate([c,levels[0][...,3:]],2))[:count]
        else:
            q=head(G/(path.stem+'.tex')) if normal else None
            if q and q[:2]!=(w,h):levels=R.mips(R.fit(levels[0].astype(float),*q[:2]))
        enc(tool,path,mode,levels)
    R.encode=encode
    try:s=R.make(tmp,D/'old',k,n,D/'maps',T/'pack',depth,1.,layout,bool(atlas))
    finally:R.encode=enc;tmp.unlink()
    f=D/'maps'/(k+'.tex');b=bytearray(f.read_bytes());o=(G/(k+'.tex')).read_bytes();assert len(b)==len(o) and b[:20]==o[:20],'header '+k
    if o[12:16]==b'DXT5':   # alpha half of every block, all mips
        x=np.frombuffer(b,np.uint8,offset=20).reshape(-1,16).copy();x[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8]
        f.write_bytes(o[:20]+x.tobytes())
    subprocess.run([sys.executable,'-IB',str(T/'lit.py'),f'lit/{k}.jpg',k+':'+n],cwd=D,check=True)
    for m in (n,'w_'+k):
        if not (G/(m+'.tex')).exists():(D/'maps'/(m+'.tex')).unlink()
        else:assert head(G/(m+'.tex'))==head(D/'maps'/(m+'.tex')) and (G/(m+'.tex')).stat().st_size==(D/'maps'/(m+'.tex')).stat().st_size,'header '+m
    print(k,s['mean'],flush=True)
