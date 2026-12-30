"""flat.py: is the grain of the bright half still there? rms of fine detail where the source is brighter than its mean, now / before. -> flat.tsv"""
import sys,os;from audit import *
def one(k):
    o=R.read(G/f'{k}.tex')[0];v=mask(k,o);a,b=[R.read(p/f'{k}.tex')[0][...,:3].astype(float)@W for p in(C/'src',F/'accepted2/maps')];u=2.*max(v.shape)/2048;h=lambda x:x-R.blur(x,u)
    m=v&(R.blur(a,u)>np.percentile(a[v],60));p,q=h(a)[m],h(b)[m];return k,float(q.std()/max(p.std(),1e-3)),float(p.std())
if __name__=='__main__':
    ks=[p.stem for p in (C/'src').glob('*.tex')]
    with ProcessPoolExecutor(10) as e:r=sorted(e.map(one,ks),key=lambda x:x[1])
    (C/'flat.tsv').write_text(''.join(f'{k}\t{name[k]}\t{x:.2f}\t{y:.1f}\n' for k,x,y in r));x=np.array([q[1] for q in r]);print(len(r),'median %.2f'%np.median(x),'below .8:',(x<.8).sum(),'below .6:',(x<.6).sum())
