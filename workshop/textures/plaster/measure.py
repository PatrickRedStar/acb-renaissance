"""Repeat numbers, game map > new map, with wave3/repeat.py."""
import sys;sys.path[:0]=['..','../../textures-first/wave3']
from core import *
import repeat as Q
for k in sys.argv[1:]:
    p,q=(Q.stat(R.read(d/(k+'.tex'))[0][...,:3]) for d in (G,D/'maps'))
    print(k,' '.join('%.1f>%.1f%s'%(x,y,'!' if y>x*1.02+.05 else '') for x,y in zip(p,q)))
