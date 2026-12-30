"""Tiles of real frames with leaf green beside petal colour, as the flower boxes of build 13 had them."""
import glob,os,numpy as np
from PIL import Image
R=[]
for f in sorted(glob.glob('../live/watch/frames/*.jpg')):
    if os.path.basename(f)<'2055': continue
    im=Image.open(f).convert('RGB'); q=np.asarray(im,'f4')/255; q=q[:q.shape[0]//80*80,:q.shape[1]//80*80]
    r,g,b=q[...,0],q[...,1],q[...,2]
    leaf=(g>r*1.12)&(g>b*1.8)&(g>.25); pet=(r>.4)&(r>g*1.5)&(b>g*.75)&(b<g*1.3)
    t=lambda m:m.reshape(m.shape[0]//80,80,-1,80).sum((1,3))
    L,P=t(leaf),t(pet); s=np.minimum(L,P*4)*(L>150)*(P>20)
    y,x=np.unravel_index(s.argmax(),s.shape)
    if s[y,x]: R.append((int(s[y,x]),os.path.basename(f),x*80,y*80,im))
R.sort(key=lambda a:-a[0]); print(len(R),[(a[0],a[1],a[2],a[3]) for a in R[:20]])
S=Image.new('RGB',(1600,1280))
for i,(s,f,x,y,im) in enumerate(R[:20]): S.paste(im.crop((x-160,y-120,x+240,y+200)).resize((320,320*320//400)),(i%5*320,i//5*320))
S.save('run/boxes.png')
