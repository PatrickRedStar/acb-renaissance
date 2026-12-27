"""Все HD-текстуры против оригинала: средний цвет видимых точек и доля непрозрачного на каждом мип-уровне <=256. Печатает расхождения."""
import os,sys,struct,io,pickle,numpy as np
from multiprocessing import Pool
from PIL import Image
W="ai_textures/work_v4/"; M=pickle.load(open(W+"meta.pkl","rb"))
def dds(w,h,f,p):
    bs=8 if f==b"DXT1" else 16; hd=b"DDS "+struct.pack("<7I",124,0x81007,h,w,max((w+3)//4,1)*max((h+3)//4,1)*bs,0,1)+b"\0"*44+struct.pack("<2I4s5I",32,4,f,0,0,0,0,0)+struct.pack("<5I",0x1000,0,0,0,0)
    return np.asarray(Image.open(io.BytesIO(hd+p)).convert("RGBA"),np.float32)
def st(a):
    v=a[...,3]>=128; return (a[...,:3][v].mean() if v.any() else -1), v.mean()
def one(k):
    try:
        b=open(f"gfx/hd/{k:08x}.tex","rb").read(); w,h,f,m=struct.unpack_from("<2I4sI",b,4)
        if f not in (b"DXT1",b"DXT5"): return None
        o=np.load(f"{W}in/{k:08x}.npy").astype(np.float32); mo,co=st(o); r=[]; q=20
        for l in range(m):
            x,y=max(w>>l,1),max(h>>l,1); n=((x+3)//4)*((y+3)//4)*(8 if f==b"DXT1" else 16)
            if max(x,y)<=256 and min(x,y)>=8 or l==m-1 and l==0: r.append((l,x)+st(dds(x,y,f,b[q:q+n])))
            q+=n
        return k,q==len(b),mo,co,r
    except Exception as e: return k,str(e)[:60],0,0,[]
if __name__=="__main__":
    os.nice(15); ks=[k for k in M if os.path.exists(f"gfx/hd/{k:08x}.tex") and M[k][5]!="nrm"]
    with Pool(8) as P: R=[x for x in P.imap_unordered(one,ks,16) if x]
    print("проверено",len(R),"длина файла не сходится",[ (f"{x[0]:08x}",x[1]) for x in R if x[1] is not True][:8]); B=[]
    for k,ok,mo,co,r in R:
        for l,x,a,c in r:
            if mo>12 and a>=0 and a<mo*.5 or abs(c-co)>.25: B.append((M[k][0],f"{k:08x}",M[k][7],"уровень",l,x,"яркость %.0f->%.0f"%(mo,a),"непрозрачно %.2f->%.2f"%(co,c))); break
    print("подозрительных",len(B)); [print("  ",*b) for b in B[:40]]
