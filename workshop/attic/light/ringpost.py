"""Full-screen passes of the last complete frame in each saved ACB Watch ring, clipped frames against normal ones."""
import sys,struct,collections
from pathlib import Path
import numpy as np
T=Path(__file__).resolve().parents[2];res={}
F=4096;D=F+4096*256;M=D+262144*32
for t in sys.argv[1:]:
    b=np.fromfile(T/'live/torch/snaps'/t/'acbw.bin','<u4');f=b[F//4:D//4].reshape(-1,64);d=b[D//4:M//4].reshape(-1,8);m=b[M//4:M//4+65536*8 if 0 else M//4+65536*32].reshape(-1,32)
    ok=f[(f[:,0]==f[:,63])&(f[:,0]>0)];last=ok[:,0].max();C=[]
    for k in range(4,0,-1):
        fr=ok[ok[:,0]==last-k]
        if not len(fr):continue
        fr=fr[0];rows=d[(d[:,1]==last-k)&(d[:,0]==d[:,7])];rows=rows[np.argsort(rows[:,0])]
        L=[]
        for r in rows:
            q=m[r[2]%65536] if r[2]<65536 else None
            h=m[m[:,0]==r[2]]
            q=h[0] if len(h) else q
            if q is not None:L.append((r[5],r[4],'%08x'%q[2],'%08x'%q[1],int(q[5]),int(q[6]),int(q[8]),'%x'%q[3],[ '%x'%x for x in q[9:13]]))
        C.append(L)
    res[t]=C;print(t,'last',last,'draws',[len(c) for c in C])
    for x in C[-1][-60:]:
        if x[1]<=2:print('   ',x[0],x[1],'ps',x[2],'vs',x[3],'%dx%d'%x[4:6],'fl%x'%x[6],'rt',x[7],x[8])
