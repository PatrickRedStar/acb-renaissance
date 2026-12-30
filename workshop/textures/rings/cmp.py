"""cmp.py OUT FOLDER KEY...: source | first cleaning | now, 1:1"""
import sys;from scan import *;from PIL import ImageDraw
o,f,*ks=sys.argv[1:];z=300;S=Image.new('RGB',(2*(3*z+10),-(-len(ks)//2)*(z+16)));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    X,Y=i%2*(3*z+10),i//2*(z+16);d.text((X,Y+2),k+' source | first | now',fill='white')
    for j,p in enumerate((D/'src',D/'v1',Path(f))):
        a=R.read(p/f'{k}.tex')[0];h,w=a.shape[:2];S.paste(Image.fromarray(a[h//3:h//3+z,w//3:w//3+z-2,:3]),(X+j*z,Y+16))
S.save(o)
