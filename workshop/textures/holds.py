"""holds.py: climbing holds against walls, game > new. -> holds.tsv
diff: mean brightness of hold minus wall (sign kept). relief: std of the hold's own detail (blur 1/200 minus 1/25 of the side), its edges and shadows.
A pair is WORSE when |diff| fell by more than 2 of 255 and the new |diff| is under 25 (above that it is plain to see).
shortcut: whole-map means, an atlas strip can differ; use the list measured on real houses when it exists."""
import csv,gc
from review import *
HOLD='9f798707 8e294ee9 99ec77c0 469065ea b662d5f2'.split();WALL='8cf6cf8c 2b8ea71f 570fea68 f3b755f5 0b0e13b5 a144a1e6'.split()
FAM_H=('trims','carving','doors','metal','wares');FAM_W=('stone','brick','plaster')
def src(k):
    for d in [F/f/'maps' for f in FAM_H+FAM_W]+WAVES[::-1]:
        if (d/(k+'.tex')).exists():return d/(k+'.tex')
def L(p):
    a,_=R.read(p);v=a[...,3]>=96;l=a[...,:3]@np.array([.299,.587,.114]);del a
    m=l[v].mean() if v.mean()>.02 else l.mean();l=np.where(v,l,m);s=R.fit(l[...,None].astype(float),1024,1024)[...,0];return m,(R.blur(s,5)-R.blur(s,40)).std()
def keys(fs):
    for f in fs:
        for k in json.loads((F/f/'spec.json').read_text()):
            if (F/f/'maps'/(k+'.tex')).exists():yield k,f
if __name__=='__main__':
    hs=[(k,'wave') for k in HOLD if src(k)]+[x for x in keys(FAM_H) if x[0] not in HOLD];ws=[(k,'wave') for k in WALL]+list(keys(FAM_W));M={}
    for k,f in hs+ws:M[k]=L(G/(k+'.tex'))+L(src(k));gc.collect()
    out=[];bad={}
    for h,f in hs:
        for w,g in ws:
            a,b=M[h][0]-M[w][0],M[h][2]-M[w][2]
            if abs(b)<abs(a)-2 and abs(b)<25:bad.setdefault(h,[]).append((w,a,b))
            out.append((h,f,w,g,'%.0f'%a,'%.0f'%b,'WORSE' if h in bad and bad[h][-1][0]==w else ''))
    (F/'holds.tsv').write_text('\n'.join('\t'.join(r) for r in [('hold','family','wall','family','game','new','')]+out)+'\n')
    for k,f in hs:print(k,f,'L %.0f>%.0f relief %.1f>%.1f'%(M[k][0],M[k][2],M[k][1],M[k][3]),'WORSE '+' '.join('%s %.0f>%.0f'%x for x in bad[k]) if k in bad else 'ok')
    print('walls');[print(k,f,'L %.0f>%.0f relief %.1f>%.1f'%(M[k][0],M[k][2],M[k][1],M[k][3])) for k,f in ws]
