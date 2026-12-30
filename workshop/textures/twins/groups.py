import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parent),str(Path(__file__).resolve().parents[1])]
from twins import *
import core;R=core.R
import numpy as np
A=D.parent/'accepted/maps';by=C.defaultdict(list)
for k,c in crc.items():by[c].append(k)
def hd(p):return p.open('rb').read(20) if p.exists() else None
print('--- unindexed: header and pixels of our source key against the real key; relief old/new; everybody who shares the pixels')
for k in sorted({p.stem.removeprefix('w_') for p in (T/'build04/unindexed').glob('*.tex')}):
    r=real(k);a=R.read(G/f'{r}.tex')[0].astype(int);o=G/f'{k}.tex';b=R.read(o)[0].astype(int) if o.exists() else None
    same=b is not None and a.shape==b.shape;n=R.read(A/f'{k}.tex')[0].astype(int)
    print(k,r,'head',hd(G/f'{r}.tex')==hd(A/f'{k}.tex'),'game diff',round(float(abs(a-b).mean()),2) if same else 'n/a','ours diff',round(float(abs(a-n).mean()),1) if n.shape==a.shape else n.shape,'std',a[...,:3].std((0,1)).round(1),'height',(G/f'w_{r}.tex').exists(),(A/f'w_{k}.tex').exists(),[name[x] for x in by[crc[k]]])
print('--- accepted normals that several textures of different names share')
for p in sorted(A.glob('*.tex')):
    k=p.stem
    if k in crc and name[k].endswith('NormalMap') and int(k,16) in target:
        g=sorted({name[x] for x in by[crc[k]]})
        if len(g)>1:print(k,g)
