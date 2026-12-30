"""Bump ratio of every normal map we changed: strength of the slopes in 80-320 waves per tile (6-26 px at 2048), ours / game: rms (what geometry measured) and median (joints and edges weigh less). -> scan.tsv"""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path[:0]=[str(D.parent),str(D.parent/'twins')]
from review import *
from twins import name
from concurrent.futures import ProcessPoolExecutor
A=[F/'accepted2/maps',F/'accepted/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps']
def xy(p):
    a,f=R.read(p);a=a.astype(float);return np.stack((a[...,3],a[...,1]) if f=='DXT5' else (a[...,0],a[...,1]))/127.5-1
def band(m,a,b):return np.stack([R.blur(c,a)-R.blur(c,b) for c in m])
def slope(m):
    """size of the slope of the fine relief, per texel"""
    h,w=m.shape[1:];r=np.hypot(np.fft.fftfreq(h)[:,None]*h,np.fft.rfftfreq(w)[None]*w);z=np.sqrt((1-(m**2).sum(0)).clip(.05,1));k=(r>=80)&(r<320)
    return np.hypot(*[np.fft.irfft2(np.fft.rfft2(c/z)*k,(h,w)) for c in m])
def one(p):
    o,n=slope(xy(G/p.name)),slope(xy(p));q=max(np.sqrt((o**2).mean()),1e-6),max(np.median(o),1e-6);return p.stem,name.get(p.stem,'?'),p.parts[-3],o.shape,round(q[0],4),round(np.sqrt((n**2).mean())/q[0],2),round(np.median(n)/q[1],2)
if __name__=='__main__':
    c={}
    for d in A:
        for p in d.glob('*.tex'):
            if name.get(p.stem,'').endswith('NormalMap'):c.setdefault(p.stem,p)
    c={k:p for k,p in c.items() if (G/p.name).exists() and p.read_bytes()!=(G/p.name).read_bytes()}
    with ProcessPoolExecutor(4) as e:r=sorted(e.map(one,c.values()),key=lambda x:-x[5])
    (D/'scan.tsv').write_text('key\tname\tfrom\tsize\tgame rms\tratio rms\tratio median\n'+''.join('\t'.join(map(str,x))+'\n' for x in r));print(len(r))
