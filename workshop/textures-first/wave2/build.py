"""build.py [KEY...]: wave 2 paintings -> maps/*.tex and lit/*.jpg. Wraps tools/redraw/redraw.py unchanged and adds
exact alpha blocks, hidden colour under holes, visible-area tone, odd normal sizes and short mip chains. CPU only."""
import os
for v in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ[v]='2'
import shutil,struct,subprocess,sys
from pathlib import Path
sys.dont_write_bytecode=True
D=Path(__file__).resolve().parent;T=D.parents[1];sys.path[:0]=[str(T.parent/'tools/redraw')]
import redraw as R,numpy as np
from PIL import Image
G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
# key: normal (None: the game has none), depth, tone, layout, atlas, hole colour in the painting (None: no holes)
M={
'a272e01f':(None,0,.6,.5,1,0),
'c972dd49':('a8d43029',3,.6,.75,1,255),
'6df5b969':(None,0,.6,.5,1,0),
'2664fb97':('36570217',4,.6,.75,1,0),
'4960ae37':('f049479c',3,.6,.75,1,0),
'd071d5f2':('bb5a65a5',4,.6,.75,1,0),
'7e5df3fd':('7fda2d65',5,.6,.5,1,None),
'4bb8b548':('9cb2e8e8',5,.6,.3,0,None),
'cd433d35':('8f3acbf7',5,.6,.5,1,'opaque'),
'43ef2c29':(None,0,.6,.5,1,None),
'8e294ee9':('6bd034a2',6,.6,.3,1,None),
'a144a1e6':('a28dae4d',8,.6,.75,0,None),
'56fe7441':('46be990d',4,.6,.75,1,None),
'f5a0c3e0':(None,0,.6,.5,1,0),
'3d955f02':(None,0,.6,.5,0,None),
'e67402af':('921aed1b',8,.6,.75,0,None),
'a9ad9535':('c0998276',6,.6,.75,1,None),
}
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
def paint(k):
    p=D/k/'new.png'
    if k=='a272e01f':p=D.parent/k/'new.png'
    if k!='43ef2c29':return Image.open(p).convert('RGB')
    s=np.zeros((4096,4096,3));W=np.zeros((4096,4096,1));r=np.ones(2176);r[-256:]=np.linspace(1,0,256)
    for i,(y,x) in enumerate(((0,0),(0,1920),(1920,0),(1920,1920))):   # quarters overlap by 256 texels
        a=np.asarray(Image.open(D/k/f'q{i}/new.png').convert('RGB').resize((2176,2176),3)).astype(float)
        w=((r[::-1] if y else r)[:,None]*(r[::-1] if x else r)[None]+1e-6)[...,None]
        s[y:y+2176,x:x+2176]+=a*w;W[y:y+2176,x:x+2176]+=w
    s/=W;o,_=R.read(G/(k+'.tex'));z=np.s_[2399:2445,6:1020]   # the painter dropped the Pantheon inscription: carve the old letters back
    l=o[z][...,:3].mean(2);s[z]*=np.clip(l/(.8*np.median(l)),.3,1)[...,None]
    return Image.fromarray((s+.5).clip(0,255).astype(np.uint8))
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
if __name__=='__main__':
    t=np.zeros((8,8,3));t[0,0]=9;v=np.zeros((8,8),bool);v[0,0]=1;assert (bleed(t,v)==9).all()
    for d in 'old','maps','lit':(D/d).mkdir(exist_ok=True)
    if not (D/'repo').exists():(D/'repo').symlink_to(T.parent)
    bad=0
    for k in sys.argv[1:] or M:
        try:build(k)
        except Exception as e:bad=1;print(k,'FAILED',repr(e))
    sys.exit(bad)
