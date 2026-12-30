"""Plain background of an atlas: flat texels close to its colour. """
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
SEED={'f9ab42ef':(255,255,255),'ebf92f10':(157,150,140),'202ac87c':(157,150,140),'95a7a2d8':(102,93,90),'61064932':(159,150,140)}   # 6cede788 has only thin gaps
def back(k,c):
    l=c.astype(np.int16);hi=l.max(2);lo=l.min(2)
    for ax in (0,1):
        hi=np.max([np.roll(hi,s,ax) for s in range(-3,4)],0);lo=np.min([np.roll(lo,s,ax) for s in range(-3,4)],0)
    spread=np.zeros(hi.shape,np.int16)
    for i in range(3):
        a=b=l[...,i]
        for ax in (0,1):a=np.max([np.roll(a,s,ax) for s in range(-3,4)],0);b=np.min([np.roll(b,s,ax) for s in range(-3,4)],0)
        spread=np.maximum(spread,a-b)
    flat=spread<9;q=SEED[k]
    near=np.abs(l-np.array(q)).max(2)<13;m=flat&near
    for _ in range(5):m=grow(m,1)&near
    core_=m   # drop specks in smooth stone: keep only what grows from a spot 17 texels wide
    for ax in (0,1):core_=np.min([np.roll(core_,s,ax) for s in range(-8,9)],0)
    for ax in (0,1):core_=np.max([np.roll(core_,s,ax) for s in range(-12,13)],0)
    return m&core_
if __name__=='__main__':
    for k in SEED:
        a,_=R.read(G/(k+'.tex'));m=back(k,a[...,:3]);v=a[...,:3].copy();v[m]=(255,0,255);print(k,m.mean());h,w=m.shape
        Image.fromarray(v).resize((1024,1024*h//w),0).save(sys.argv[1]+f'/m_{k}.png')
