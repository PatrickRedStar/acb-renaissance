"""look.py OUT KEY...  per key: old and new whole map, then the same 1:1 crop of both; prints correlation of brightness edges."""
import sys;sys.path.insert(0,'..')
from core import *
for k in sys.argv[2:]:
    a,b=[R.read(p/(k+'.tex'))[0] for p in (G,D/'maps')];P=Image.new('RGB',(1840,1840))
    for i,t in enumerate((a,b)):
        t=t[...,:3];h,w=t.shape[:2];P.paste(Image.fromarray(t).resize((915,915),3),(i*925,0));y,x=int(h*.62),int(w*.2);y=min(y,h-min(h,915))
        c=Image.fromarray(t[y:y+915,x:x+915]);P.paste(c,(i*925,925))
    P.save(f'{sys.argv[1]}/{k}.jpg',quality=90)
