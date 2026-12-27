"""Проверка fixalpha: доля видимого на порогах 78..160 на уровнях 16..256 против уровня 0 HD (листва) или родного уровня игры; цветовые блоки и длина не изменились."""
import os,sys,struct,numpy as np; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
from fixalpha import *
from covers import hd
def one(k):
    a=open(f"gfx/hd/{k:08x}.tex","rb").read(); b=open(f"gfx/hd_a/{k:08x}.tex","rb").read(); w,h=struct.unpack_from("<2I",a,4)
    if len(a)!=len(b) or a[:20+w*h]!=b[:20+w*h]: return k,"длина или уровень 0",0,0
    x=np.frombuffer(a[20:],np.uint8).reshape(-1,16)[:,8:]; y=np.frombuffer(b[20:],np.uint8).reshape(-1,16)[:,8:]
    if not np.array_equal(x,y): return k,"цвет изменился",0,0
    og=orig(k); veg=M[k][5]=="veg"; r=[]
    for q in (hd(k),hd(k,"gfx/hd_a")):
        e=0; b0=q[0][...,3]
        for t in q:
            z=max(t.shape[:2])
            if 16<=z<=max(og):
                for th in (78,100,128,150,160): c=(t[...,3]>=th).mean(); g=(og[z]>=th).mean() if z in og else c; g=max(g,(b0>=th).mean()) if veg else g; e=max(e,abs(c-g))
        r.append(e)
    return (k,"ок" if r[1]<.08 else "расхождение",*r)
if __name__=="__main__":
    os.nice(15)
    with Pool(5) as P: R=list(P.imap_unordered(one,[int(f[:8],16) for f in os.listdir("gfx/hd_a") if f.endswith(".tex")],4))
    print(collections.Counter(r[1] for r in R),"худшее расхождение: было в среднем %.3f, стало %.3f"%(np.mean([r[2] for r in R]),np.mean([r[3] for r in R]))); [print("  ",M[r[0]][0],M[r[0]][5],r[1],round(r[2],2),round(r[3],2)) for r in sorted(R,key=lambda r:-r[3])[:8]]
