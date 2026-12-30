"""Colour maps that are not redrawn yet, by visible area: every draw of the saved lists counts the surface (m2) of its mesh part, found by map and triangle count. -> rank.tsv
shortcut: size on screen is not in the lists, so distance is left out; far atlases are named so and are ranked apart."""
import sys,os,re,gzip,json,pickle,collections as C;from pathlib import Path
D=Path(__file__).resolve().parent;F=D.parent;T=F.parent;os.nice(19);sys.path[:0]=[str(T/'holds'),str(F/'twins')]
import numpy as np
cache=D/'area.pkl'
if not cache.exists():
    import holds as H;import extract
    A=C.defaultdict(list);bad=0
    try:H.mesh(0)   # only loads the archive index
    except Exception:pass
    for i in H._mesh[0][extract.MESH]:
        try:n,t,k=H.mesh(i)
        except Exception:bad+=1;continue
        a=np.linalg.norm(np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]),axis=1)/2
        for x in np.unique(k):
            g=k==x
            if x:A[str(x)].append((int(g.sum()),float(a[g].sum())))
    print('meshes unreadable',bad);cache.write_bytes(pickle.dumps(dict(A)))
A=pickle.loads(cache.read_bytes());W=T.parent
names=json.loads((W/'night/names.json').read_text());from twins import target
done={p.stem for d in(F/'accepted/maps',F/'accepted2/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps',T/'textures-first/maps',T/'maps') for p in d.glob('*.tex')}
by={k:C.defaultdict(list) for k in A}
for k,v in A.items():
    for n,a in v:by[k][n].append(a)
mean={k:sum(a for _,a in v)/max(1,sum(n for n,_ in v)) for k,v in A.items()}
area,calls,frames,exact=C.Counter(),C.Counter(),C.defaultdict(set),C.Counter();fs=[*(W/'night/shots').glob('*.gz'),*(W/'look').glob('*.gz'),*(W.parent/'outputs/Rome-x3').glob('*.gz')]
for f in fs:
    for l in gzip.open(f,'rt'):
        m=re.match(r'\d+ тр (\d+) .* текст (.*)',l)
        if not m:continue
        t=int(m[1])
        for k in {x.zfill(8) for x in m[2].split()}:
            if k not in names or names[k][5] not in('dif','veg'):continue
            b=by.get(k,{}).get(t);area[k]+=float(np.median(b)) if b else mean.get(k,.02)*t;exact[k]+=bool(b);calls[k]+=1;frames[k].add(f.name)
log=C.Counter()
for f in (T/'live').glob('log-*.txt'):
    s=set(re.findall(r'(?<![0-9a-f])[0-9a-f]{8}(?![0-9a-f])',f.read_text(errors='replace')))
    for k in s:log[k]+=1
tot=sum(area.values());out=['key\tname\tkind\tsize\tarea%\tcalls\tframes\texact%\tlive logs\tdone']
for k,a in area.most_common():
    n=names[k];out.append(f'{k}\t{n[0]}\t{n[5]}\t{n[1]}x{n[2]}\t{100*a/tot:.3f}\t{calls[k]}\t{len(frames[k])}\t{100*exact[k]//calls[k]}\t{log[k]}\t{"yes" if k in done else ""}')
(D/'rank.tsv').write_text('\n'.join(out)+'\n');print(len(fs),'lists; share of area already redrawn %.1f%%'%(100*sum(a for k,a in area.items() if k in done)/tot),'keys',len(area))
