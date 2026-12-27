"""Что в игре ещё без улучшенной копии: уникальные (имя, размер, формат), по видам."""
import os,sys,re,pickle,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from tex import T,hdr
meta=pickle.load(open("ai_textures/work_v4/meta.pkl","rb")); have={v[0] for k,v in meta.items() if os.path.exists(f"gfx/hd/{k:08x}.tex")}
u={}
for x in T:
    w,h,_,f=hdr(x)[:4]; u.setdefault((x[6],w,h,f),[]).append(x[0])
def suf(n):
    m=re.search(r"_?([A-Za-z]+Map|Mask|Alpha|Specular|Gloss|Ambient\w*|Lightmap\w*|LM\w*)\d*$",n); return m[1] if m else "прочее"
R=[(k,v) for k,v in u.items() if k[0] not in have]
if __name__=="__main__":
    print("всего уникальных",len(u),"с улучшенной копией",sum(k[0] in have for k in u),"без",len(R)); c=collections.Counter(suf(k[0]) for k,_ in R); print(c.most_common(16))
    for s,_ in c.most_common(9):
        q=[k for k,_ in R if suf(k[0])==s]; print("==",s,"размеры",collections.Counter(f"{k[1]}x{k[2]}" for k in q).most_common(6),"форматы",collections.Counter(k[3] for k in q).most_common(5)); print("   ",", ".join(sorted({k[0][:44] for k in q})[::max(1,len(q)//14)][:14]))
