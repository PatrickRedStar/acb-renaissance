"""layers.py CLONE: ready layers of a clone against the real holds of real houses. Intermediate files go to run/ (game data, not for Git)."""
import collections, glob, os, re, struct, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
import holds as H
HERE=Path(__file__).resolve().parent; C=Path(sys.argv[1]).resolve(); RUN=HERE/'run'; os.nice(19)
env=dict(os.environ,OPENBLAS_NUM_THREADS='2')
cc=['clang','-O2','-Wno-everything','-I'+str(C),'-I'+str(C/'next/props')]
ids=[int(l.split('\t')[0]) for l in open(HERE/'supports.tsv').readlines()[1:]]; ids=list(dict.fromkeys(ids))
CACHE={}
def worst(agent,head,rows):
    """Worst cases for one owner, worst first."""
    with open(HERE/f'worst_{agent}.tsv','a') as f:
        f.write('\t'.join(head)+'\n'); [f.write('\t'.join(map(str,x))+'\n') for x in rows]
at=lambda h:' '.join('%.2f'%x for x in (h['a']+h['b'])/2)
def house(i):
    if i not in CACHE:
        if len(CACHE)>40: CACHE.clear()
        n,t,k=H.mesh(i); CACHE[i]=n,t,k,H.holds(i,t,k)
    return CACHE[i]
def pieces(t):
    """Split triangles into connected parts by shared corner positions."""
    q=np.round(t.reshape(-1,3)*500).astype(int); _,v=np.unique(q,axis=0,return_inverse=True); v=v.reshape(-1,3); p=np.arange(v.max()+1)
    while True:
        o=p.copy(); m=p[v].min(1)
        for k in range(3): np.minimum.at(p,v[:,k],m)
        p=p[p]
        if (o==p).all(): break
    g=p[v[:,0]]; return [t[g==x] for x in np.unique(g)]
def report(name,rows,false,parts,note=''):
    r=np.array(rows) if rows else np.zeros((0,2)); near=r[r[:,1]>0] if len(r) else r
    print(f"{name}: holds {len(r)}, with a detail in front of any part {len(near)}, hidden over 0.1: {(r[:,0]>.1).sum() if len(r) else 0}"
          f" ({100*(r[:,0]>.1).mean() if len(r) else 0:.1f}%), over half {(r[:,0]>.5).sum() if len(r) else 0}; false holds {false} of {parts} parts {note}",flush=True)

