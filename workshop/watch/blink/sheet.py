"""sheet.py CLIP FIRST COUNT OUT.jpg: consecutive frames, three in a row, full clip size"""
import sys,numpy as np; from PIL import Image; from aba import load
f=load(sys.argv[1]); a,n=int(sys.argv[2]),int(sys.argv[3]); f=f[a:a+n]; r=(len(f)+2)//3
o=np.zeros((r*360,1920,3),np.uint8)
for i,x in enumerate(f): o[i//3*360:i//3*360+360,i%3*640:i%3*640+640]=x
Image.fromarray(o).save(sys.argv[4],quality=88)
