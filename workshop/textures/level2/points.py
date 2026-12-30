"""points.py: the sample points of holds/contrast.py for every hold, kept in points.pkl, so that a changed map is measured in seconds."""
import os,sys,pickle;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D.parents[1]/'holds'))
import numpy as np,holds as H;from tone import Skin
os.nice(5);R=[]
for i in dict.fromkeys(int(l.split('\t')[0]) for l in open(H.HERE/'supports.tsv').readlines()[1:]):
    s=Skin(i);hs=[h for h in H.holds(i,s.tri,s.key) if h['kind']=='ledge' and .02<=h['out']<=.6]
    if not hs or not any(x in s.name for x in ('House','Frontage','Loggia','Wall','Arch','Castel','Aqueduct','Appendice','Balcony','Dormer')):continue
    for h in hs:
        q=s.near(h);f=min(.05,h['front']);L=[]
        for z in(f*.5,.25,-.15):
            t,uv,w,_=s.look(h,z,q);g=t>=0;L.append((s.key[t[g]],s.second[t[g]],uv[g].astype('f4'),w[g].astype('f4')))
        R.append((L,h['len'],s.name))
pickle.dump(R,open(D/'points.pkl','wb'));print(len(R))
