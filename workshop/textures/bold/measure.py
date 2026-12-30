"""holds: game, current, bold for every pair that touches a bold map; sharpness; file check"""
import sys,struct;from pathlib import Path
B=Path(__file__).resolve().parent;F=B.parent;sys.argv=['x',str(F/'tmp/bm')];sys.path[:0]=[str(F/'level2'),str(F/'rings'),str(F/'twins')]
import numpy as np,pairs,clean2,twins
from tone import Maps
cur=Maps(str(F/'tmp/cur'));keys={p.stem for p in(B/'maps').glob('*.tex')};rows={};allo=[]
for L,ln,name in pairs.P:
    v=[[pairs.luma(l,m) for l in L[:2]] for m in(pairs.OLD,cur,pairs.NEW)]
    if any(x[0] is None for y in v for x in y):continue
    a,b=v[2][0][1],v[2][1][1]
    if a in keys or b in keys:rows.setdefault((str(a),str(b)),[]).append([pairs.st(y[0][0],y[1][0]) for y in v]);allo.append(rows[str(a),str(b)][-1])
a=np.abs(np.array(allo));print('holds that touch a bold map',len(a),'median game %.2f current %.2f bold %.2f'%tuple(np.median(a,0)),'| under .15: %.3f %.3f %.3f'%tuple((a<.15).mean(0)))
for k,g in sorted(rows.items(),key=lambda x:-len(x[1])):
    if len(g)>=8:
        m=np.median(np.abs(np.array(g)),0);print(*k,len(g),'%.2f %.2f %.2f'%tuple(m),'BELOW GAME' if m[2]<m[0]-.02 else '')
R=clean2.R;G=clean2.G;T=clean2.T
for p in sorted((B/'maps').glob('*.tex')):
    x,y=p.read_bytes(),(G/p.name).read_bytes();k=p.stem.removeprefix('w_');assert x[:20]==y[:20] and len(x)==len(y) and twins.real(k)==k,p.name
    if (F/'bold'/p.stem).is_dir():
        if x[12:16]==b'DXT5':u,w=[np.frombuffer(z[20:],'u1').reshape(-1,16)[:,:8] for z in(x,y)];assert (u==w).all(),'alpha'
        s=[clean2.sharp(R.read(q/p.name)[0][...,:3].astype(float)) for q in(G,T/'build10/maps',B/'maps')];sd=[float((R.read(q/p.name)[0][...,:3].astype(float)@clean2.W).std()) for q in(G,T/'build10/maps',B/'maps')]
        print(p.stem,'sharp full/half game %.1f %.1f current %.1f %.1f bold %.1f %.1f'%(*s[0],*s[1],*s[2]),'| brightness spread %.1f %.1f %.1f'%tuple(sd))
print(len(keys),'files: header, size, key ok; alpha exact')
