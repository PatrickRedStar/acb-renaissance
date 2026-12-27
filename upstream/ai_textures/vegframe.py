"""Сквозные зелёные текстуры кадра из gfx_dump (файл без строк psc/vsc) -> лист S/veg2.jpg. vegframe.py ФАЙЛ"""
import sys,re,os,collections; sys.path.insert(0,'ai_textures')
from covers import hd,M
from PIL import Image,ImageDraw; import numpy as np
S='/tmp/acb-graphics-lab/'; C=collections.Counter(); T=collections.Counter(); R=[]
for l in open(sys.argv[1],errors='ignore'):
    m=re.match(r'drawI? (\d+)',l)
    if m:
        for k in set(re.findall(r's[0-3]:[0-9a-f]+=([0-9a-f]{8})',l)): C[int(k,16)]+=1; T[int(k,16)]+=int(m[1])
for k,n in C.items():
    try: a=hd(k)
    except (NotImplementedError,FileNotFoundError): continue
    q=a[min(2,len(a)-1)]; tr=(q[...,3]<100).mean()
    if .05<tr<.98 and q.shape[0]>32:
        g=q[q[...,3]>128][:,:3].mean(0)
        if g[1]>=g[0]*.93 and g[1]>g[2]*1.05: R.append((k,n,T[k],M[k][0] if k in M else '?',a[0].shape,M[k][1:3] if k in M else None,next(x for x in a if max(x.shape[:2])<=512)))
R=sorted(R,key=lambda x:-x[2])[:24]; o=Image.new('RGB',(6*320,335*((len(R)+5)//6)),(150,150,170)); d=ImageDraw.Draw(o)
for i,(k,n,t,nm,sh,sz,q) in enumerate(R): print('%08x рисований %d треугольников %d %s HD %s родная %s'%(k,n,t,nm,sh[:2],sz)); im=Image.fromarray((q[...,:3]*(q[...,3:]/255)+np.array([150,150,170.])*(1-q[...,3:]/255)).astype(np.uint8)); im.thumbnail((315,315)); o.paste(im,(i%6*320,i//6*335+14)); d.text((i%6*320,i//6*335),'%08x %s'%(k,nm[:40]),fill='black')
o.save(S+'veg2.jpg',quality=92)
