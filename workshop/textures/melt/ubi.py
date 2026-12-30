"""ubi.py KEY...: оригиналы Ubisoft -> src/u_KEY.npy (RGBA, самый большой вариант). Каждый forge читается один раз."""
import sys;from lib import *;sys.path[:0]=[str(T/'textures/worms')];import orig
need=[k for k in sys.argv[1:] if k in N and not (D/'src'/f'u_{k}.npy').exists()]
for f in sorted({N[k][7] for k in need}):
    ks=[k for k in need if N[k][7]==f]
    for (k,_),v in sorted(orig.orig(ks,f).items(),key=lambda q:q[1][1]):np.save(D/'src'/f'u_{k}.npy',v[5]);print(k,nm(k),f,v[1:4],flush=True)