def houses():
    from extract import mesh as raw, MESH
    H.mesh(ids[0]); r=H._mesh[0]; use=[]
    with open(RUN/'h.in','wb') as f:
        for i in ids:
            n,t,k,hs=house(i)
            for skin,key in ((0,'469065ea'),(1,'b662d5f2')):
                if key not in k: continue
                m=raw(r[MESH][i][1]); b=np.nonzero(k==key)[0]; a,z=b.min(),b.max()+1
                if (k[a:z]!=key).any(): a,z=max(((s[2],s[2]+s[3]) for s in m['sub'] if k[s[2]]==key),key=lambda q:q[1]-q[0])
                v=np.zeros(len(m['p']),dtype=[('p','<f4',4),('uv','<f4',2),('l','<f4'),('n','u1',4),('t','u1',4),('c','u1',4)])
                v['p'][:,:3]=m['p']; v['p'][:,3]=m['sign']; v['uv']=m['uv']/16; v['l']=.6; v['n']=m['normal']; v['t']=m['tangent']; v['c']=m['color']
                f.write(struct.pack('<6i',i-(1<<32) if i>>31 else i,len(v),len(m['faces']),a,z-a,skin)+v.tobytes()+m['faces'].astype('<u2').tobytes())
    subprocess.run([*cc,str(HERE/'emit.c'),'-lm','-o',str(RUN/'emit')],check=True); subprocess.run([str(RUN/'emit'),str(RUN/'h.in'),str(RUN/'h.out')],check=True)
    b=(RUN/'h.out').read_bytes(); q=0; rows={'boards and stone':[],'flowers':[]}; bad=total=n=0; bad_=[]; fake=[]; F=collections.Counter(); A=collections.Counter(); D=collections.defaultdict(list); R=collections.Counter()
    while q<len(b):
        i,quads,solid=struct.unpack_from('<3i',b,q); q+=12; i&=0xffffffff
        if quads<0: continue
        p=np.frombuffer(b,'<f4',quads*12,q).reshape(-1,4,3); q+=quads*48; n+=quads>0
        name,t,k,hs=house(i); part=p[:,[[0,1,2],[0,2,3]]].reshape(-1,3,3)
        for h in hs:
            for g,s in (('boards and stone',part[:2*solid]),('flowers',part[2*solid:])):
                c=H.covered(h,s,t) if quads else 0.
                near=len(H.near(s,np.minimum(h['a'],h['b'])-.3,np.maximum(h['a'],h['b'])+.3))
                rows[g].append((c,near))
                if c>.1: flat=H.covered(h,s,t,soft=True)>.1; R['flat' if flat else 'shape']+=1; bad_.append((name,i,'hold covered',at(h),round(c,2),h['key'],h['wall'],round(h['out'],3),g+(', flat' if flat else ', form still reads')))
        for s in (pieces(part[:2*solid]) if solid else []):
            total+=1; z=H.false_hold(s,hs,t)
            kind='shutter or tall trim' if np.ptp(s[:,:,2])>.45 else 'sill or flat trim'; A[kind]+=1
            if z: bad+=1; F[kind]+=1; D[kind].append(z[1:]); c=s.mean((0,1)); fake.append((name,i,'looks like a hold','%.2f %.2f %.2f'%(c[0],c[1],z[0]),round(z[1]*z[2],3),'','',round(z[2],3),f'{kind}, top {z[1]:.2f} x {z[2]:.2f} m'))
    print('meshes with details',n); report('houses, boards and stone',rows['boards and stone'],bad,total,' '.join(f'{k} {F[k]} of {A[k]}, median top %.2f x %.2f m;'%tuple(np.median(D[k],0) if D[k] else (0,0)) for k in A))
    print('   of the hidden ones, form still stands out in the new surface (new sill over the old edge):',R['shape'],'flat cover (shutter):',R['flat']); report('houses, flowers',rows['flowers'],0,0)
    head=('house','mesh','what','x y z','share or area m2','hold map','wall map','depth m','part'); worst('facade',head,sorted(bad_,key=lambda x:-x[4])+sorted(fake,key=lambda x:-x[4])[:40])

def props():
    subprocess.run([sys.executable,'-B',str(HERE/'prep.py'),str(HERE.parent),str(C)],cwd=RUN,check=True,stdout=subprocess.DEVNULL)
    subprocess.run([*cc,str(HERE/'props.c'),'-lm','-o',str(RUN/'props')],check=True)
    names=[l.strip() for l in open(RUN/'real.txt')]; K='barrel crate pot sack rope lantern line cloth ivy'.split(); rows=collections.defaultdict(list); fh=collections.Counter(); cnt=collections.Counter(); bad=[]; fake=[]
    for dx in (0,7.3,13.8):
        subprocess.run([str(RUN/'props'),str(RUN/'p.out'),str(dx)],cwd=RUN,check=True); b=(RUN/'p.out').read_bytes(); q=0; by=collections.defaultdict(list)
        while q<len(b):
            j,kind,nt=struct.unpack_from('<3i',b,q); q+=12; by[j].append((kind,np.frombuffer(b,'<f4',nt*9,q).reshape(-1,3,3))); q+=nt*36
        for j,l in by.items():
            i=int(re.search(r'\.(\d+)\.npz',names[j])[1]); name,t,k,hs=house(i)
            for kind,p in l:
                g=K[kind]; cnt[g]+=1; lo,hi=p.min((0,1))-.3,p.max((0,1))+.3
                if kind!=7 and kind!=8 and (z:=H.false_hold(p,hs,t,low=0)): fh[g]+=1; c=p.mean((0,1)); fake.append((name,i,'looks like a hold','%.2f %.2f %.2f'%(c[0],c[1],z[0]),round(z[1]*z[2],3),'','',round(z[2],3),g))
                for h in hs:
                    if (np.maximum(h['a'],h['b'])<lo-1).any() or (np.minimum(h['a'],h['b'])>hi+1).any(): continue
                    c=H.covered(h,p,t,soft=kind in (7,8)); rows[g].append((c,1))
                    if c>.1: bad.append((name,i,'hold covered',at(h),round(c,2),h['key'],h['wall'],round(h['out'],3),g))
    worst('props',('house','mesh','what','x y z','share or area m2','hold map','wall map','depth m','part'),sorted(bad,key=lambda x:-x[4])+sorted(fake,key=lambda x:-x[4])[:40])
    for g in K: report('props, '+g+f' x{cnt[g]}',rows[g],fh[g],cnt[g])

