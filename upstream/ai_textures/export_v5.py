"""v5: всё, что осталось без улучшенной копии (блеск, рельеф, эффекты, справочник, обучение, карты). Ключ = crc уровня 0 (как в index.bin)."""
import os,sys,re,pickle,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image
from forge import entries; from datafile import chunks; from repack import *; from export_v3 import pixels
SRC,W="backup_brotherhood/","ai_textures/work_v5"; PAD=16
SKIP=re.compile(r"CharacterSet|light ?map|Default Normal|_Occlusion_|^Occlusion_|DEBUG|noise|dither|random",re.I)
def kind(v):
    n,w,h,f=v[:4]
    if SKIP.search(n) or min(w,h)<8 or f not in (0,2,3,4,5) or f==0 and max(w,h)>64: return None
    if re.search(r"normal",n,re.I): return "nrm" if n.endswith("NormalMap") and f in (2,5) else None
    return "spc" if "SpecularMap" in n else "ui" if v[4]==1 or n.endswith("_Map") else "dif"
def one(a):
    fn,i,xs=a; f,e,_=entries(SRC+fn); o,_,s=next(t for t in e if t[1]==i); f.seek(o); d=chunks(f.read(0x1b8+s))[1][1]; f.close(); out={}
    for k,v in xs:
        kd=kind(v)
        if not kd: continue
        a,*_=pixels(d[v[7]:v[7]+v[8]]); c,al=a[...,:3],a[...,3]
        if c.reshape(-1,3).std(0).max()<1.5 and al.std()<1.5: continue      # одноцветная заглушка
        if kd=="nrm":
            xy=np.dstack([al,a[...,1]] if v[3]==5 else [a[...,0],a[...,1]]).astype(np.float32)/127.5-1; c=((np.dstack([xy,np.sqrt(np.clip(1-(xy**2).sum(-1),0,1))])+1)*127.5).round().astype(np.uint8)
        md="edge" if kd=="ui" else "wrap"; q=lambda t:np.pad(t,[(PAD,PAD),(PAD,PAD)]+[(0,0)]*(t.ndim-2),"wrap" if min(t.shape[:2])<PAD else md)
        out[k]=(v[0],v[1],v[2],v[3],v[4],kd,k,v[5]); np.save(f"{W}/in/{k:08x}.npy",np.dstack([c,al]))
        sub={"nrm":"r1","spc":"r0","dif":"r2","ui":"r3"}[kd]; Image.fromarray(q(c)).save(f"{W}/{sub}/{k:08x}.png")
        if al.std()>=1.5 and kd=="ui": Image.fromarray(q(al)).convert("RGB").save(f"{W}/alp/{k:08x}.png")
    return out
if __name__=="__main__":
    for d in ("in","r0","r1","r2","r3","alp","o_rgb","o_alp"): os.makedirs(f"{W}/{d}",exist_ok=True)
    os.nice(15); R=pickle.load(open(W+"/rest.pkl","rb")); by=collections.defaultdict(list)
    for k,v in R.items(): by[(v[5],v[6])].append((k,v))
    M={}
    with Pool(6) as P:
        for m in P.imap_unordered(one,[(a,b,x) for (a,b),x in by.items()],2): M.update(m)
    pickle.dump(M,open(W+"/meta.pkl","wb")); c=collections.Counter(v[5] for v in M.values()); print(len(M),c,{q:round(sum((v[1]+32)*(v[2]+32) for v in M.values() if v[5]==q)/1e6) for q in c},"Мпикс; пропущено",len(R)-len(M))
