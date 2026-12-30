"""pairs.py MAPS [HOLD WALL]: contrast of all pairs from points.pkl; with a pair also each hold: where it lies and both brightnesses."""
import sys,pickle,collections;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D.parents[1]/'holds'))
import numpy as np;from tone import Maps,LUMA
P=pickle.load(open(D/'points.pkl','rb'));OLD,NEW=Maps(),Maps(sys.argv[1])
def luma(l,m):
    K,S,uv,w=l;out=[];n=collections.Counter()
    for k in np.unique(K):
        for k2 in np.unique(S):
            g=(K==k)&(S==k2)
            if not g.any() or m(k) is None:continue
            a=m.at(k,uv[g])@LUMA;b=m.at(k2,uv[g]) if k2 else None
            if b is None:n[k]+=g.sum()
            else:a=a*(1-w[g])+(b@LUMA)*w[g];n[k2]+=w[g].sum();n[k]+=(1-w[g]).sum()
            out.append(a)
    return (float(np.concatenate(out).mean()),n.most_common(1)[0][0]) if out else (None,'')
st=lambda a,b:np.log2((a+.005)/(b+.005));G=collections.defaultdict(list)
for L,ln,name in P:
    v=[[luma(l,m) for l in L[:2]] for m in(OLD,NEW)]
    if any(x[0] is None for y in v for x in y):continue
    (a,k),(b,q)=v[1];o=v[0][0][0],v[0][1][0];G[str(k),str(q)].append((st(*o),st(a,b),ln,*o,a,b,*L[0][2].mean(0)%1,*L[1][2].mean(0)%1))
if __name__=='__main__':
    want=tuple(sys.argv[2:4])
    for k,g in sorted(G.items(),key=lambda x:np.median(abs(np.array(x[1])[:,1]))-np.median(abs(np.array(x[1])[:,0]))):
        a=np.array(g);o,n=np.median(abs(a[:,:2]),0)
        if want and k!=want:continue
        if want or n<o-.1:print(*k,len(g),'%.0f m  %.2f -> %.2f'%(a[:,2].sum(),o,n))
        if want:
            for r in g:print('  %+.2f %+.2f | hold %.3f>%.3f wall %.3f>%.3f | hold uv %.3f %.3f wall uv %.3f %.3f'%(*r[:2],r[3],r[5],r[4],r[6],*r[7:]))
