"""Все текстуры игры без повторов по содержимому нельзя узнать без чтения; тут — по (имя, размер, формат)."""
import os,sys,re,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from tex import T,hdr
seen={}
for x in T:
    w,h,_,f=hdr(x)[:4]; seen.setdefault((x[6],w,h,f),x[0])
suf=lambda n: re.sub(r"\d+$","",n.rsplit("_",1)[-1])
c=collections.defaultdict(lambda:[0,0])
for (n,w,h,f) in seen: a=c[suf(n)]; a[0]+=1; a[1]+=w*h
print("всего",len(seen)); [print(k,v[0],round(v[1]/1e6,1),"Mpx") for k,v in sorted(c.items(),key=lambda t:-t[1][1])[:16]]
p=collections.defaultdict(lambda:[0,0])
for (n,w,h,f) in seen:
    if n.endswith("DiffuseMap"): a=p[n.split("_")[0]]; a[0]+=1; a[1]+=w*h
print("Diffuse по приставкам:",[(k,v[0],round(v[1]/1e6,1)) for k,v in sorted(p.items(),key=lambda t:-t[1][1])[:45]])
print([k[0]+f" {k[1]}x{k[2]}" for k in seen if k[1]*k[2]>=1024*1024 and k[0].endswith("DiffuseMap") and re.search("ezio|ACR_|CV_|CR_",k[0],re.I)][:40])
