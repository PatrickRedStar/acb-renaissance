"""tone.py [KEY...]: after parts.py join. Gives ledges in KEY/new.png at least the light edge and shadow of the game map (tone only).
Banded maps by rows; the cut-out frame 84db98c5 only gets deeper recesses. The untouched painting is kept in KEY/plain.png."""
import sys;sys.dont_write_bytecode=True
sys.path[:0]=[str(__import__('pathlib').Path(__file__).resolve().parents[1])]
from core import *
from fan import cpu
AREA=['84db98c5'];ROWS='5c644cd5 9ab3f72a 21077ec3 57db313f ce5c42b2 eba3910d 0082c347'.split()
def soft(l,s):
    r=np.arange(-4*int(s+1),4*int(s+1)+1);g=np.exp(-r*r/(2*s*s));g/=g.sum();return np.convolve(np.pad(l,len(r)//2,'edge'),g,'valid')
def tone(k):
    f=D/k/'plain.png'
    if not f.exists():shutil.copyfile(D/k/'new.png',f)
    a=R.read(G/(k+'.tex'))[0];h,w=a.shape[:2];v=(a[...,3]>=96).astype(float) if spec[k]['hole'] is not None else np.ones((h,w))
    n=np.asarray(Image.open(f).convert('RGB').resize((w,h),3)).astype(float);W=np.array([.3,.59,.11]);o=a[...,:3]@W;gain=np.ones((h,w))
    n*=((o*v).sum()/((n@W)*v).sum())
    if k in AREA:   # no colour noise, half the finest grain, recesses deepened until the fine contrast (see ledge.py) is just above the game map
        area=lambda x,s:R.blur(x*v,s)/np.maximum(R.blur(v,s),1e-3)
        std=lambda l:(l-R.blur(l*v,8)/np.maximum(R.blur(v,8),1e-3))[v>0].std()
        l=n@W;hue=np.stack([area(n[...,i],14) for i in range(3)],2)/np.maximum(area(l,14),1)[...,None];b=area(l,1.5);l=b+.5*(l-b);m=(l*v).sum()/v.sum();a0,a1=0.,1.5
        for _ in range(12):
            p=(a0+a1)/2;q=(l*np.clip((np.maximum(l,8)/m)**p,.3,1.5));q*=m/((q*v).sum()/v.sum());a0,a1=(p,a1) if std(q)<1.14*std(o) else (a0,p)
        n=q[...,None]*hue*v[...,None];print(k,'power %.2f fine %.1f game %.1f'%(p,std(q),std(o)))
    for _ in range(0 if k in AREA else 4):   # matching the frame by area copies the old blotches
        l=(n*gain[...,None]).clip(0,255)@W
        A,B=o.mean(1),l.mean(1);s=max(.7,h/1500)
        a1,b1=soft(A,s),soft(B,s);da,db=a1-soft(A,s*8),b1-soft(B,s*8)
        want=np.where((np.abs(da)>np.abs(db))|(da*db<0)&(np.abs(da)>8),da,db)   # only ever stronger
        g=np.clip((b1+want-db)/np.maximum(b1,4),.5,1.6);gain=np.clip(gain*g[:,None],.35,2)
    Image.fromarray((n*gain[...,None]+.5).clip(0,255).astype(np.uint8)).save(D/k/'new.png');print(k,'gain %.2f..%.2f'%(gain.min(),gain.max()))
if __name__=='__main__':
    for k in sys.argv[1:] or ROWS+AREA:
        c=cpu();tone(k);c.close()
