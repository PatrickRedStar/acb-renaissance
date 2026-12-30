"""Missions and other towns: surface of every mesh once (no placement known), per map that is not redrawn. -> others.tsv"""
import sys,os,json,collections as C;from pathlib import Path
D=Path(__file__).resolve().parent;F=D.parent;T=F.parent;os.nice(19);sys.path[:0]=[str(T/'holds'),str(F/'twins')]
import numpy as np,holds as H,extract,tempfile
from twins import real,name,meta
extract.HERE=Path(tempfile.mkdtemp(dir=D))     # no caches left behind
key={}
for k,n in name.items():key.setdefault(n,k)
done={p.stem for d in(F/'accepted/maps',F/'accepted2/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps',T/'textures-first/maps',T/'maps') for p in d.glob('*.tex')}
A=C.Counter();W=C.defaultdict(C.Counter)
for f in sorted(extract.GAME.glob('DataPC_*.forge')):
    g=f.stem[7:]
    if not g.startswith(('LGS','ACR_Firenze','ACR_Villa','ACR_Spain','ACR_Venezia')):continue
    try:r=extract.index(f.stem)
    except Exception as e:print(g,'unreadable',e);continue
    (extract.HERE/(f.stem+'.pkl')).unlink();X=r[extract.TEX];st={i:next((key.get(X[t][0],'') for t in extract.ids(b,X) if 'Diffuse' in X[t][0]),'') for i,(_,b) in r[extract.SET].items()};mk={}
    for i,(n,b) in r[extract.MESH].items():
        if any(x in n for x in('LOD1','LOD2','LOD3')):continue
        try:m=extract.mesh(b)
        except Exception:continue
        t=m['p'][m['faces']];a=np.linalg.norm(np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]),axis=1)/2
        for q,x in zip(m['sub'],m['material'].tolist()):
            if x not in mk:mk[x]=[st[s] for s in extract.ids(r[extract.MAT].get(x,('',b''))[1],r[extract.SET]) if st.get(s)]
            for k in mk[x][:2]:
                k=real(k)
                if k and k not in done:v=float(a[q[2]:q[2]+q[3]].sum());A[k]+=v;W[k][g]+=v
    print(g,len(r[extract.MESH]),flush=True)
extract.HERE.rmdir();out=['key\tname\tsize\tmesh m2\twhere']
for k,v in A.most_common():
    if int(k,16) in meta:out.append(f'{k}\t{name[k]}\t{meta[int(k,16)][1]}x{meta[int(k,16)][2]}\t{v:.0f}\t{",".join(x for x,_ in W[k].most_common(3))}')
(D/'others.tsv').write_text('\n'.join(out)+'\n')
