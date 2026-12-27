"""Альфа волос: родная против HD, картинкой и числами. hairalpha.py ключ [ключ...] -> S/ha.jpg"""
import os,sys,struct,numpy as np; sys.path.insert(0,"ai_textures")
from fixalpha import *
from PIL import Image
S='/tmp/acb-graphics-lab/'
def hd0(k):
    b=open(f"gfx/hd/{k:08x}.tex","rb").read(); w,h,f,m=struct.unpack_from("<2I4sI",b,4); return dds(w,h,f,b[20:20+w*h]),m
if __name__=="__main__":
    K=[int(x,16) for x in sys.argv[1:]]; o=Image.new('RGB',(2000,500*len(K)))
    for j,k in enumerate(K):
        u=lambda x:np.asarray(x).round().clip(0,255).astype(np.uint8); og=orig(k); a=u(og[max(og)]); q,m=hd0(k); q=u(q); b=q[...,3]; print(f"{k:08x}",M[k][0],a.shape,b.shape,'уровней',m)
        for n,x in (('родная',a),('HD',b)): print('  ',n,'доли: 0: %.2f, 1–127: %.2f, 128–199: %.2f, 200–249: %.2f, 250+: %.2f'%((x<1).mean(),((x>0)&(x<128)).mean(),((x>127)&(x<200)).mean(),((x>199)&(x<250)).mean(),(x>249).mean()))
        f=lambda x:Image.fromarray(x).resize((500,500),Image.LANCZOS); o.paste(f(q[...,:3]),(0,j*500)); o.paste(f(a),(500,j*500)); o.paste(f(b),(1000,j*500)); d=np.asarray(f(b),int)-np.asarray(f(a),int); o.paste(Image.fromarray(np.clip(128+d,0,255).astype(np.uint8)),(1500,j*500))
    o.save(S+'ha.jpg',quality=90)
