"""level.py KEY...: give an accepted atlas map the broad brightness of the game's map, strip by strip, so a ledge keeps its contrast with the wall.
Reads accepted/maps, writes level/maps. Hue, grain and drawing stay; alpha blocks are copied. Atlases only: on a tile it would bring the old blotches back."""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D.parent))
from review import *
W=np.array([.299,.587,.114])
def gain(new,old,vis,s):
    f=lambda a:R.blur(np.where(vis,a@W,0.),s)/np.maximum(R.blur(vis.astype(float),s),1e-3)
    return np.clip((f(old)+2)/(f(new)+2),.5,2.)
if __name__=='__main__':
    for k in sys.argv[1:]:
        p=G/(k+'.tex');o=p.read_bytes();src=F/'accepted/maps'/p.name;q=D/'src'/p.name;q.parent.mkdir(exist_ok=True)
        if not q.exists():shutil.copyfile(src,q)
        a,_=R.read(p);b,_=R.read(q);old,c=a[...,:3].astype(float),b[...,:3].astype(float);x5=o[12:16]==b'DXT5'
        vis=a[...,3]>=96 if x5 and (a[...,3]>=96).mean()>.02 else np.ones(a.shape[:2],bool)
        for s in (max(c.shape)/60,max(c.shape)/200):   # strips of an atlas are thin: broad first, then narrow
            c=(c*gain(c,old,vis,s)[...,None]).clip(0,255)
        f=D/'maps'/p.name;n=struct.unpack('<4I',o[4:20])[3];R.encode(T/'pack',f,'bc3' if x5 else 'bc1',R.mips(np.concatenate([c,b[...,3:].astype(float)],2))[:n])
        z=f.read_bytes();assert len(z)==len(o) and z[:20]==o[:20]
        if x5:
            y=np.frombuffer(z,np.uint8,offset=20).reshape(-1,16).copy();y[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+y.tobytes())
        print(k,a.shape,'mean game %.1f was %.1f now %.1f'%tuple((v[vis]@W).mean() for v in(old,b[...,:3],c)),flush=True)
