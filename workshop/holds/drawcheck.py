"""drawcheck.py CLONE DRAWS.gz: draws of a recorded frame against the archive: does (triangles, vertices) name a submesh with edges."""
import sys,gzip,struct,collections
from pathlib import Path
sys.path.insert(0,str(Path(sys.argv[1])/'next/holds')); import make, holds as H, extract
H.holds(0); H.mesh(3593734977); r=H._mesh[0]; b=(H.HERE/'run/h7.bin').read_bytes(); n,=struct.unpack_from('<I',b,8); E={struct.unpack_from('<2I',b,16+48*i) for i in range(n)}
P=set(); F={f for _,f in E}
for i in list(H._by):
    try: raw=r[extract.MESH][i][1]; m=extract.mesh(raw)
    except (KeyError,ValueError,struct.error,IndexError): continue
    for q in m['sub']:
        if q[3] in F and (make.key(make.words(raw),m['faces'][q[2]:q[2]+q[3]]),q[3]) in E: P.add((q[3],q[1]))
print('entries',n,'pairs',len(P)); C=collections.Counter()
rows=[l.split() for l in gzip.open(sys.argv[2],'rt',encoding='utf-8-sig')]
print(rows[0]); print(rows[1]); print(rows[-1])
import pickle; pickle.dump((P,F),open(H.HERE/'run/pairs.pkl','wb'))
