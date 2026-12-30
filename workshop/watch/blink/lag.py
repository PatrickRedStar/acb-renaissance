"""lag.py CLIP START_EPOCH: which earlier picture does each captured frame repeat, and what did the engine do then (GPU ms)?"""
import sys,csv,glob,datetime,numpy as np; from collections import Counter; from aba import load
f=load(sys.argv[1])[:,::4,::4,1].astype(np.int16); n=len(f); t0=float(sys.argv[2]); pts=np.loadtxt(sys.argv[1]+'.pts')[:n]+t0
back=Counter(); hits=[]
for i in range(7,n):
    d=[float(abs(f[i]-f[i-k]).mean()) for k in range(1,8)]
    if d[0]<.7: continue
    k=int(np.argmin(d))+1
    if k>1 and d[k-1]<.6 and d[k-1]<.4*d[0]: back[k]+=1; hits.append(i)
print('n',n,'back by',dict(back)); print('per 5 s',np.histogram(pts[hits]-pts[0],np.arange(0,pts[-1]-pts[0]+5,5))[0])
np.save(sys.argv[1]+'.hits.npy',pts[hits])
