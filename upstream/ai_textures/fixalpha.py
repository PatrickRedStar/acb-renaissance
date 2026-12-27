"""Прозрачность HD-мипов: у игры пороги отсечения разные (78..160) и ещё множатся на прозрачность вершин, поэтому на каждом уровне подгоняем всё распределение альфы,
а не одну точку 128. Листва и сено: не реже, чем вблизи и чем у игры; остальное: ровно как у игры. Меняются только альфа-блоки. -> gfx/hd_a/<ключ>.tex"""
import os,sys,io,struct,zlib,numpy as np,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
from PIL import Image
from tex import T; from forge import entries; from datafile import chunks; from repack import *; from cmpmean import dds,M
SRC,OUT="backup_brotherhood/","gfx/hd_a"; FCC={2:b"DXT1",3:b"DXT1",4:b"DXT3",5:b"DXT5"}; NM=collections.defaultdict(list)
for x in T: NM[x[6]].append(x)
def orig(k):
    for x in NM[M[k][0]]:
        if not os.path.exists(SRC+x[0]): continue
        f,e,_=entries(SRC+x[0]); o,_,s=next(t for t in e if t[1]==x[1]); f.seek(o); d=chunks(f.read(0x1b8+s))[1][1]; f.close(); r=d[x[8]:x[8]+x[9]]
        if zlib.crc32(r)!=k: continue
        b,w,h,fm,m,sz=parse(r); p=r[b+D:b+D+sz]; out={}; q=0
        for l in range(m):
            X,Y=max(w>>l,1),max(h>>l,1); c=((X+3)//4)*((Y+3)//4)*(8 if fm in (2,3) else 16)
            if min(X,Y)>=4: out[max(X,Y)]=dds(X,Y,FCC[fm],p[q:q+c])[...,3]
            q+=c
        return out
qu=lambda a,n: np.interp((np.arange(n)+.5)/n,(np.arange(a.size)+.5)/a.size,np.sort(a,None))
def match(al,tg):      # ранги точек остаются, значения берутся из нужного распределения
    r=np.empty(al.size,np.int64); r[np.argsort(al,None,kind="stable")]=np.arange(al.size); return tg[r].reshape(al.shape)
def one(k):
    b=open(f"gfx/hd/{k:08x}.tex","rb").read(); w,h,f,m=struct.unpack_from("<2I4sI",b,4)
    if f!=b"DXT5" or m<2: return k,"не DXT5"
    n0=w*h; q=20; base=dds(w,h,f,b[20:20+n0])[...,3]
    if base.std()<2: return k,"альфа ровная"
    og=orig(k)
    if not og: return k,"нет родной"
    veg=M[k][5]=="veg"; big=max(og); parts=[b[:20+n0]]; q=20+n0; ch=0
    for l in range(1,m):
        X,Y=max(w>>l,1),max(h>>l,1); c=((X+3)//4)*((Y+3)//4)*16; s=b[q:q+c]; q+=c
        if min(X,Y)>=4:
            now=dds(X,Y,f,s)[...,3]; al=np.asarray(Image.fromarray(base).resize((X,Y),Image.BOX)); z=max(X,Y); g=og[min(z,big)] if min(z,big) in og else None
            if veg: tg=qu(base,X*Y); tg=np.maximum(tg,qu(g,X*Y)) if g is not None and z<=big else tg
            elif g is not None and z<=big: tg=qu(g,X*Y)
            else: tg=None
            if tg is not None and np.abs(np.sort(now,None)-tg).mean()>5:
                a=match(al,tg).round().clip(0,255).astype(np.uint8); t=io.BytesIO(); Image.fromarray(np.dstack([a*0,a*0,a*0,a])).save(t,"DDS",pixel_format="DXT5"); e=np.frombuffer(t.getvalue()[128:],np.uint8).reshape(-1,16); v=np.frombuffer(s,np.uint8).reshape(-1,16).copy(); assert e.shape==v.shape; v[:,:8]=e[:,:8]; s=v.tobytes(); ch+=1
        parts.append(s)
    if not ch: return k,"и так верно"
    d=b"".join(parts); assert len(d)==len(b); p=f"{OUT}/{k:08x}.tex"; open(p+".tmp","wb").write(d); os.replace(p+".tmp",p); return k,"исправлено"
if __name__=="__main__":
    os.makedirs(OUT,exist_ok=True); os.nice(19); i,n=int(sys.argv[1]),int(sys.argv[2]); ks=sorted(k for k,v in M.items() if v[5]!="nrm" and v[3] in (3,4,5) and os.path.exists(f"gfx/hd/{k:08x}.tex") and not os.path.exists(f"{OUT}/{k:08x}.tex")); ks=[k for k in ks if M[k][5]=="veg"]+[k for k in ks if M[k][5]!="veg"]; ks=ks[i::n]; c=collections.Counter()
    for k in ks:
        try: c[one(k)[1]]+=1
        except Exception as e: c["ошибка "+str(e)[:50]]+=1
    print(i,len(ks),dict(c))
