"""holds.py NEW_FOLDERS...: hold contrast, game | build11 | new (first folder that has the key)"""
import sys;from pathlib import Path
C=Path(__file__).resolve().parent;F=C.parent;fs=sys.argv[1:];sys.argv=['x',fs[0]];sys.path[:0]=[str(F/'level2')]
import numpy as np,pairs
from tone import Maps
E,N=Maps(str(F.parent/'build11/maps')),Maps(*fs,str(F.parent/'build11/maps'));D={};al=[]
for L,ln,name in pairs.P:
    v=[[pairs.luma(l,m) for l in L[:2]] for m in(pairs.OLD,E,N)]
    if any(x[0] is None for y in v for x in y):continue
    s=[pairs.st(y[0][0],y[1][0]) for y in v];D.setdefault((str(v[2][0][1]),str(v[2][1][1])),[]).append(s+[v[0][0][0],v[2][0][0],v[0][1][0],v[2][1][0]]);al.append(s)
a=abs(np.array(al));print(len(a),'holds, median game %.3f build11 %.3f new %.3f'%tuple(np.median(a,0)),'| under .15: %.3f %.3f %.3f'%tuple((a<.15).mean(0)))
for k,g in sorted(D.items(),key=lambda x:np.median(abs(np.array(x[1])[:,2]))-np.median(abs(np.array(x[1])[:,0]))):
    g=np.array(g);m=np.median(abs(g[:,:3]),0)
    if len(g)>=8 and (m[2]<m[0]-.03):print(*k,len(g),'%.2f %.2f %.2f'%tuple(m),'signed %.2f > %.2f'%(np.median(g[:,0]),np.median(g[:,2])),'hold %.3f>%.3f wall %.3f>%.3f'%tuple(np.median(g[:,3:],0)))
