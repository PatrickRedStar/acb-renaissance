"""fan.py build, with one exception: the eagle banner, the carved scenes and the lettering of 3d35fdda stay the game's own picture."""
import sys;sys.path.insert(0,'..')
import core,fan
from core import *
from PIL import ImageFilter
KEEP={'3d35fdda':[(.605,.585,1,.765),(.655,0,1,.155),(0,.083,.465,.155),(0,.218,1,.325)]}
CALM={'e1528c92':(.8,.04),'f93aa86f':(.55,.04),'723be0a5':(.5,.03),'570e5e63':(1.,.008)}   # part and width: broad patches that show when the tile repeats
plain=core.paint
def paint(k):
    im=plain(k)
    if k in KEEP:
        old=Image.fromarray(R.read(G/(k+'.tex'))[0][...,:3]);w,h=old.size;im=im.resize(old.size,3);m=np.zeros((h,w),np.uint8)
        for a,b,c,d in KEEP[k]:m[int(b*h):int(d*h),int(a*w):int(c*w)]=255
        im=Image.composite(old,im,Image.fromarray(m).filter(ImageFilter.GaussianBlur(3)))
    if k in CALM:
        p,s=CALM[k];c=np.asarray(im).astype(float);im=Image.fromarray((c-p*(np.stack([R.blur(c[...,i],s*len(c)) for i in range(3)],2)-c.mean((0,1)))).clip(0,255).astype(np.uint8))
    if k=='af00e69e':   # lead and bars stay pure black
        old=R.read(G/(k+'.tex'))[0][...,:3];im=im.resize(old.shape[1::-1],3);c=np.asarray(im).copy();c[old.max(2)<10]=0;im=Image.fromarray(c)
    return im
core.paint=paint
if __name__=='__main__':sys.exit(fan.make(sys.argv[1:] or list(M)))
