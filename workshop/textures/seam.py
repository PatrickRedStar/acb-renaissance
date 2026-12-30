"""seam.py FILE...  step across the tile border against ordinary neighbouring rows, old and new (1.0 = no seam)"""
import sys;sys.dont_write_bytecode=True
from review import *
def seam(a):
    a=a[...,:3].astype(float);r=[]
    for x in (a,a.transpose(1,0,2)):
        s=lambda p,q:np.abs(R.np.convolve((p-q).mean(1),np.ones(9)/9,'same')).mean();r.append(s(x[0],x[-1])/np.median([s(x[i],x[i+1]) for i in range(40,len(x)-41,37)]))
    return r
if __name__=='__main__':
    for p in map(Path,sys.argv[1:]):print(p.stem,'top-bottom %.1f left-right %.1f'%tuple(seam(R.read(G/p.name)[0])),'> %.1f %.1f'%tuple(seam(R.read(p)[0])))
