"""260d7624: saturation and vein contrast halfway between the old map and the painting (paint.png -> new.png)."""
import shutil
from core import *
k='260d7624';d=D/k
if not (d/'paint.png').exists():shutil.copyfile(d/'new.png',d/'paint.png')
new=Image.open(d/'paint.png').convert('RGB');c=np.asarray(new).astype(float);o=np.asarray(Image.open(d/'old.png').convert('RGB').resize(new.size,3)).astype(float)
y=np.array([.3,.59,.11]);L,Lo=c@y,o@y;C,Co=c-L[...,None],o-Lo[...,None]
b=lambda a:R.blur(a,new.size[0]/60)
# broad brightness and colour: the mean of both; fine detail: the painting, bright veins halved, dark channels kept
f=L-b(L);f=np.where(f>0,f*.5,f*.85)
sat=.55
l=(b(L)+b(Lo)*L.mean()/Lo.mean())/2+f
q=np.stack([b(C[...,i])*.35+b(Co[...,i])*.65+(C[...,i]-b(C[...,i]))*sat for i in range(3)],2)
Image.fromarray((l[...,None]+q).clip(0,255).astype(np.uint8)).save(d/'new.png');print('sat',sat)
