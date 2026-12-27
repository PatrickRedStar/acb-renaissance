"""Та же маска свечения, что в gfx/ao/lmask.hlsl, по кадрам записи: где она срабатывает. glowmask.py ПАПКА ЛИСТ.jpg"""
import sys,glob,numpy as np
from PIL import Image
from multiprocessing import Pool
def one(f):
    a=np.asarray(Image.open(f).convert('RGB').resize((640,360),Image.BOX),np.float32)/255; a[:95,:100]=0
    if a.mean()>.45: return None
    r,g,b=a[...,0],a[...,1],a[...,2]; w=np.clip((r-.86)*8,0,1)*np.clip((r-b-.3)*5,0,1)
    if w.sum()<2: return None
    ys,xs=np.nonzero(w>.1)
    if len(xs)<3: return None
    m=w>.1; return float(w.sum()),f,int(np.median(xs))*4,int(np.median(ys))*4,tuple(a[m].mean(0).round(2).tolist())
if __name__=='__main__':
    F=sorted(glob.glob(sys.argv[1]+'/*.jpg'))
    with Pool(8) as p: R=[x for x in p.map(one,F) if x]
    print(len(F),'кадров, маска есть в',len(R)); pick=R[::max(1,len(R)//16)][:16]; o=Image.new('RGB',(2560,1440))
    for i,x in enumerate(pick):
        im=Image.open(x[1]).convert('RGB').resize((640,360)); a=np.asarray(im).copy(); f=a.astype(np.float32)/255; w=np.clip((f[...,0]-.86)*8,0,1)*np.clip((f[...,0]-f[...,2]-.3)*5,0,1); a[w>.1]=(0,255,255); o.paste(Image.fromarray(a),(i%4*640,i//4*360)); print(i,round(x[0]),x[1].split('/')[-1],*x[2:])
    o.save(sys.argv[2],quality=88)
