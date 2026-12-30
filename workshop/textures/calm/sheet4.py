"""sheet4.py OUT KEY...: game | build11 | bold | calm, one 480 px crop at 1:1, below the whole map"""
import sys;from audit import *;from PIL import ImageDraw
o,*ks=sys.argv[1:];z=480;S=Image.new('RGB',(4*(z+8),len(ks)*(2*z+44)));d=ImageDraw.Draw(S)
for r,k in enumerate(ks):
    for j,(n,p) in enumerate((('game',G),('build11',T/'build11/maps'),('bold',F/'bold/maps'),('CALM',C/'maps'))):
        a=R.read(p/f'{k}.tex')[0][...,:3];h,w=a.shape[:2];y,x=(0,300) if h<=512 else (int(.30*h),int(.30*w));X,Y=j*(z+8),r*(2*z+44)
        d.text((X+4,Y+3),f'{k} {n}, 1:1 pixels',fill='white');S.paste(Image.fromarray(a[y:y+z,x:x+z]),(X,Y+18));d.text((X+4,Y+z+22),'the whole map',fill='white');im=Image.fromarray(a);im.thumbnail((z,z),3);S.paste(im,(X,Y+z+36))
S.save(o,quality=93)