def surfaces():
    s=(C/'next/surfaces/stone_budget.h').read_text(); amp={b:float(a) for b,a in re.findall(r'\{0x[0-9a-f]{8}u,0x([0-9a-f]{8})u,(\.\d+)f',s)}
    n=under=half=0; W=collections.Counter(); bad=[]
    for i in ids:
        for h in house(i)[3]:
            if h['kind']!='ledge' or h['out']<.02 or h['out']>.6: continue
            n+=1; w=amp.get(h['wall'],0); k=amp.get(h['key'],0)
            if h['wall']!=h['key'] and w>k:
                loss=(w-k)*.5/h['out']; under+=loss>.25; half+=loss>.5
                if loss>.25: W[h['wall'],h['key']]+=1; bad.append((house(i)[0],i,'relief of the wall reaches the hold',at(h),round(loss,2),h['key'],h['wall'],round(h['out'],3),f'rise {w*1000:.0f} mm'))
    print(f'surfaces (estimate, mean rise = half of the row height): protruding holds {n}, lose over a quarter of their protrusion to the wall below {under} ({100*under/n:.1f}%), over half {half}',W.most_common(6)); worst('geometry',('house','mesh','what','x y z','share lost','hold map','wall map','depth m','part'),sorted(bad,key=lambda x:-x[4])[:60])

def plaster():
    sys.path[:0]=[str(C/'tests')]
    import test_plaster as t, ps3
    from pathlib import Path as P
    with tempfile.TemporaryDirectory(dir=RUN) as tmp:
        g=t.gfx(P(tmp)/'gfx'); exe=P(tmp)/'ps3'; ps3.build(g,exe); w=t.Wall(exe,t.source()); keys={'570fea68','f3b755f5','e8cd95da'}; n=0; r=np.random.default_rng(1); res=[]; bad=[]
        for i in ids:
            name,tri,k,hs=house(i); L=[h for h in hs if h['wall'] in keys]
            if not L: continue
            z0=tri[:,:,2].min(); bx=(tri[...,0].min(),tri[...,0].max(),tri[...,1].min(),tri[...,1].max())
            K=np.array([x in keys for x in k]); PT=tri[K].reshape(-1,3); lo,hi=PT.min(0),np.maximum(PT.max(0),PT.min(0)+.1); fr=(*lo,*hi); mp=[np.maximum(ps3.holds(exe,fr,tri[~K])[0],ps3.holds(exe,fr,tri[K],1)[0])]
            for h in L:
                m=H.samples(h['a'],h['b'],.08)[:,None]+h['n']*-h['out']-np.array([0,0,1])*(h['front']+np.array([.02,.07,.12,.2]))[:,None]; T_=np.cross((0,0,1),h['n'])
                got=[]
                for px,py in r.uniform(-300,300,(3,2)):
                    Pw=np.repeat(np.repeat(m+(px,py,0),2,0),2,1).astype(float); Pw[1::2]+=T_*.01; Pw[:,1::2]-=(0,0,.01); im=w.shade('holes',Pw,(Pw.reshape(-1,3).mean(0)+h['n']*6),tuple(T_),tuple(h['n']),world=(1,0,0,px,0,1,0,py,0,0,1,0),low=lo[2],high=hi[2],box=(lo[0],hi[0],lo[1],hi[1]),tex={w.p[3]:mp,3:t.flat(0,1,0,1),w.p[0]:t.flat(1,0,0,1)})
                    got.append((im[...,0]>im[...,1]).mean())
                res.append(np.mean(got)); n+=1
                if res[-1]>.1: bad.append((name,i,'open brick right under the hold',at(h),round(float(res[-1]),2),h['key'],h['wall'],round(h['out'],3),'plaster'))
        a=np.array(res); print(f'plaster: holds with plaster below {n}, mean share of open brick in the 20 cm under the ledge {a.mean():.3f}, holds with over 10% brick there {(a>.1).mean():.2f}, over half {(a>.5).mean():.2f}'); worst('geometry',('house','mesh','what','x y z','share of brick','hold map','wall map','depth m','part'),sorted(bad,key=lambda x:-x[4]))

if __name__=='__main__':
    for a in ('facade','props','geometry'): (HERE/f'worst_{a}.tsv').unlink(missing_ok=True)
    for f in (sys.argv[2:] or ['houses','props','surfaces','plaster']): globals()[f]()
