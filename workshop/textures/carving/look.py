"""look.py [KEY...]: old_new.jpg (whole lit map, old | new, holes blue), tile3x3.jpg, seam.jpg (left-right joint in the middle, old above new)."""
import sys;sys.dont_write_bytecode=True
sys.path[:0]=[str(__import__('pathlib').Path(__file__).resolve().parents[1])]
from core import *
from PIL import ImageDraw
ns={};exec((T/'lit.py').read_text().split("P=[a.split")[0],ns)
ks=[k for k in (sys.argv[1:] or spec) if (D/'maps'/(k+'.tex')).exists()]
def full(d,k):
    n=spec[k]['normal'] or 'flat_'+k;a,_=R.read(G/(k+'.tex'));h,w=a.shape[:2];p=d
    for f in (n,'w_'+k):
        if not (D/d/(f+'.tex')).exists():p='tmp_'+d;(D/p).mkdir(exist_ok=True);[shutil.copyfile((D/d/(x+'.tex')) if (D/d/(x+'.tex')).exists() else D/'old'/(x+'.tex'),D/p/(x+'.tex')) for x in (k,n,'w_'+k)]
    i=ns['lit'](p,k,n,max(w,h));i=i.resize((w,h),3) if w<h else i.crop((0,0,w,h))   # lit() stretches tall maps to a square
    if spec[k]['hole'] is not None:i=Image.composite(i,Image.new('RGB',i.size,(70,100,150)),Image.fromarray(((a[...,3]>=96)*255).astype(np.uint8)))
    return i.resize((round(w*1000/h),1000),3) if h>=w else i.resize((1000,round(h*1000/w)),3)
ims=[(k,full('old',k),full('maps',k)) for k in ks]
rows=[ims[i:i+4] for i in range(0,len(ims),4)];S=Image.new('RGB',(max(sum(2*a.width+16 for _,a,_ in r) for r in rows),1020*len(rows)));d=ImageDraw.Draw(S)
for j,r in enumerate(rows):
    x=0
    for k,a,b in r:d.text((x+4,j*1020+2),k+'  old | new',fill='white');S.paste(a,(x,j*1020+16));S.paste(b,(x+a.width+4,j*1020+16));x+=2*a.width+16
S.save('old_new.jpg',quality=92)
ts=[k for k in ks if spec[k]['hole'] is None];S=Image.new('RGB',(len(ts)*406,1650));Z=Image.new('RGB',(len(ts)*406,1650));d=ImageDraw.Draw(S);e=ImageDraw.Draw(Z)
for i,k in enumerate(ts):
    for q in d,e:q.text((i*406+4,2),k+'  old / new',fill='white')
    for j,p in enumerate((G,D/'maps')):
        a=R.read(p/(k+'.tex'))[0][...,:3];h,w=a.shape[:2];tw,th=133,min(266,133*h//w);t=Image.fromarray(a).resize((tw,th),3)
        for n in range(9):S.paste(t,(i*406+n%3*tw,16+j*816+n//3*th))
        Z.paste(Image.fromarray(np.roll(a,w//2,1)[:, w//4:3*w//4]).resize((400,800),3),(i*406,16+j*816))
S.save('tile3x3.jpg',quality=92);Z.save('seam.jpg',quality=92)
for t in 'tmp_old','tmp_maps':shutil.rmtree(D/t,ignore_errors=True)
