"""tile3x3.jpg: game map, before calming, after; repeated 3x3."""
from repeat import *
from PIL import Image,ImageDraw
ks='e67402af 0b0e13b5 4bb8b548 019539dd'.split();S=Image.new('RGB',(4*726,3*740));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    w=D.parent/'wave2/maps'/(k+'.tex');w=w if w.exists() else D.parent/'maps'/(k+'.tex')
    for j,(p,t) in enumerate(((G/(k+'.tex'),'game'),(w,'before'),(D/'maps'/(k+'.tex'),'after'))):
        a=Image.fromarray(R.read(p)[0][...,:3]).resize((240,240),3);d.text((i*726+4,j*740+2),k+' 3x3 '+t,fill='white')
        for n in range(9):S.paste(a,(i*726+n%3*240,j*740+16+n//3*240))
S.save(D/'tile3x3.jpg',quality=92)
