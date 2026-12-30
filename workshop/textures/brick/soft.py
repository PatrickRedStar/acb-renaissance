"""soft.py: new.png from paint0.png with calmer relief contrast (no false grips) and calmer colour. Grain under 1.5 px stays."""
import sys,shutil;sys.path[:0]=['..'];sys.dont_write_bytecode=True
from core import *
K={'ef84585b':(.72,.8),'09aad89d':(.72,.8),'9181d647':(1,.78),'c2810e6e':(.74,.8),'c9af77f2':(.9,.9)}   # brightness detail, colour detail
A=np.array([[.3,1,.5],[.59,-1,.5],[.11,0,-1]]);B=np.linalg.inv(A)
for k,(l,h) in K.items():
    p=D/k/'paint0.png'
    if not p.exists():shutil.copyfile(D/k/'new.png',p)
    x=np.asarray(Image.open(p).convert('RGB')).astype(float)@A
    for i,q in enumerate((l,h,h)):
        s=R.blur(x[...,i],1.5);x[...,i]+=(s-s.mean())*(q-1)
    Image.fromarray((x@B+.5).clip(0,255).astype(np.uint8)).save(D/k/'new.png')
