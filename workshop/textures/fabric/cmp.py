"""cmp.py OUT KEY...: old map | new map at one size, for the eye check."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
ks=sys.argv[2:];S=Image.new('RGB',(1640,len(ks)*820))
for i,k in enumerate(ks):
    for j,p in enumerate((G,D/'maps')):
        a=R.read(p/(k+'.tex'))[0];S.paste(Image.fromarray(np.where(a[...,3:]>=96,a[...,:3],np.uint8([70,100,150]))).resize((816,816),3),(j*820,i*820))
S.save(sys.argv[1])
