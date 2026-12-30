"""back.py CLIP: frames whose neighbours are closer to each other than to it (whole picture goes back in time)"""
import sys,numpy as np; from aba import load
f=load(sys.argv[1])[...,1].astype(np.int16); d=lambda a,b: float(abs(f[a]-f[b]).mean()); n=len(f); bad=[]
for i in range(1,n-1):
    p,q,r=d(i-1,i),d(i,i+1),d(i-1,i+1)
    if p>.5 and q>.5 and r<.6*min(p,q): bad.append('%d:%.1f/%.1f/%.1f'%(i,p,q,r))
print(n,'dups',sum(d(i,i+1)<.05 for i in range(n-1)),'back',len(bad),' '.join(bad))
