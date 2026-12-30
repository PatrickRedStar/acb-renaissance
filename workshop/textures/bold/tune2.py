import sys;from pathlib import Path
B=Path(__file__).resolve().parent;F=B.parent;sys.argv=['x',str(F/'tmp/bm')];sys.path[:0]=[str(F/'level2'),str(F/'rings')]
import numpy as np,pairs;L=pairs.LUMA;K='f3b755f5';base={k:pairs.NEW(k).copy() for k in(K,'3d35fdda','469065ea','b1ac1478','8737c7d1')}
def ev(P,o):
    D={}
    for p,a in zip(P,o):
        v=[pairs.luma(l,pairs.NEW) for l in p[0][:2]];D.setdefault((v[0][1],v[1][1]),[]).append((a,abs(pairs.st(v[0][0],v[1][0]))))
    return ' '.join('%s/%s(%d) %.2f>%.2f%s'%(k[0][:4],k[1][:4],len(x),*np.median(np.array(x),0),'!' if np.median(np.array(x),0)[1]<np.median(np.array(x),0)[0]-.02 else '') for k,x in sorted(D.items(),key=lambda q:-len(q[1])) if len(x)>=8)
for h,gs in(('3d35fdda',(1,1.06,1.12,1.18)),('469065ea',(1,.94,.88)),('b1ac1478',(1,.96,.92)),('8737c7d1',(1,.95,1.05))):
    P=[p for p in pairs.P if any((l[0]==h).any() for l in p[0][:2])];Q=[];o=[]
    for p in P:
        v=[pairs.luma(l,pairs.OLD) for l in p[0][:2]]
        if all(x[0] is not None for x in v):Q.append(p);o.append(abs(pairs.st(v[0][0],v[1][0])))
    for t in(1.,1.04):
        pairs.NEW.c[K]=(base[K]*t).clip(0,1)
        for g in gs:
            pairs.NEW.c[h]=(base[h]*g).clip(0,1);print(h,'plaster %.2f hold %.2f |'%(t,g),ev(Q,o),flush=True)
        pairs.NEW.c[h]=base[h]
