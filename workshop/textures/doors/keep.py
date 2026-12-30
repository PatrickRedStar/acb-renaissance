"""keep.py hide  : after fan.py prep, cover figures, faces and lettering in old.png with one flat colour
keep.py merge : after fan.py paint, put the old picture back there; painting stays in painted.png"""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from core import *
from PIL import ImageDraw,ImageFilter
BOX={   # per cent of width and height: left, top, right, bottom
'f1349b86':[(0,49,25.6,54.8),(56.4,60.4,79.8,69.1)],
'0567e7f1':[(2.3,72,22.2,80.8)],
'de47247b':[(91.6,54.5,100,100),(23.8,8.8,34.3,51.2),(7.8,32.4,17,39.8),(62.6,54.6,79.9,100)],
'04909f29':[(55,64.6,64.6,100)]}
# grips: light edge and shadow of the game map come back row by row. key: (left, top, right, bottom per cent, where to apply left, right, stretch)
EDGE={'0567e7f1':[(0,90.2,100,100,0,100,1.05)],'d37c995b':[(8,0,92,20,0,100,1.06),(9,20,91,72,6.5,93.5,1.25),(8,72,92,100,6.5,93.5,1.15)]}
LUM=np.array([.3,.59,.11])
def edges(c,was,alpha,k):
    h,w=c.shape[:2];v=(alpha>=96)&(was.max(2)>=14) if M[k][5] is not None else np.ones((h,w),bool)
    for x,y,X,Y,l,r,s in EDGE.get(k,[]):
        x,X,l,r=(round(q*w/100) for q in (x,X,l,r));y,Y=round(y*h/100),round(Y*h/100);z=v[y:Y,x:X];n=z.sum(1)
        a,b=((t[y:Y,x:X]@LUM*z).sum(1)/np.maximum(n,1) for t in (was,c));m=np.average(a,weights=n);a=np.where(n>0,(m+(a-m)*s).clip(2,250),b)
        up=((a-b)/(255-b)).clip(0,1)[:,None,None];down=(a/np.maximum(b,1)).clip(0,1)[:,None,None]   # lighten towards white, darken by a factor: the row mean is met without clipping
        p=c[y:Y,l:r];p[:]=(p+(255-p)*up)*down
def boxes(k,w,h):return [tuple(round(v*s/100) for v,s in zip(b,(w,h,w,h))) for b in BOX.get(k,[])]
for k in sys.argv[2:] or M:
    if sys.argv[1]=='hide':
        im=Image.open(D/k/'old.png').convert('RGB');a=np.asarray(im);d=ImageDraw.Draw(im)
        for x,y,X,Y in boxes(k,*im.size):d.rectangle((x,y,X-1,Y-1),fill=tuple(int(v) for v in np.median(a[y:Y,x:X].reshape(-1,3),0)))
        im.save(D/k/'old.png');continue
    p=D/k/'painted.png'
    if not p.exists():(D/k/'new.png').rename(p)
    was=R.read(G/(k+'.tex'))[0];h,w=was.shape[:2];m=Image.new('L',(w,h));d=ImageDraw.Draw(m)
    for x,y,X,Y in boxes(k,w,h):
        f=max(w,h)//400;d.rectangle((x+f*(x>0),y+f*(y>0),X-1-f*(X<w),Y-1-f*(Y<h)),fill=255)
    m=np.asarray(m.filter(ImageFilter.GaussianBlur(max(w,h)/900)))/255.
    if k=='708e32ef':m=np.clip(np.asarray(Image.fromarray(was[...,3]).filter(ImageFilter.GaussianBlur(4)))/40.,0,1);m[:,int(.975*w):]=1   # lamps and the glowing side strip must match their glow mask
    m0=m;m=m[...,None];c=np.asarray(Image.open(p).convert('RGB').resize((w,h),3)).astype(float);alpha=was[...,3];was=was[...,:3].astype(float)
    for x,y,X,Y in boxes(k,w,h) if k!='04909f29' else []:   # the painter's shift of the flat cover colour is the colour match for the old piece
        z=np.s_[y:Y,x:X];was[z]=(was[z]*np.clip(np.median(c[z],(0,1))/np.median(was[z],(0,1)),.7,1.6)).clip(0,255)
    if k=='0567e7f1':c*=was.mean()/c.mean()   # so that build() does not darken the edges again
    edges(c,was,alpha,k)
    if k=='708e32ef':q=m0<.02;c*=was[q].mean()/c[q].mean()   # metal at the old brightness, so build() leaves the lamps as they were
    Image.fromarray((c*(1-m)+was*m+.5).clip(0,255).astype(np.uint8)).save(D/k/'new.png')
