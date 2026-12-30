"""lod.py CLONE: do LOD0 and LOD1 of a house get the same parts? Windows are matched by place within 35 cm."""
import subprocess,sys,re,collections,numpy as np
C=sys.argv[1]
subprocess.run(['clang','-O2','-Wno-everything','-I'+C,'count.c','-lm','-o','run/count'],check=True)
O=subprocess.run(['run/count','run/all.in','v'],check=True,capture_output=True,text=True).stdout.splitlines(); N=dict(l.rstrip('\n').split(' ',1) for l in open('run/all.txt'))
W=collections.defaultdict(list)
for l in O[:-1]:
    a=l.split(); W[N[a[0]],a[2]].append((np.array(a[4:7],float),np.array(a[8:10],float),float(a[13]),int(a[15])+int(a[17]),a[11]))
import coarse; far={str(k[0])+v[:-1]+'0' for k,v in coarse.far.items()}; names={k for k in N.values()}; bad=houses=0; R=collections.Counter(); ex=[]
for n in sorted(names):
    if not n.endswith('_LOD0') or n[:-1]+'1' not in names: continue
    houses+=1; e=0
    for sk in '01':
        A,B=W[n,sk],list(W[n[:-1]+'1',sk])
        if not B and sk+n in far: R['carried']+=len(A); continue
        for p,q,leaf,box,size in A:
            j=next((j for j,b in enumerate(B) if np.linalg.norm(b[0]-p)<.35 and b[1]@q>.9),-1)
            if j<0: R['window only near']+=1; e+=1; ex.append((n,'near only',p.tolist(),size)); continue
            b=B.pop(j); R['both']+=1
            if (leaf>0)!=(b[2]>0): R['shutters differ']+=1; e+=1; ex.append((n,'leaf',p.tolist(),leaf,b[2]))
            elif abs(leaf-b[2])>.03: R['shutter width differs']+=1; e+=1
            if box!=b[3]: R['box differs']+=1; e+=1; ex.append((n,'box',p.tolist(),box,b[3]))
        R['window only far']+=len(B); e+=len(B); ex+=[(n,'far only',b[0].tolist(),b[4]) for b in B]
    bad+=e>0
print(O[-1]); print('pairs of houses',houses,'disagree',bad,dict(R))
if len(sys.argv)>2: [print(*x) for x in ex]
