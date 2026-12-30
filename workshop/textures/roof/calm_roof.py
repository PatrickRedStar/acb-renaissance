"""Calmer roof tiles after the first look in the game: less orange, some tiles browner, olive moss in the recesses. Colour only -> accepted2/maps.
fc1f7b74 is the near roof, f0359df5 the far one; both end at the same mean hue, so the change with distance does not show."""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D.parent))
from review import *
W=np.array([.3,.59,.11]);O=F/'accepted2/maps';rng=np.random.default_rng(7);S=Image.new('RGB',(1920,960));ref=None
def noise(h,w,s):
    n=R.blur(rng.normal(size=(h,w)),s);return n/n.std()
for i,(k,cell,moss) in enumerate((('fc1f7b74',.085,.4),('f0359df5',.03,.15))):
    g=G/(k+'.tex');a,_=R.read(F/'accepted/maps'/g.name);old=R.read(g)[0][...,:3].astype(float);c=a[...,:3].astype(float);h,w=c.shape[:2];side=max(h,w)
    l=(c@W)[...,None];ch=c/np.maximum(l,4)
    lo=(old@W)[...,None];och=np.stack([R.blur((old/np.maximum(lo,4))[...,j],side*cell/2) for j in range(3)],2)   # the game's own drift from tile to tile
    n=1/(1+np.exp(-2.2*(noise(h,w,side*cell/2)-.3)))[...,None]          # about a third of the tiles
    ch=ch*(1-.45*n)+och*.45*n                                            # those lean to the old brown
    ch=1+(ch-1)*.85
    dark=1/(1+np.exp((l-R.blur(l[...,0],side/60)[...,None])/5+.6))       # joints and recesses
    m=dark*(1/(1+np.exp(-3*(noise(h,w,side/45)-.5))))[...,None]*moss       # moss only in patches
    ch=ch*(1-m)+np.array([.98,1.12,.55])*m;c=ch*l*(1-.12*n)
    if ref is None:ref=c.reshape(-1,3).mean(0);ref=ref/(ref@W)
    else:q=c.reshape(-1,3).mean(0);c=c*(ref/(q/(q@W)))
    c*=(a[...,:3]@W).mean()/(c@W).mean()
    o=g.read_bytes();x5=o[12:16]==b'DXT5';f=O/g.name;R.encode(T/'pack',f,'bc3' if x5 else 'bc1',R.mips(np.concatenate([c.clip(0,255),a[...,3:].astype(float)],2))[:struct.unpack('<4I',o[4:20])[3]])
    z=f.read_bytes();assert len(z)==len(o) and z[:20]==o[:20]
    if x5:
        y=np.frombuffer(z,np.uint8,offset=20).reshape(-1,16).copy();y[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+y.tobytes())
    b=R.read(f)[0][...,:3];v=b.reshape(-1,3).mean(0);print(k,v.round(),'sat %.2f'%((v.max()-v.min())/v.max()),stat(old).round(1)[::2],stat(b).round(1)[::2])
    for j,x in enumerate((old,a[...,:3],b)):
        t=Image.fromarray(x.astype(np.uint8)).resize((236,236),3)
        for u in range(2):
            for r in range(2):S.paste(t,(j*480+u*236,i*480+r*236))
    S.paste(Image.fromarray(b[h//3:h//3+478,w//3:w//3+478]),(1440,i*480))
S.save(D/'sheet.jpg',quality=92)
