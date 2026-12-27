"""из захвата: СЕТКА C -> вход для capetest: треугольники, расстояние от пришитого края (см), длины рёбер в покое (мм), точки по кадрам. Ещё пишет gfx/cape_ezio.h"""
import sys,struct,heapq,numpy as np; sys.path.insert(0,'ai_textures'); import cloth_read as R
S='/tmp/acb-graphics-lab/'
def prep(M,F,c,tol=.008):
    m=M[c]; P=np.stack([R.pos(m,x[3]) for x in F[c]]); nv=m['nv']; ix=m['ix']; Q=P[::max(1,len(P)//220)]; rep=np.arange(nv)
    k=np.round(Q[[0,len(Q)//3,2*len(Q)//3,-1]].transpose(1,0,2).reshape(nv,-1),5); _,fi,inv=np.unique(k,axis=0,return_index=True,return_inverse=True); rep=fi[inv.ravel()]
    o={}; pt=[o.setdefault(r,len(o)) for r in rep]; 
    # порядок частиц и рёбер — как в cl_make
    pt=[-1]*nv; n0=0
    for i in range(nv):
        j=next((j for j in range(i) if rep[j]==rep[i] and pt[j]>=0),i)
        if j==i: pt[i]=n0; n0+=1
        else: pt[i]=pt[j]
    U=[pt.index(i) for i in range(n0)]; X=Q[:,U]; E={}; 
    for t in ix:
        for j in range(3): a,b=sorted((pt[t[j]],pt[t[(j+1)%3]])); E.setdefault((a,b),len(E))
    e=np.array(list(E)); L=np.median(np.linalg.norm(X[:,e[:,0]]-X[:,e[:,1]],axis=2),0); D=np.linalg.norm(X[:,:,None]-X[:,None],axis=3).std(0) if n0<700 else None
    best=max(range(n0),key=lambda i:(D[i]<tol*.75).sum()); g=[i for i in range(n0) if D[best,i]<tol]
    for _ in range(3): g=[i for i in range(n0) if np.median(D[i,g])<tol*1.25]
    adj=[[] for _ in range(n0)]
    for (a,b),l in zip(e,L): adj[a].append((b,l)); adj[b].append((a,l))
    d=np.full(n0,9.); d[g]=0; q=[(0,i) for i in g]
    while q:
        w,i=heapq.heappop(q)
        if w>d[i]: continue
        for j,l in adj[i]:
            if w+l<d[j]: d[j]=w+l; heapq.heappush(q,(w+l,j))
    ge=np.minimum(np.round(d[pt]*100),250).astype(np.uint8); ge[(d[pt]>0)&(ge==0)]=1
    return P,ix,ge,np.round(L*1000).astype(np.uint16),len(g),n0,d
if __name__=='__main__':
    M,F=R.read(); H=['/* сделано gfx/capeprep.py: расстояние вершины по ткани от пришитого края (см) и длины рёбер в покое (мм) */\n']
    for c in [i for i in M if any('%08x'%k=='ec919741' for k in M[i]['keys'])][:1]+[i for i in M if M[i]['nv'] in(536,686)]:
        P,ix,ge,L,ng,n0,d=prep(M,F,c); m=M[c]; print(c,m['nv'],m['n'],'частиц',n0,'пришито',ng,'рёбер',len(L),'длина',d[d<9].max().round(2),'не связано',(d>=9).sum(),'кадров',len(P)); f=open(f'{S}cape{c}.in','wb'); f.write(struct.pack('<4i',m['nv'],m['n'],len(P),len(L))+ix.astype('<u2').tobytes()+ge.tobytes()+L.astype('<u2').tobytes()+P.astype('<f4').tobytes()); f.close()
        H.append('static const unsigned char CG_%d[] = { %s };\nstatic const unsigned short CL_%d[] = { %s };\n'%(m['nv'],', '.join(map(str,ge)),m['nv'],', '.join(map(str,L))))
    open('gfx/cape_ezio.h','w').write(''.join(H))
