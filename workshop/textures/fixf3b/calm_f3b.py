"""f3b755f5 (first wave plaster): the two brick holes and the crowded cracks showed in every tile. Fill the holes with plaster
from elsewhere in the painting, level the local contrast, rebuild colour, normal and height with the first-wave recipe."""
import sys,os
for v in('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ[v]='2'
sys.dont_write_bytecode=True
from pathlib import Path
D=Path(__file__).resolve().parent;T=D.parents[1];sys.path[:0]=[str(T.parent/'tools/redraw'),str(T/'textures-first/wave3')]
import redraw as R,numpy as np
from PIL import Image
from repeat import stat,G
P=dict(depth=float(os.environ.get('DEPTH',12)),tone=.81,layout=.3)
src=T/'square/f3b755f5/new.png'
if 'same' in sys.argv:
    R.make(src,D/'old','f3b755f5','a0e48ae6',D/'same',T/'pack',**P)
    for k in('f3b755f5','a0e48ae6','w_f3b755f5'):print(k,(D/'same'/(k+'.tex')).read_bytes()==(T/'maps'/(k+'.tex')).read_bytes())
    sys.exit()
c=np.asarray(Image.open(src).convert('RGB')).astype(float);h,w=c.shape[:2];yy,xx=np.mgrid[:h,:w]
B=lambda a,s:np.stack([R.blur(a[...,i],s) for i in range(a.shape[2])],2)
# x, y, radius of a hole, and x, y of the donor plaster, in shares of the side
for x,y,rx,ry,u,v in((.683,.345,.062,.062,.70,.83),(.292,.624,.040,.030,.30,.86)):
    m=1-np.clip((np.hypot((xx/w-x)/rx,(yy/h-y)/ry)-.75)/.5,0,1);m=(m*m*(3-2*m))[...,None]
    d=np.roll(c,(round((y-v)*h),round((x-u)*w)),(0,1));low=B(c,w/25);dl=B(d,w/25)
    keep=(1-m)+1e-3;base=B(c*keep,w/25)/B(np.repeat(keep,3,2),w/25)   # tone around the hole, without the brick
    c=c*(1-m)+(base+d-dl)*m
low=B(c,w/60);det=c-low;e=np.sqrt(R.blur((det**2).mean(2),w/40));goal=np.median(e);g=np.minimum(1,(goal*1.05/e))[...,None]
L2=B(c,w/8);c=L2+(low-L2)*.6+det*g
Image.fromarray(np.clip(c,0,255).astype(np.uint8)).save(D/'new.png')
print(R.make(D/'new.png',D/'old','f3b755f5','a0e48ae6',D/'maps',T/'pack',**P))
ps=(G/'f3b755f5.tex',T/'maps/f3b755f5.tex',D/'maps/f3b755f5.tex');S=Image.new('RGB',(2400,1500))
for j,p in enumerate(ps):
    a,_=R.read(p);print(np.round(stat(a[...,:3]),1),a[...,:3].mean((0,1)).round(1),p.read_bytes()[:20]==ps[0].read_bytes()[:20]);t=Image.fromarray(a[...,:3]).resize((266,266),3)
    for x in range(3):
        for y in range(3):S.paste(t,(j*800+x*266,y*266))
    S.paste(Image.fromarray(a[400:1100,900:1700,:3]),(j*800,800))
S.save(D/'sheet.jpg',quality=90)
