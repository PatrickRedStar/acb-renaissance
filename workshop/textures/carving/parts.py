"""parts.py prep|paint|join [KEY...]: tall sheets are painted in pieces cut at moulding lines, then joined to KEY/new.png."""
import sys;sys.dont_write_bytecode=True
sys.path[:0]=[str(__import__('pathlib').Path(__file__).resolve().parents[1])]
import subprocess
from concurrent.futures import ThreadPoolExecutor
from PIL import ImageFilter
from core import *
from fan import ATLAS,HOLE
# taken back from the original (x0,y0,x1,y1): birds, inscriptions, the flat green field, the empty black square
KEEP={'0bc48afc':[(.045,.683,.325,.868),(.68,.683,.96,.868)],
      '0082c347':[(0,0,1,.151)],'5c644cd5':[(.555,.767,.675,.844)]}
TEXT={'9ab3f72a':(.226,.278),'eba3910d':(.622,.72)}
def old(k):return R.read(G/(k+'.tex'))[0]
def cuts(k,a):
    h=a.shape[0];l=a[...,:3].mean((1,2));d=np.abs(np.diff(l,append=l[-1]));r=[0]
    for c in spec[k]['cuts']:
        y=int(c*h);n=int(.006*h);r.append(y-n+int(d[y-n:y+n].argmax())+1)
    return r+[h]
def dirs(k):
    n=len(spec[k]['texts']);return [D/k/str(i) if n>1 else D/k for i in range(n)]
def prep(k):
    a=old(k);c=a[...,:3].copy();hole=spec[k]['hole'];y=cuts(k,a)
    if hole is not None:c[a[...,3]<96]=hole
    for i,d in enumerate(dirs(k)):
        d.mkdir(parents=True,exist_ok=True);Image.fromarray(c[y[i]:y[i+1]]).resize((1536,1536),3).save(d/'old.png')
        (d/'prompt.txt').write_text(ATLAS+spec[k]['texts'][i]+(HOLE.format('black') if hole==0 else '')+'\n')
    print(k,y)
def join(k):
    a=old(k)[...,:3].astype(float);h,w=a.shape[:2];y=cuts(k,a);ds=dirs(k)
    if len(ds)==1:
        if k not in KEEP and k not in TEXT:return
        raw=D/k/'raw.png'
        if not raw.exists():shutil.copyfile(D/k/'new.png',raw)
        ps=[raw]
    else:ps=[d/'new.png' for d in ds]
    o=np.zeros_like(a)
    for i,p in enumerate(ps):
        q=np.asarray(Image.open(p).convert('RGB').resize((w,y[i+1]-y[i]),3)).astype(float);o[y[i]:y[i+1]]=q*(a[y[i]:y[i+1]].mean()/q.mean())
    if k in TEXT:   # the old letters as dark cuts in the new marble
        y0,y1=(int(v*h) for v in TEXT[k]);l=a[y0:y1].mean(2);b=np.asarray(Image.fromarray(l.astype(np.uint8)).filter(ImageFilter.MedianFilter(41))).astype(float)
        o[y0:y1]*=np.clip(l/b+.06,.35,1)[...,None]
    for x0,y0,x1,y1 in KEEP.get(k,[]):
        m=np.zeros((h,w));m[int(y0*h):int(y1*h),int(x0*w):int(x1*w)]=1
        if (x0,x1)!=(0,1):m=np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(4)))/255
        o=o*(1-m[...,None])+a*m[...,None]
    Image.fromarray((o+.5).clip(0,255).astype(np.uint8)).save(D/k/'new.png');print(k,'joined')
c,ks=sys.argv[1],sys.argv[2:] or list(spec)
if c=='paint':
    ds=[d for k in ks for d in dirs(k)]
    with ThreadPoolExecutor(24) as e:list(e.map(lambda d:subprocess.run([str(T/'textures/run1.sh'),str(d)]),ds))
else:
    for k in ks:{'prep':prep,'join':join}[c](k)
