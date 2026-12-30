"""Bold trial. bold.py masters|tiles|paint DIR...
masters: KEY/m/old.png + prompt.txt, the whole map as one bold painting.
tiles:   KEY/t{0..3}/: 1254 px windows of the 2048 canvas at 1:1 (step 1024, wrapping), each repainted at full pixel scale."""
import sys,subprocess;from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
B=Path(__file__).resolve().parent;sys.path[:0]=[str(B.parent)]
from core import *
from prompts import *
CUR=T/'build10/maps';N=2048;P=1254;ks=list(TEXT)
def canvas(k):
    """master as a seamless 2048 canvas"""
    a=np.asarray(Image.open(B/k/'m/new.png').convert('RGB').resize((N,N),3)).astype(float);return seamless(a).clip(0,255)
def strip(k,d='m'):
    a=np.asarray(Image.open(B/k/d/'new.png').convert('RGB').resize((1024,1024),3)).astype(float);return np.concatenate([a[:512],a[512:]],1)
def masters():
    for k in ks:
        d=B/k/'m';d.mkdir(parents=True,exist_ok=True);a=R.read(CUR/f'{k}.tex')[0][...,:3]
        if a.shape[1]==4*a.shape[0]:a=np.concatenate([a[:,:N//2],a[:,N//2:]])     # strip: two rows of half the length, unsqueezed
        Image.fromarray(a).resize((P,P),3).save(d/'old.png');(d/'prompt.txt').write_text((ROWS if k==STRIP else MASTER)+TEXT[k]+'\n')
def tiles(which):
    for k in which:
        if k==STRIP:     # already painted at full scale; one more picture, shifted by half a row, heals the four row ends
            a=np.roll(strip(k),-512,1);d=B/k/'t0';d.mkdir(exist_ok=True);Image.fromarray(np.concatenate([a[:,:1024],a[:,1024:]]).astype(np.uint8)).resize((P,P),3).save(d/'old.png')
            (d/'prompt.txt').write_text(ROWS+"In the exact middle of each strip there is a vertical line where the picture jumps: join both sides there without a visible seam. Everything else stays exactly as it is, colours too. "+TEXT[k]+'\n');continue
        c=canvas(k)
        for i in range(4):
            y,x=i//2*1024-115,i%2*1024-115;d=B/k/f't{i}';d.mkdir(exist_ok=True)
            Image.fromarray(np.take(np.take(c,range(y,y+P),0,mode='wrap'),range(x,x+P),1,mode='wrap').astype(np.uint8)).save(d/'old.png');(d/'prompt.txt').write_text(TILEP+TEXT[k]+'\n')
def paint(ds):
    with ThreadPoolExecutor(16) as e:list(e.map(lambda d:subprocess.run([str(F/'run1.sh'),str(B/d)]),ds))
F=B.parent
if __name__=='__main__':{'masters':lambda a:masters(),'tiles':tiles,'paint':paint}[sys.argv[1]](sys.argv[2:])
