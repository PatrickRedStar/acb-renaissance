"""tone.py: which hold and wall maps to darken a little (never to brighten) so that holds stand out at least as in the game -> tone.json"""
import sys,json;from pathlib import Path
C=Path(__file__).resolve().parent;F=C.parent;sys.argv=['x',str(F/'accepted2/maps')];sys.path[:0]=[str(F/'level2')]
import numpy as np,pairs
from tone import Maps
L=pairs.LUMA;N=Maps(str(F/'accepted2/maps'),str(F.parent/'build11/maps'));old=set((C/'list.txt').read_text().split());K={};rows=[]
def parts(l,m):
    k,s,uv,w=l;r={};n=0
    for a in np.unique(k):
        for b in np.unique(s):
            g=(k==a)&(s==b)
            if not g.any() or m(a) is None:continue
            x=m.at(a,uv[g])@L;y=m.at(b,uv[g]) if b else None;n+=g.sum()
            if y is None:r[str(a)]=r.get(str(a),0)+x.sum()
            else:r[str(a)]=r.get(str(a),0)+(x*(1-w[g])).sum();r[str(b)]=r.get(str(b),0)+((y@L)*w[g]).sum()
    return {a:x/n for a,x in r.items()} if n else None
for P,ln,name in pairs.P:
    o=[pairs.luma(l,pairs.OLD) for l in P[:2]];n=[parts(l,N) for l in P[:2]]
    if o[0][0] is None or o[1][0] is None or not n[0] or not n[1]:continue
    rows.append((abs(pairs.st(o[0][0],o[1][0])),n,(o[0][1],o[1][1])))
keys=sorted({k for _,n,_ in rows for d in n for k in d});ix={k:i for i,k in enumerate(keys)};A=np.zeros((2,len(rows),len(keys)))
for i,(_,n,_) in enumerate(rows):
    for s in(0,1):
        for k,x in n[s].items():A[s,i,ix[k]]=x
game=np.array([r[0] for r in rows]);G={}
for i,r in enumerate(rows):G.setdefault(r[2],[]).append(i)
G=[(k,np.array(v)) for k,v in G.items() if len(v)>=8]
def cost(t):
    h,w=A[0]@t,A[1]@t;c=abs(np.log2((h+.005)/(w+.005)));s=0
    for k,v in G:
        if 'c972dd49' in k:continue
        s+=len(v)*max(0,np.median(game[v])-np.median(c[v]))
    return s+4000*np.maximum(.15-c,0).mean()*.5+6*(1-t).sum(),c
t=np.ones(len(keys));b,c0=cost(t);print('start',b)
use=[k for k in keys if (A[:,:,ix[k]]>0).any(0).sum()>=10 and k in old]
for turn in range(3):
    for k in use:
        for g in(.88,.91,.94,.97,1.):
            u=t.copy();u[ix[k]]=g;x,_=cost(u)
            if x<b-.02:b,t=x,u
    print(turn,b,flush=True)
_,c=cost(t);print('median %.3f > %.3f, under .15 %.3f > %.3f (game %.3f %.3f)'%(np.median(c0),np.median(c),(c0<.15).mean(),(c<.15).mean(),np.median(game),(game<.15).mean()))
r={k:float(t[ix[k]]) for k in keys if t[ix[k]]<1};json.dump(r,open(C/'tone.json','w'));print(r)
