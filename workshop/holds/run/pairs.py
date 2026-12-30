import sys,re,struct,collections
sys.path[:0]=['.','../../next/holds']; import make, holds as H, extract
H.holds(0); H.mesh(3593734977); r=H._mesh[0]; b=open('holds.bin','rb').read(); n,=struct.unpack_from('<I',b,8); E={struct.unpack_from('<2I',b,16+48*i) for i in range(n)}
P=set(); A=collections.defaultdict(set)
for i in r[extract.MESH]:
    try: raw=r[extract.MESH][i][1]; m=extract.mesh(raw)
    except Exception: continue
    for q in m['sub']: A[q[3]].add(q[1])
    if i in H._by:
        w=None
        for q in m['sub']:
            if q[3] in {f for _,f in E}:
                w=make.words(raw) if w is None else w
                if (make.key(w,m['faces'][q[2]:q[2]+q[3]]),q[3]) in E: P.add((q[3],q[1]))
F={f for _,f in E}; print('entries',n,'pairs',len(P),'face counts',len(F))
allp=[(f,v) for f,s in A.items() for v in s]; print('archive submesh shapes',len(allp),'pass faces',sum(f in F for f,v in allp),'pass pair',sum(p in P for p in allp))
for l in open('../live/log-build10.txt',errors='replace'):
    m=re.search(r'HOLDS foreign faces=(\d+) vertices=(\d+)',l) or re.search(r'faces=(\d+).*?vertices=(\d+)',l) if 'HO' in l else None
    if m: f,v=int(m[1]),int(m[2]); print(l[:70].strip(),'| face count in archive',f in A,'pair in archive',v in A.get(f,()),'| pair wanted',(f,v) in P)
