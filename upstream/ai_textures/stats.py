"""Какие разрешения у текстур игры и какие уже подняты; список растительности."""
import os, sys, re, collections, pickle; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from tex import T, hdr
R=re.compile(r"tree|leaf|leaves|folia|grass|bush|plant|ivy|vine|hedge|flower|cypr|pine|oak|olive|branch|bark|veget|shrub|weed|field|ground|terrain|dirt|soil|hay|crop|fern|palm",re.I)
seen=set(); c=collections.Counter(); veg={}
for x in T:
    w,h,_,f=hdr(x)[:4]; n=x[6]
    if (n,w,h) in seen: continue
    seen.add((n,w,h))
    if n.endswith("DiffuseMap"): c[max(w,h)]+=1
    if R.search(n): veg[n]=(w,h,f,x[0])
print("Diffuse по большей стороне:",sorted(c.items()))
print(len(veg)); 
for n,v in sorted(veg.items()): print(n,*v)
