"""calm.py [KEY...]: pull stones whose brightness or hue stands out towards their neighbours, so the repeat is less visible.
Only the colour map is written to maps/: grain, seams, alpha, normal and height stay those of waves 1 and 2."""
import os
for v in ('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ[v]='2'
from repeat import *
from PIL import Image
A=np.array([[.3,1,.5],[.59,-1,.5],[.11,0,-1]]);B=np.linalg.inv(A)
# key: normal, folder with the painting and old files, how many sigma a single stone may stand out
K={'e67402af':('921aed1b','wave2',2.6),'0b0e13b5':('f24cd70c','.',3),'4bb8b548':('9cb2e8e8','wave2',2.2),'019539dd':('bfd9f6bb','.',3)}
class Got(Exception):pass
def shipped(k,n,d):
    """The full-size colour exactly as it was before compression."""
    def grab(tool,path,mode,levels):raise Got(levels[0])
    enc,R.encode=R.encode,grab
    try:R.make(D.parent/d/k/'new.png',D.parent/d/'old',k,n,D,None,1.,.6)
    except Got as g:return g.args[0]
    finally:R.encode=enc
def smooth(x,guide,s,eps):
    """Guided filter, periodic: flat inside a stone, sharp at its edge."""
    m=lambda q:R.blur(q,s)
    g,p=m(guide),m(x);a=(m(guide*x)-g*p)/(m(guide*guide)-g*g+eps);return m(a)*guide+m(p-a*g)
def calm(c,old,sigma):
    side=c.shape[0];x=c@A;goal=stat(old)*.98;now=stat(c);out=x.copy();lum=R.blur(x[...,0],side/400);info=[]
    for i in range(3):
        j=[i*2,i*2+1,i*2+6,i*2+7];g=np.minimum(goal[j],now[j]);g[[1,3]]=np.minimum(g[[1,3]],sigma*now[j][[0,2]])
        base=smooth(x[...,i],lum,side/90,150.);dev=base-R.blur(base,side/6)
        def cut(t):return x[...,i]-(dev-t*np.tanh(dev/t))
        def bad(t):
            y=x.copy();y[...,i]=cut(t);s=stat(y@B)[j];return (s>g+.02).any()
        lo,hi=.15,200.
        if not bad(hi):info.append('-');continue
        for _ in range(9):
            t=(lo*hi)**.5
            if bad(t):hi=t
            else:lo=t
        out[...,i]=cut(lo);info.append('%.1f'%lo)
    y=out@B;return y+c.mean((0,1))-y.mean((0,1)),info
if __name__=='__main__':
    (D/'maps').mkdir(exist_ok=True)
    for k in sys.argv[1:] or K:
        n,d,sigma=K[k];q=shipped(k,n,d);c=q[...,:3];old,_=R.read(G/(k+'.tex'))
        have=R.read(D.parent/d/'maps'/(k+'.tex'))[0][...,:3];assert np.abs(have-c).mean()<4,'not the shipped colour'
        y,info=calm(c,old[...,:3].astype(float),sigma)
        o=(G/(k+'.tex')).read_bytes();f=D/'maps'/(k+'.tex');dxt5=o[12:16]==b'DXT5'
        R.encode(T/'pack',f,'bc3' if dxt5 else 'bc1',R.mips(np.concatenate([y,q[...,3:]],2)));b=f.read_bytes();assert len(b)==len(o) and b[:20]==o[:20]
        if dxt5:
            z=np.frombuffer(b,np.uint8,offset=20).reshape(-1,16).copy();z[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+z.tobytes())
        fine=lambda v:(v-np.stack([R.blur(v[...,i],3) for i in range(3)],2)).std()
        print(k,'limits L,RG,YB',info,'grain kept %.3f'%(fine(y)/fine(c)),'seam step %.2f was %.2f'%tuple(np.abs(v[0]-v[-1]).mean()+np.abs(v[:,0]-v[:,-1]).mean() for v in(y,c)),flush=True)
