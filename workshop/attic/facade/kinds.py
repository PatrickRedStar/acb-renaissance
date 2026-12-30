"""kinds.py CLONE: false parts of the last `layers.py CLONE houses` run by triangles and height."""
import struct,collections,numpy as np
import holds as H, layers as L
b=(L.RUN/'h.out').read_bytes(); q=0; C=collections.Counter(); T=collections.Counter(); ex={}
while q<len(b):
    i,quads,solid=struct.unpack_from('<3i',b,q); q+=12; i&=0xffffffff
    if quads<0: continue
    p=np.frombuffer(b,'<f4',quads*12,q).reshape(-1,4,3); q+=quads*48
    name,t,k,hs=L.house(i); part=p[:,[[0,1,2],[0,2,3]]].reshape(-1,3,3)
    for s in (L.pieces(part[:2*solid]) if solid else []):
        z=H.false_hold(s,hs,t); T[len(s)]+=1
        if z: C[len(s),round(float(np.ptp(s[:,:,2])),1)]+=1; ex.setdefault(len(s),[]).append((name,[round(float(x),3) for x in z],[round(float(x),3) for x in np.ptp(s.reshape(-1,3),axis=0)]))
print('parts by triangles',T.most_common(12)); print('false (triangles, height)',C.most_common(30))
for k in ex: print(k,len(ex[k]),ex[k][:3])
