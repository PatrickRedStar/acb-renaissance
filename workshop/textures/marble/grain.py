"""8a598ddb: calm second painting (try2.png) plus the fine grain, pores and chips of the old map and of try1.png; the waves stay out."""
import shutil
from core import *
k='8a598ddb';d=D/k
if not (d/'try2.png').exists():shutil.copyfile(d/'new.png',d/'try2.png')
o=R.read(G/(k+'.tex'))[0][...,:3].astype(float);h,w=o.shape[:2]
one,two=[np.asarray(Image.open(d/n).convert('RGB').resize((w,h),3)).astype(float) for n in ('try1.png','try2.png')]
hp=lambda a,s:np.stack([a[...,i]-R.blur(a[...,i],s) for i in range(3)],2)
gain=two.mean()/o.mean()
Image.fromarray((two+hp(o,14)*.6*gain+hp(one,8)*.25).clip(0,255).astype(np.uint8)).save(d/'new.png')
