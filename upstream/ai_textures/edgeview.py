"""Лист «до и после» для правки краёв: edgeview.py КЛЮЧ... -> S/edge2.jpg (сверху было, снизу стало)"""
import sys,os; sys.path.insert(0,'ai_textures')
from covers import hd
from PIL import Image; import numpy as np
S='/tmp/acb-graphics-lab/'; B=np.array([190,180,160.]); V=lambda a:Image.fromarray((a[...,:3]*(a[...,3:]/255)+B*(1-a[...,3:]/255)).astype(np.uint8))
K=[int(x,16) for x in sys.argv[1:] if os.path.exists(f'gfx/hd_edge/{x}.tex')]; o=Image.new('RGB',(len(K)*235,475))
for i,k in enumerate(K):
    a=hd(k,'gfx/hd_edge')[0]; al=a[...,3]; h,w=al.shape; n=min(170,h,w); y,x=max(((y,x) for y in range(0,h-n+1,n//2) for x in range(0,w-n+1,n//2)),key=lambda p:-abs((al[p[0]:p[0]+n,p[1]:p[1]+n]>128).mean()-.5))
    for j,q in enumerate((a,hd(k)[0])): o.paste(V(q[y:y+n,x:x+n]).resize((232,232),Image.BILINEAR),(i*235,j*238))
o.save(S+'edge2.jpg',quality=93); print(len(K),'образцов')
