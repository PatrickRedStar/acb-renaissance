"""capes.bin -> сетки {c: dict(nv,n,keys,st,on,ix)} и кадры {c: [(кадр, мс, W 3x4, вершины байтами)]}"""
import struct,numpy as np,os
G=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/capes.bin')
def read(p=G,only=None):
    b=open(p,'rb').read(); o=0; M={}; F={}
    while o+40<=len(b):
        h=struct.unpack_from('<10I',b,o); o+=40
        if h[0]==1: on,=struct.unpack_from('<I',b,o); o+=4; c,nv,n=h[1:4]; M[c]=dict(nv=nv,n=n,keys=h[4:7],cull=h[7],st=h[8],on=on,ix=np.frombuffer(b,'<u2',n*3,o).reshape(-1,3).astype(int)-h[9]); o+=n*6; F[c]=[]
        elif h[0]==2:
            c,fr,ms,sz=h[1:5]
            if o+48+sz>len(b): break
            if only is None or c in only: F[c].append((fr,ms,np.frombuffer(b,'<f4',12,o).reshape(3,4),np.frombuffer(b,np.uint8,sz,o+48).reshape(M[c]['nv'],-1)))
            o+=48+sz
        else: print('сбой на',o); break
    return M,F
def pos(m,v): return np.frombuffer(v[:,:12].tobytes(),'<f4').reshape(-1,3)
