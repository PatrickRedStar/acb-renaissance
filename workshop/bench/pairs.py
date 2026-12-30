"""pairs.py A B...: how each frame B differs from A, and the mean colour of the sunny patch."""
import sys,numpy as np
from PIL import Image
L=lambda t:np.asarray(Image.open(f'results/rome-{t}.ppm')).astype(int)
a=L(sys.argv[1]); box=np.s_[790:870,1150:1400]; print(sys.argv[1],'patch',a[box].mean((0,1)).round())
for t in sys.argv[2:]:
    b=L(t); d=abs(a-b).max(2); w=np.argwhere(d>12); print(t,'patch',b[box].mean((0,1)).round(),'changed',int((d>0).sum()),'over 12:',len(w),'box',(w.min(0)[::-1].tolist(),w.max(0)[::-1].tolist()) if len(w) else '')
