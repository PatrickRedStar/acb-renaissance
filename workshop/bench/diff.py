"""diff.py A B OUT: A over B over their amplified difference, and the 8 cells of 160 px that differ most."""
import sys,numpy as np
from PIL import Image
a,b=[Image.open(f'results/rome-{t}.ppm') for t in sys.argv[1:3]]; A,B=[np.asarray(x).astype(int) for x in (a,b)]; d=abs(A-B).max(2); h,w=d.shape; n=160
print('px >12:',(d>12).sum(),'mean',A.mean().round(2),B.mean().round(2)); g=(d[:h//n*n,:w//n*n]>12).reshape(h//n,n,w//n,n).sum((1,3)); o=np.argsort(-g.ravel())[:8]; print([(int(i%(w//n))*n,int(i//(w//n))*n,int(g.ravel()[i])) for i in o])
c=Image.new('RGB',(w,h*3)); c.paste(a,(0,0)); c.paste(b,(0,h)); c.paste(Image.fromarray(np.clip(d*4,0,255).astype('uint8')),(0,2*h)); c.resize((w//2,h*3//2)).save(sys.argv[3])
