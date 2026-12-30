"""Narrow maps: strips.py pack -> KEY_p/old.png (two overlapping halves side by side); strips.py join -> KEY/new.png."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
def pack(a):n=len(a)//2;o=n//16;return np.concatenate([a[:n+o],a[n-o:]],1)
def join(p):
    q=p.shape[1]//2;n=len(p)*16//17;o=len(p)-n;a,b=p[:,:q].astype(float),p[:,q:].astype(float);o2=2*o   # overlap 2*o rows
    t=np.linspace(0,1,o2)[:,None,None];return np.concatenate([a[:-o2],a[-o2:]*(1-t)+b[:o2]*t,b[o2:]])
z=np.random.default_rng(0).integers(0,255,(2048,64,3));assert np.abs(join(pack(z))-z).max()<1e-9
for k in ('7e14a275','15f81944'):
    d=D/(k+'_p');old=R.read(G/(k+'.tex'))[0][...,:3]
    if sys.argv[1]=='pack':d.mkdir(exist_ok=True);Image.fromarray(pack(old)).resize((1536,1536),3).save(d/'old.png');(d/'prompt.txt').write_text((D/k/'prompt.txt').read_text())
    else:
        h,w=old.shape[:2];p=np.asarray(Image.open(d/'new.png').convert('RGB').resize((2*w,h//2*17//16),3));Image.fromarray(join(p).round().astype(np.uint8)).save(D/k/'new.png')
