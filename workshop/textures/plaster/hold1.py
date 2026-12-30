import sys;sys.path.insert(0,'..')
from holds import *
for k in sys.argv[1:]:print(k,'relief %.1f > %.1f'%(L(G/(k+'.tex'))[1],L(F/'plaster/maps'/(k+'.tex'))[1]))
