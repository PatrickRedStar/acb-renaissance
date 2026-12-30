"""91772a52 holds a blood cell which is not repainted. blood.py hide: grey it in old.png. blood.py restore: original DXT5 blocks back, every mip."""
import sys;sys.path.insert(0,'..');sys.dont_write_bytecode=True
from core import *
k='91772a52'
if sys.argv[1]=='hide':
    a=np.asarray(Image.open(D/k/'old.png')).copy();s=a.shape[0];a[:s//8,s//4:s//2]=110;Image.fromarray(a).save(D/k/'old.png')
else:
    f=D/'maps'/(k+'.tex');o=(G/(k+'.tex')).read_bytes();b=bytearray(f.read_bytes());w,h,_,n=head(f);p=20
    for _ in range(n):
        bw,bh=max(1,(w+3)//4),max(1,(h+3)//4)
        for y in range(bh//8):
            q=p+(y*bw+bw//4)*16;e=p+(y*bw+bw//2)*16;b[q:e]=o[q:e]
        p+=bw*bh*16;w=max(1,w//2);h=max(1,h//2)
    assert p==len(o)==len(b);f.write_bytes(b);print('blood cell restored')
    j=D/'lit'/(k+'.jpg');i=Image.open(j).convert('RGB');i.paste(i.crop((256,0,512,256)),(256,910));i.save(j,quality=95)   # the preview was lit before the restore
