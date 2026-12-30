"""fan.py build for 0ee03349, then 1 % brighter: walls must keep the game's distance to ledges and frames."""
import sys;sys.path.insert(0,'..')
from core import *
enc=R.encode;k='0ee03349'
def up(tool,path,mode,levels):
    if path.stem==k:levels=[np.concatenate([l[...,:3]*1.01,l[...,3:]],2) for l in levels]
    enc(tool,path,mode,levels)
R.encode=up;build(k)
