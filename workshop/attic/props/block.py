"""block.py N: write N real street scenes (world triangles + key flags within 40 m) for city.c"""
import sys,pickle,re,os,numpy as np,collections
sys.dont_write_bytecode=True;os.nice(19)
T=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/'
S=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/attic/props/';sys.path[:0]=[T+'holds'];import holds as H
s=open(T+'../next/props/props_keys.h').read();L={m[1]:set(re.findall(r'0x([0-9a-f]+)',m[2])) for m in re.finditer(r'(PR_\w+)\[[^\]]*\]\s*=\s*\{([^}]*)\}',s)}
D=pickle.load(open(S+'scene.pkl','rb'));H.mesh(1331138388) if False else None
KI={};C={};fail=collections.Counter()
def mesh(i):
    if i not in C:
        try: C[i]=H.mesh(i)[:3]
        except Exception as e: fail[type(e).__name__+str(e)[:40]]+=1;C[i]=None
    return C[i]
def lod0(ids):
    # one entity lists the same thing at several distances: keep LOD0 or unnumbered
    r=[]
    for i in ids:
        m=mesh(i)
        if not m or re.search(r'(?i)shadow|proxy|fake|_DARK',m[0]): continue
        g=re.search(r'(?i)LOD([1-9])',m[0])
        if g and (m[0].replace(g[0],'LOD0') in NAMES or m[0].replace(g[0],'LOD0').lower() in NAMES or (g[1]!='1' and m[0].replace(g[0],'LOD1') in NAMES)): continue
        r.append(i)
    return r
from extract import index as _ix,MESH as _M
NAMES={v[0] for v in _ix('DataPC_ACR_Rome')[_M].values()};NAMES|={n.lower() for n in NAMES}
pos=np.array([d[1][3,:3] for d in D])
GR=np.array(['Ground' in d[0] or 'Terrain' in d[0] for d in D])
def scene(c,R=40):
    near=np.where((abs(pos[:,:2]-c[:2])<R+45).all(1)|GR)[0];seen=set();P=[];F=[];names=collections.Counter();G=[]
    shut={tuple(pos[j].round(1)) for j in near if 'Store_Closed' in D[j][0]}      # a shop is listed both open and closed: the save has them closed
    for j in near:
        n,M,ids=D[j]
        if 'RMA_Store_' in n and 'Closed' not in n and tuple(pos[j].round(1)) in shut: continue
        for i in lod0(ids):
            u=(i,tuple(M[3,:3].round(2)),tuple(M[0,:3].round(2)))
            if u in seen: continue
            seen.add(u)
            nm,t,k=C[i];w=(t.reshape(-1,3)@M[:3,:3]+M[3,:3]).reshape(-1,3,3)
            ok=((w[:,:,0].max(1)>c[0]-R)&(w[:,:,0].min(1)<c[0]+R)&(w[:,:,1].max(1)>c[1]-R)&(w[:,:,1].min(1)<c[1]+R))
            if not ok.any(): continue
            k=np.asarray(k).astype(str);fl=np.isin(k,list(L['PR_GROUND']))*1+np.isin(k,list(L['PR_DOOR']))*2+np.isin(k,list(L['PR_WINDOW']))*4
            low=np.isin(k,list(L['PR_LOW']));ok&=~low;P.append(w[ok]);F.append(fl[ok]);names[nm]+=int(ok.sum())
            G.append(np.array([KI.setdefault(x,len(KI)) for x in k[ok]]))
    return np.concatenate(P).astype('f4'),np.concatenate(F),np.concatenate(G),names
if __name__=='__main__':
    n=int(sys.argv[1]);rng=np.random.default_rng(5)
    house=[d[1][3,:3] for d in D if re.search(r'RMA_House|RMA_Castel_CentralTowerBuilding',d[0])];print('houses',len(house))
    with open(S+'city.bin','wb') as o:
        k=0
        for q in rng.permutation(len(house)):
            c=np.array(house[q],float);c[:2]+=rng.uniform(-9,9,2)
            P,F,G,names=scene(c);up=np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]);g=(F&1>0)&(abs(up[:,2])>.9*np.linalg.norm(up,axis=1))
            # street height under the camera point
            lo,hi=P[g].min(1),P[g].max(1);h=(lo[:,0]<c[0])&(hi[:,0]>c[0])&(lo[:,1]<c[1])&(hi[:,1]>c[1])
            if not h.any(): continue
            c[2]=P[g][h][:,:,2].mean(1).max()+1.7
            print('scene',k,c.round(1),'faces',len(P),'ground',int(g.sum()),names.most_common(3))
            o.write(np.array([len(P)],'<i4').tobytes()+c.astype('<f4').tobytes()+P.tobytes()+F.astype('<i4').tobytes()+G.astype('<i4').tobytes());k+=1
            if k==n: break
    print('unreadable',fail)
