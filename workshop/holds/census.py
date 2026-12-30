"""census.py CLONE MAPS: brightness around every edge of the holds layer, from the maps, and what make.choose does with it. Cache: run/census.pkl."""
import os,sys,struct,pickle,collections
from pathlib import Path
import numpy as np
os.nice(19); C,M=map(Path,sys.argv[1:3]); sys.path.insert(0,str(C/'next/holds')); import make, holds as H
from tone import Maps,Skin
p=H.HERE/'run/census.pkl'
if not p.exists():
    maps,old=Maps(M),Maps(); R=[]; H.holds(0)
    for i in list(H._by):
        try: name,tri,ks=H.mesh(i)
        except (ValueError,struct.error,IndexError,KeyError): continue
        if not any(x in name for x in ('LOD0','LOD1')): continue
        hs=[h for h in H.holds(i,tri,ks) if h['kind']=='ledge' and .02<=h['out']<=.6 and h['len']>=.15]
        if not hs: continue
        skin=Skin(i)
        for h in hs:
            q=skin.near(h); f=min(h['front'],.3); L=[[np.concatenate(x) for x in zip(*(skin.look(h,y,q) for y in z))] for z in ((.008,.016,.024),(-.08,-.2),(f+.04,f+.08),(.045,.06,.08) if f>.08 else (f*.7,f*.9))]
            R.append((name,h,*([skin.luma(l,m)[0] for l in L] for m in (maps,old))))
    p.write_bytes(pickle.dumps(R))
R=pickle.loads(p.read_bytes())
def visible(v,out):
    """Stops of the strongest border in the worst light: a ledge may shade the wall under it."""
    e,a,b,f=[None if x is None else x+.005 for x in v]
    if e is None: return None
    return min(max([abs(np.log2(e/x)) for x in (a,f) if x]+([abs(np.log2(e/(b*s)))] if b else [])+[0]) for s in ((1.,) if out<.05 else (1.,.45)))
if __name__=='__main__':
    T=collections.defaultdict(list)
    for name,h,v,o in R:
        c=make.choose(*v[:3],v[3] if h['front']>.05 else None,h['out']); T[c].append((visible(v,h['out']),h['front'],h['out'],'LOD0' in name,v))
    for c,l in sorted(T.items()):
        x=np.array([np.nan if q[0] is None else q[0] for q in l]); print('mode',c,'edges',len(l),'no maps',np.isnan(x).sum(),'visible >=.5',(x>=.5).sum(),'.25-.5',((x<.5)&(x>=.25)).sum(),'<.25',(x<.25).sum())
    l=[q for q in T[0] if q[0] is not None and q[0]<.5]; print('weak and left alone',len(l),'front',sorted(collections.Counter(round(q[1],2) for q in l).items()),'edge lighter than wall below',sum(bool(q[4][2]) and q[4][0]>1.02*q[4][2] for q in l),'front brighter',sum(bool(q[4][3]) and q[4][3]>1.1*q[4][0] for q in l))
