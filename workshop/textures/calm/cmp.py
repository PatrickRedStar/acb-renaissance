"""cmp.py OUT KEY...: game | build11 | now: a 1:1 crop above the whole map"""
import sys;from audit import *;from PIL import ImageDraw
o,*ks=sys.argv[1:];z=210;n=3;S=Image.new('RGB',(n*(3*z+8),-(-len(ks)//n)*(2*z+18)));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    X,Y=i%n*(3*z+8),i//n*(2*z+18);d.text((X,Y+3),k+' '+name[k][:-11]+'  game | build11 | now',fill='white')
    for j,p in enumerate((G,T/'build11/maps',F/'accepted2/maps')):
        a=R.read(p/f'{k}.tex')[0];h,w=a.shape[:2];c=a[...,:3].copy();v=mask(k,R.read(G/f'{k}.tex')[0]);c[~v]=(70,100,150);y,x=min(h//3,h-z) if h>z else 0,min(w//3,w-z) if w>z else 0
        S.paste(Image.fromarray(c[y:y+z,x:x+z]),(X+j*z,Y+16));S.paste(Image.fromarray(c).resize((z-2,z-2),3),(X+j*z,Y+17+z))
S.save(o,quality=92)
