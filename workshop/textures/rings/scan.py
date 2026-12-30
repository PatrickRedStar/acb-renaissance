"""Painted curls and small rings in stone, paving, brick, plaster, roof and earth colours: thin bright lines, ours against the game's map. The eye decides, this only sorts. -> scan.tsv: key, name, ours, game"""
import sys,re;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path[:0]=[str(D.parent),str(D.parent/'twins')]
from review import *
from twins import name
from PIL import ImageFilter
from concurrent.futures import ProcessPoolExecutor
W=np.array([.3,.59,.11]);YES=re.compile('Stone|Brick|Wall|Rock|Stuc|Plaster|Paving|Floor|Ground|Road|Step|Tile|Marble|Dirt|Coli|Arch|Roof|Moss|Cement|Rubble|Sand|Bricks|Pave|Trim|Dry|Debris',re.I);NO=re.compile('MetalRoof|Wood|Metal|Atlas_|Alpha|Fabric|VEG|Door')
def lines(c):
    """strength of thin bright lines and dots (what a 7 px median drops, bright side), in the calmer half of the map"""
    u=max(c.shape)/2048;l=c@W;t=l-np.asarray(Image.fromarray(l.clip(0,255).astype(np.uint8)).filter(ImageFilter.MedianFilter(2*round(3.5*u)+1))).astype(float)
    t=t.clip(0)**2;e=R.blur(t,20*u);return round(float(np.sqrt(np.percentile(e,40))),2)
def best(k):return next((d/f'{k}.tex' for d in(F/'accepted2/maps',F/'accepted/maps') if (d/f'{k}.tex').exists()),None)
def one(k):
    try:return k,lines(R.read(best(k))[0][...,:3].astype(float)),lines(R.read(G/f'{k}.tex')[0][...,:3].astype(float))
    except Exception as e:return k,repr(e),None
if __name__=='__main__':
    ks=sys.argv[1:] or sorted({p.stem for d in('accepted','accepted2') for p in(F/d/'maps').glob('*.tex') if name.get(p.stem,'').endswith('DiffuseMap') and YES.search(name[p.stem]) and not NO.search(name[p.stem])})
    with ProcessPoolExecutor(2) as e:r=list(e.map(one,ks))
    with (D/'scan.tsv').open('w') as f:
        for k,a,b in r:f.write(f'{k}\t{name[k]}\t{a}\t{b}\n')
    print(len(r))
