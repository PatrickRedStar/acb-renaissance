"""Точный список текстур без пары: crc уровня 0 против gfx/hd/index.bin. Итог: work_v5/rest.pkl  {crc0: (имя,w,h,формат,мипы,архив,ид,смещ,размер)}"""
import os,sys,re,pickle,struct,zlib,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
from tex import T,hdr; from forge import entries; from datafile import chunks; from repack import *
SRC="backup_brotherhood/"; b=open("gfx/hd/index.bin","rb").read(); IX={x[0] for x in struct.iter_unpack("<2I",b)}
def one(a):
    fn,i,xs=a; os.nice(0); out={}
    try:
        f,e,_=entries(SRC+fn); o,_,s=next(t for t in e if t[1]==i); f.seek(o); d=chunks(f.read(0x1b8+s))[1][1]; f.close()
    except Exception as x: return {("ошибка",fn,i):str(x)}
    for x in xs:
        try: r=d[x[8]:x[8]+x[9]]; q,w,h,fm,m,sz=parse(r)
        except Exception as z: out[("ошибка",fn,x[6])]=str(z)[:60]; continue
        l0=((w+3)//4)*((h+3)//4)*(8 if fm in(2,3) else 16) if fm in (2,3,4,5) else w*h*4; c=zlib.crc32(r[q+D:q+D+l0])
        if c not in IX: out[c]=(x[6],w,h,fm,m,fn,i,x[8],x[9])
    return out
if __name__=="__main__":
    os.makedirs("ai_textures/work_v5",exist_ok=True); seen=set(); by=collections.defaultdict(list)
    for x in T:
        k=(x[6],)+tuple(hdr(x)[:4])
        if k in seen or not os.path.exists(SRC+x[0]): continue
        seen.add(k); by[(x[0],x[1])].append(x)
    J=[(a,c,v) for (a,c),v in by.items()]; print("записей",len(J),"текстур",len(seen),flush=True); R={}; os.nice(15)
    with Pool(6) as P:
        for m in P.imap_unordered(one,J,2): R.update(m)
    er={k:v for k,v in R.items() if isinstance(k,tuple)}; R={k:v for k,v in R.items() if not isinstance(k,tuple)}
    pickle.dump(R,open("ai_textures/work_v5/rest.pkl","wb")); print("без пары",len(R),"ошибок",len(er),collections.Counter(er.values()).most_common(3)); print("Мпикс всего",round(sum(v[1]*v[2] for v in R.values())/1e6,1)); print(collections.Counter(v[3] for v in R.values()))
