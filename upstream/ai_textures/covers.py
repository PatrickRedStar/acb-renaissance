"""Доля непрозрачного по уровням: родные мипы игры против HD. covers.py ключ порог"""
import os,sys,struct,pickle,zlib,numpy as np; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from tex import T,hdr; from forge import entries; from datafile import chunks; from repack import *; from cmpmean import dds,M
FCC={2:b"DXT1",3:b"DXT1",4:b"DXT3",5:b"DXT5"}
def orig(k):   # все родные уровни RGBA
    n=M[k][0]
    for x in T:
        if x[6]!=n or not os.path.exists("backup_brotherhood/"+x[0]): continue
        f,e,_=entries("backup_brotherhood/"+x[0]); o,_,s=next(t for t in e if t[1]==x[1]); f.seek(o); d=chunks(f.read(0x1b8+s))[1][1]; f.close(); r=d[x[8]:x[8]+x[9]]
        if zlib.crc32(r)!=k: continue
        b,w,h,fm,m,sz=parse(r); p=r[b+D:b+D+sz]; out=[]; q=0
        for l in range(m):
            X,Y=max(w>>l,1),max(h>>l,1); c=((X+3)//4)*((Y+3)//4)*(8 if fm in (2,3) else 16)
            if min(X,Y)>=4: out.append(dds(X,Y,FCC[fm],p[q:q+c]))
            q+=c
        return out
def hd(k,d="gfx/hd"):
    b=open(f"{d}/{k:08x}.tex","rb").read(); w,h,f,m=struct.unpack_from("<2I4sI",b,4); q=20; out=[]
    for l in range(m):
        X,Y=max(w>>l,1),max(h>>l,1); c=((X+3)//4)*((Y+3)//4)*(8 if f==b"DXT1" else 16)
        if min(X,Y)>=4: out.append(dds(X,Y,f,b[q:q+c]))
        q+=c
    return out
if __name__=="__main__":
    k=int(sys.argv[1],16); t=float(sys.argv[2]); print(M[k][0])
    for n,ls in (("игра",orig(k)),("HD",hd(k))):
        for a in ls:
            if a.shape[1]<=1024: print(n,f"{a.shape[1]:5d}"," ".join(f"{v}:{(a[...,3]*v>=t).mean():.2f}" for v in (1,.9,.8,.7,.6)))
