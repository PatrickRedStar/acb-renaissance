"""grain.py A B...: mean brightness of rome-A.ppm, and unevenness of B against A in tiles that are flat and sunlit in the first picture:
fine = grain (pixel minus 5x5 mean), blotch = 5x5 mean minus 41x41 mean, both in grey levels (median over the tiles)."""
import sys,numpy as np
from PIL import Image
def L(t): return np.asarray(Image.open(f'results/rome-{t}.ppm').convert('L')).astype(np.float32)
def box(a,n):
    p=np.pad(a,n//2+1,'edge')[:-1,:-1].cumsum(0).cumsum(1); return (p[n:,n:]-p[:-n,n:]-p[n:,:-n]+p[:-n,:-n])[:a.shape[0],:a.shape[1]]/n/n
def tiles(a,n=48): h,w=a.shape[0]//n*n,a.shape[1]//n*n; return a[:h,:w].reshape(h//n,n,w//n,n).swapaxes(1,2).reshape(-1,n*n)
def parts(a): m=box(a,5); return tiles(a-m).std(1),tiles(m-box(a,41)).std(1)
a=L(sys.argv[1]); f,b=parts(a); m=tiles(a).mean(1); c=np.asarray(Image.open(f'results/rome-{sys.argv[1]}.ppm')).astype(np.float32); warm=tiles(c[...,0]).mean(1)-tiles(c[...,2]).mean(1)>20
ok=(m>135)&warm; ok&=b<np.percentile(b[ok],40)      # warm: not the sky
for t in sys.argv[1:]:
    x=L(t); f,b=parts(x); print(f'{t:26} mean {x.mean():6.2f}  sunlit flat tiles {ok.sum()}: grain {np.median(f[ok]):.2f} blotch {np.median(b[ok]):.2f} worst blotch {np.percentile(b[ok],95):.2f}')
if __name__=='__main__': assert abs(box(np.ones((9,9),np.float32),3)[4,4]-1)<1e-4
