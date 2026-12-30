"""sheet.py OUT KEY...: game | current | bold, the same 640 px crop at 1:1, and below the whole tile"""
import sys;from bold import *;from PIL import ImageDraw
o,*ks=sys.argv[1:];z=640;S=Image.new('RGB',(3*z+20,len(ks)*(2*z+50)));d=ImageDraw.Draw(S)
for r,k in enumerate(ks):
    for j,(n,p) in enumerate((('game',G),('current, build10',CUR),('BOLD',B/'maps'))):
        a=R.read(p/f'{k}.tex')[0][...,:3];h,w=a.shape[:2];y,x=(0,300) if h<z else (int(.30*h),int(.30*w));t=a[y:y+z,x:x+z];X=j*(z+10);Y=r*(2*z+50)
        d.text((X+4,Y+3),f'{k} {n}, 1:1 pixels',fill='white');S.paste(Image.fromarray(t),(X,Y+20));d.text((X+4,Y+z+24),'the whole map, scaled down',fill='white');im=Image.fromarray(a);im.thumbnail((z,z),3);S.paste(im,(X,Y+z+40))
S.save(o,quality=93)
