"""Every mesh of the archive with a window atlas, all detail levels: run/all.in (like run/h.in) and run/all.txt."""
import struct,sys,numpy as np
import holds as H, extract
from extract import mesh as raw, MESH
try: H.mesh(0)
except Exception: pass
r=H._mesh[0]; n=0
with open('run/all.in','wb') as f, open('run/all.txt','w') as g:
    for i,(name,b) in r[MESH].items():
        if not name.startswith('RMA_'): continue
        try: _,_,k=H.mesh(i)
        except Exception: continue
        for skin,key in ((0,'469065ea'),(1,'b662d5f2')):
            if key not in k: continue
            m=raw(b); q=np.nonzero(k==key)[0]; a,z=q.min(),q.max()+1
            if (k[a:z]!=key).any(): a,z=max(((s[2],s[2]+s[3]) for s in m['sub'] if k[s[2]]==key),key=lambda q:q[1]-q[0])
            v=np.zeros(len(m['p']),dtype=[('p','<f4',4),('uv','<f4',2),('l','<f4'),('n','u1',4),('t','u1',4),('c','u1',4)])
            v['p'][:,:3]=m['p']; v['p'][:,3]=m['sign']; v['uv']=m['uv']/16; v['l']=.6; v['n']=m['normal']; v['t']=m['tangent']; v['c']=m['color']
            f.write(struct.pack('<6i',i-(1<<32) if i>>31 else i,len(v),len(m['faces']),a,z-a,skin)+v.tobytes()+m['faces'].astype('<u2').tobytes()); g.write(f'{i:08x} {name}\n'); n+=1
print(n)
