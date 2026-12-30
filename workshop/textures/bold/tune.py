import sys;from pathlib import Path
B=Path(__file__).resolve().parent;F=B.parent;sys.argv=['x',str(F/'tmp/bm')];sys.path[:0]=[str(F/'level2'),str(F/'rings')]
import numpy as np,pairs,clean2;R=clean2.R;L=pairs.LUMA
for key in('f3b755f5','0b0e13b5','fc1f7b74'):
    P=[p for p in pairs.P if any((l[0]==key).any() or (l[1]==key).any() for l in p[0][:2])];o=[]
    for p in P:
        v=[pairs.luma(l,pairs.OLD) for l in p[0][:2]];o.append(None if any(x[0] is None for x in v) else abs(pairs.st(v[0][0],v[1][0])))
    base=pairs.NEW(key).copy();game=pairs.OLD(key);n=len(base);print(key,len(P))
    for part in(0,.6,1.):
        for sig in(n/40,n/100):
            if part==0 and sig!=n/40:continue
            f=lambda a:R.blur(a@L,sig).clip(1e-4)
            m=base*((f(game)/f(base))**part)[...,None];m*=(game@L).mean()/(m@L).mean()
            for g in(.88,.94,1.,1.07,1.15):
                pairs.NEW.c[key]=(m*g).clip(0,1).astype('f4');D={}
                for p,a in zip(P,o):
                    if a is None:continue
                    v=[pairs.luma(l,pairs.NEW) for l in p[0][:2]];D.setdefault((v[0][1],v[1][1]),[]).append((a,abs(pairs.st(v[0][0],v[1][0]))))
                q={k:np.median(np.array(x),0) for k,x in D.items() if len(x)>=8};al=np.array(sum(D.values(),[]));short=sum(len(D[k])*max(0,x[0]-x[1]) for k,x in q.items())/len(al)
                print('part %.1f sigma %4.1f tone %.2f all %.2f>%.2f shortfall %.3f '%(part,sig,g,*np.median(al,0),short),' '.join('%s/%s %.2f>%.2f'%(k[0][:4],k[1][:4],*x) for k,x in q.items() if x[1]<x[0]-.01),flush=True)
