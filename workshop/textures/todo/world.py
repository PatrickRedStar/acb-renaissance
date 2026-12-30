"""Whole Rome, also where no list was saved: surface (m2) of every placed mesh with holds, first and second layer, per colour map that is not redrawn. -> world.tsv"""
import sys,os,json,collections as C;from pathlib import Path
D=Path(__file__).resolve().parent;F=D.parent;T=F.parent;os.nice(19);sys.path[:0]=[str(T/'holds'),str(F/'twins')]
import numpy as np,holds as H,extract
from tone import Skin
from twins import target,real,name,meta
try:H.mesh(0)
except Exception:pass
M=H._mesh[0][extract.MESH];print('meshes in archive',len(M));place=C.Counter(i for _,_,ids,_ in H.index() for i in ids if i in M);print('placed',len(place),sum(place.values()))
A=C.Counter();B=C.Counter();who=C.defaultdict(C.Counter);bad=0
for i in M:
    try:s=Skin(i)
    except Exception:bad+=1;continue
    if any(x in s.name for x in('LOD1','LOD2','LOD3')):continue
    a=np.linalg.norm(np.cross(s.tri[:,1]-s.tri[:,0],s.tri[:,2]-s.tri[:,0]),axis=1)/2;w=s.w.mean(1) if len(s.w) else a*0
    for lay,g in((s.key,np.where(s.second!='',1-w,1)),(s.second,w)):
        for k in np.unique(lay):
            if not k:continue
            v=float((a*g)[lay==k].sum());A[str(k)]+=v*place.get(i,0);B[str(k)]+=v;who[str(k)][s.name]+=v*max(place.get(i,0),.01)
done={p.stem for d in(F/'accepted/maps',F/'accepted2/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps',T/'textures-first/maps',T/'maps') for p in d.glob('*.tex')}
R=C.Counter();S=C.Counter()
for k in B:
    r=real(k)
    if r:R[r]+=A[k];S[r]+=B[k]
t=sum(R.values());out=['key\tname\tsize\tplaced m2\tshare%\tmesh m2\tdone\tused by']
for k in sorted((k for k in R if int(k,16) in meta),key=lambda k:(-R[k],-S[k])):
    u=[x for q in B if real(q)==k for x in who[q].most_common(2)];out.append(f'{k}\t{name.get(k)}\t{meta[int(k,16)][1]}x{meta[int(k,16)][2]}\t{R[k]:.0f}\t{100*R[k]/t:.3f}\t{S[k]:.0f}\t{"yes" if k in done else ""}\t{",".join(x for x,_ in u[:3])}')
(D/'world.tsv').write_text('\n'.join(out)+'\n');print('unreadable',bad,'redrawn share of placed surface %.1f%%'%(100*sum(v for k,v in R.items() if k in done)/t),'keys',len(R),'left',sum(k not in done for k in R))
