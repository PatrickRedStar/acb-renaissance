"""fan.py build, plus: no mip may be darker than the same mip of the old map (visible area),
and the white background of the painting is filled from the leaves around it, so no white speck stays inside the mask. Args: KEY..."""
import sys;sys.dont_write_bytecode=True
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
import fan,core
from core import R,G,M,np
enc=R.encode
def encode(tool,path,mode,levels):
    if path.stem in M:
        out=[]
        for new,old in zip(levels,fan.levels(G/(path.stem+'.tex'))):
            new=np.asarray(new).astype(float);m=old[...,3]>=96
            if m.any():
                for _ in range(3):new[...,:3]=(new[...,:3]*max(1,old[m][:,:3].mean()/max(new[m][:,:3].mean(),1e-6))).clip(0,255)
            out.append(new)
        levels=out
    enc(tool,path,mode,levels)
R.encode=encode
def paint(k):
    im=core.Image.open(core.D/k/'new.png').convert('RGB')
    if M[k][5]!=255:return im
    w,h,_,_=core.head(G/(k+'.tex'));c=np.asarray(im.resize((w,h),3)).astype(float)
    white=(c.min(2)>215)&(c.max(2)-c.min(2)<16)   # silver leaves stay, only the background goes
    return core.Image.fromarray(core.bleed(c,~core.grow(white,max(1,w//1024))).clip(0,255).astype(np.uint8))
core.paint=paint
sys.exit(fan.make(sys.argv[1:] or list(M)))
