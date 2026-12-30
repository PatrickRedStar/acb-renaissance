"""fast.py RAW: sequence of distinct pictures seen at 480 looks a second, and how long each stayed"""
import sys,numpy as np
S=sys.argv[1]; f=np.memmap(S+'.raw',np.uint8,'r').reshape(-1,360,640); t=np.loadtxt(S+'.pts')[:len(f)]; f=f[:len(t)]
s=[x[::4,::4].astype(np.int16) for x in f]; runs=[]
for i,x in enumerate(s):
    if runs and abs(x-s[runs[-1][0]]).mean()<.05: runs[-1][1]=i; continue
    k=next((j for j in range(1,min(9,len(runs))) if abs(x-s[runs[-1-j][0]]).mean()<.05),0)
    runs.append([i,i,k])
dur=[(t[r[1]]-t[r[0]])*1000 for r in runs]; b=[(j,r[2]+1) for j,r in enumerate(runs) if r[2]]
print('looks',len(f),'median step ms',np.median(np.diff(t))*1000,'runs',len(runs),'returns to an older picture',len(b))
from collections import Counter; print('by pictures back',Counter(k-0 for _,k in b)); print('stay of returns ms',np.percentile([dur[j] for j,_ in b],[5,50,95]).round(1) if b else '', 'of others',np.percentile(dur,[5,50,95]).round(1))
for j,k in b[:12]: print(j,k,[round(dur[q],1) for q in range(max(0,j-2),min(len(dur),j+3))])
