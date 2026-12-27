"""Каждая новая текстура против оригинала: размер файла, цвет и прозрачность после уменьшения до исходного размера."""
import os,sys,struct,numpy as np,collections; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
import build_v5 as B; from cmpmean import dds; from PIL import Image; import build_v3 as V
def one(k):
    p=f"gfx/hd/{k:08x}.tex"
    if not os.path.exists(p): return None
    b=open(p,"rb").read(); w,h,f,m=struct.unpack_from("<2I4sI",b,4); n,ow,oh,fm,mp,kd=B.M[k][:6]; q=20
    for l in range(m): X,Y=max(w>>l,1),max(h>>l,1); q+=X*Y*4 if f==B.RAW else ((X+3)//4)*((Y+3)//4)*(8 if f==b"DXT1" else 16)
    if q!=len(b): return k,"длина",0,0
    a=np.frombuffer(b[20:20+w*h*4],np.uint8).reshape(h,w,4)[...,[2,1,0,3]].astype(np.float32) if f==B.RAW else dds(w,h,f,b[20:20+w*h//(2 if f==b"DXT1" else 1)]); o=np.load(f"{B.W}/in/{k:08x}.npy").astype(np.float32); a=B.R(a,(ow,oh),Image.BOX)
    if kd=="nrm": xy=V.unpack_n(a,fm); oo=o[...,:2]/127.5-1; e=np.abs(xy.reshape(-1,2).mean(0)-oo.reshape(-1,2).mean(0)).max()*127; return k,"ок" if e<12 else "рельеф",e,0
    v=o[...,3]>8 if fm!=2 else np.ones((oh,ow),bool); e=np.abs(a[...,:3]-o[...,:3])[v].mean() if v.any() else 0; ea=np.abs(a[...,3]-o[...,3]).mean() if fm!=2 else 0; return k,"ок" if e<12 and ea<10 else "отличается",e,ea
if __name__=="__main__":
    os.nice(19); I,N=(int(sys.argv[1]),int(sys.argv[2])) if len(sys.argv)>2 else (0,1); KD=sys.argv[3] if len(sys.argv)>3 and sys.argv[3]!="del" else ""
    with Pool(4) as P: r=[x for x in P.imap_unordered(one,[k for k in B.M if k%N==I and (not KD or B.M[k][5]==KD)],8) if x]
    if "del" in sys.argv: [os.remove(f"gfx/hd/{x[0]:08x}.tex") for x in r if x[1]!="ок"]      # не прошла — в игре останется родная
    print(collections.Counter(x[1] for x in r),"среднее отличие цвета %.1f, прозрачности %.1f из 255"%(np.mean([x[2] for x in r]),np.mean([x[3] for x in r]))); [print("  ",B.M[x[0]][:6],x[1],round(float(x[2]),1),round(float(x[3]),1)) for x in sorted(r,key=lambda x:-x[2]-x[3])[:8]]
