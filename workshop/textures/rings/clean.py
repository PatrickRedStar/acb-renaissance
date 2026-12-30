"""clean.py KEY...: takes the painted curls and small rings (3-12 px) out of calm places of a colour map and puts plain fine sand grain of the same strength there.
Joints, chips, stones and stains stay. Starts from src/, writes accepted2/maps under a temporary name, then renames."""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D))
from scan import *
import os
from PIL import ImageFilter
OUT=F/'accepted2/maps';(D/'src').mkdir(exist_ok=True)
sm=lambda x:x.clip(0,1)**2*(3-2*x.clip(0,1))
def treat(c,k,part=.85):
    """A curl is a thin line, a stone edge is a step: a median keeps the step and drops the line"""
    u=max(c.shape)/2048;l=c@W;im=Image.fromarray(c.clip(0,255).astype(np.uint8));base=np.asarray(im.filter(ImageFilter.MedianFilter(2*round(3.5*u)+1))).astype(float)
    b=c-base;t=b@W;s=np.sqrt(R.blur(t*t,14*u).clip(1e-6))
    dark=sm((-t/s-.8)/1.4)                                                    # deep pores and cracks stay, faint dark sides of the rings go
    q=R.blur(l,4.5*u)-R.blur(l,14*u);e=np.sqrt(R.blur(q*q,5*u).clip(1e-6));m=R.blur(sm((e/np.median(e)-1.7)/1.4),3*u)   # joints and big chips: half strength
    w=(part*(1-dark)*(1-.55*m))[...,None]
    n=np.random.default_rng(int(k,16)).normal(size=l.shape);g=R.blur(n,.6)-R.blur(n,2);h=R.blur(n[::-1],1.5)-R.blur(n[::-1],5);g=g/g.std()*.85+h/h.std()*.5
    return (c-b*w+(g*np.minimum(s,np.median(s)*1.3)*.62)[...,None]*w*(c/np.maximum(l,8)[...,None])).clip(0,255)
def write(k,c,alpha,g):
    o=g.read_bytes();x5=o[12:16]==b'DXT5';f=OUT/(g.name+'.tmp');R.encode(T/'pack',f,'bc3' if x5 else 'bc1',R.mips(np.concatenate([c,alpha],2))[:struct.unpack('<4I',o[4:20])[3]])
    z=f.read_bytes();assert len(z)==len(o) and z[:20]==o[:20],k
    if x5:
        y=np.frombuffer(z,np.uint8,offset=20).reshape(-1,16).copy();y[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+y.tobytes())
    os.replace(f,OUT/g.name)
def work(k):
    s=D/'src'/f'{k}.tex'
    if not s.exists():s.write_bytes(best(k).read_bytes())
    a=R.read(s)[0].astype(float);c=a[...,:3];n=treat(c,k);n*=c.mean((0,1))/n.mean((0,1));write(k,n.clip(0,255),a[...,3:],G/f'{k}.tex')
    v=R.read(OUT/f'{k}.tex')[0][...,:3].astype(float);return k,name[k],*[lines(x) for x in(R.read(G/f'{k}.tex')[0][...,:3].astype(float),c,v)]
if __name__=='__main__':
    with ProcessPoolExecutor(1) as e:
        for r in e.map(work,sys.argv[1:]):print(*r,sep='\t',flush=True)
