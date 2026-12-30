"""audit.py FOLDER OUT [KEY...]: every colour map of FOLDER against the game's: linear mean, p95, p99, saturation, slow variation (features above 1/16 of the map)."""
import sys,json,glob;from pathlib import Path
C=Path(__file__).resolve().parent;F=C.parent;sys.path[:0]=[str(F/'rings')]
from scan import *
L=np.array([.2126,.7152,.0722]);tolin=lambda a:(a/255.)**2.2
HOLE={k for f in glob.glob(str(F/'*/spec.json')) for k,v in json.load(open(f)).items() if v.get('hole') is not None};CUT=re.compile('Alpha|Treillis|Grid|VEG|Forest|Cypres|cedr|Bush|Leaf|Ivy|Grass',re.I)
def mask(k,a):
    v=a[...,3]>=96
    if k in HOLE or CUT.search(name.get(k,'')):
        if v.mean()>.02 and v.mean()<.995:return v
        return a[...,:3].max(2)>=10
    return np.ones(v.shape,bool)
def low(c,v):
    """broad brightness and colour: Gauss of the width of a box of 1/32 of the map, periodic, holes left out; at 1/8 size"""
    h,w=v.shape;d=8 if min(h,w)>=512 else 1;b=lambda x:x[:h//d*d,:w//d*d].reshape(h//d,d,w//d,d).mean((1,3));s=max(h,w)/75./d;m=b(v.astype(float));k=np.maximum(R.blur(m,s),1e-3)
    return np.stack([R.blur(b(np.where(v,c[...,i],0.)),s)/k for i in range(3)],2),m>.5
def slow(c,v):
    q,m=low(c,v);q=q[m];y=q@W;return float(np.sqrt(y.var()+(q-y[:,None]).var(0).sum()))
def sat(c,v):
    """colourfulness as seen: over 8x8 px means, because DXT blocks put coloured noise on grey maps"""
    h,w=v.shape;d=8 if min(h,w)>=512 else 4 if min(h,w)>=64 else 1;b=lambda x:x[:h//d*d,:w//d*d].reshape(h//d,d,w//d,d).mean((1,3));m=b(v.astype(float));q=np.stack([b(np.where(v,c[...,i],0.))/np.maximum(m,1e-3) for i in range(3)],2)[m>.5]
    l=q@W;return float(np.abs(q-l[:,None]).sum(1).mean()/max(l.mean(),1))
def stat(c,v):
    y=(tolin(c)@L)[v];return [float(y.mean()),float(np.percentile(y,95)),float(np.percentile(y,99)),sat(c,v),slow(c,v)]
def one(a):
    p,k=a;o=R.read(G/f'{k}.tex')[0].astype(float);n=R.read(p)[0].astype(float);v=mask(k,o);return k,stat(o[...,:3],v),stat(n[...,:3],v)
def over(o,n):
    r=[x/max(y,e) for x,y,e in zip(n,o,(1e-3,1e-3,1e-3,.01,.5))];return ''.join(c for c,t in zip('BSV',(r[1]>1.03,r[3]>1.05 and n[3]-o[3]>.004,r[4]>1.15 and n[4]-o[4]>.25)) if t),r
if __name__=='__main__':
    d,out,*ks=sys.argv[1:];d=Path(d);ks=ks or sorted(p.stem for p in d.glob('*.tex') if name.get(p.stem,'').endswith('DiffuseMap') and R.read(p)[1]!='L8')
    n=0
    with ProcessPoolExecutor(int(__import__("os").environ.get("JOBS",2))) as e,open(out,'w') as f:
        f.write('key\tname\tflags\tmean o\tn\tp95 o\tn\tp99 o\tn\tsat o\tn\tslow o\tn\n')
        for k,o,q in e.map(one,[(d/f'{k}.tex',k) for k in ks]):
            fl,r=over(o,q);n+=bool(fl);f.write('\t'.join([k,name.get(k,'?'),fl or '-']+['%.4g\t%.4g'%x for x in zip(o,q)])+'\n');f.flush()
    print(len(ks),'maps,',n,'over')
