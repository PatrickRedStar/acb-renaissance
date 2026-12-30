"""ledge.py: per map old/new: fine contrast, and at the strongest old ledge lines (light edge over dark shadow) the light-dark step."""
import sys;sys.dont_write_bytecode=True
sys.path[:0]=[str(__import__('pathlib').Path(__file__).resolve().parents[1])]
from core import *
def lum(p,k):
    a=R.read(p/(k+'.tex'))[0].astype(float);return a[...,:3]@[.3,.59,.11],a[...,3]>=96
for k in spec:
    (o,v),(n,_)=lum(G,k),lum(D/'maps',k)
    if spec[k]['hole'] is None:v[:]=1
    f=lambda l:(l-R.blur(l,8))[v].std()
    s=max(2,o.shape[0]//256)
    def step(l):r=(l*v).sum(1)/np.maximum(v.sum(1),1);r=np.convolve(r,np.ones(s)/s,'same');return r-np.roll(r,-s)
    a,b=step(o),step(n);a[:s*2]=a[-s*2:]=0;ys=[];t=a.copy()
    for _ in range(8):
        y=int(t.argmax())
        if t[y]<8:break
        ys.append(y);t[max(0,y-3*s):y+3*s]=0
    print(k,'fine %.1f->%.1f'%(f(o),f(n)),'ledges y:old->new',*['%d:%.0f->%.0f'%(y,a[y],b[max(0,y-s):y+s+1].max()) for y in ys])
