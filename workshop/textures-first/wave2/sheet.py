"""old_new.jpg: every map lit, old above new, holes in blue. tile3x3.jpg: tiling maps repeated 3x3 (colour only), old above new."""
import sys;sys.dont_write_bytecode=True
from build import *
from PIL import ImageDraw
def cut(im,p,k):
    a,_=R.read(p/(k+'.tex'));al=Image.fromarray(a[:900,:900,3]).resize(im.size) if M[k][5] in(0,255) else None
    return Image.composite(im,Image.new('RGB',im.size,(70,100,150)),al.point(lambda v:255 if v>=96 else 0)) if al else im
ks=list(M);S=Image.new('RGB',(9*400,2*820));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    l=Image.open(D/'lit'/(k+'.jpg'));x,y=i%9*400,i//9*820;d.text((x+4,y+2),k+'  old / new',fill='white')
    for j,p in enumerate((G,D/'maps')):S.paste(cut(l.crop((0,j*910,900,j*910+900)),p,k).resize((396,396),3),(x,y+16+j*400))
S.save(D/'old_new.jpg',quality=92)
W1='a81d52d0 019539dd 8cf6cf8c 41d2a220 25beef0d 0b0e13b5 a678e728 7fca880d fc1f7b74 f0359df5'.split()
ts='4bb8b548 a144a1e6 e67402af 3d955f02 2664fb97 7e5df3fd'.split()+W1
S=Image.new('RGB',(8*606,2*1230));d=ImageDraw.Draw(S)
for i,k in enumerate(ts):
    x,y=i%8*606,i//8*1230;d.text((x+4,y+2),k+'  3x3, old / new',fill='white')
    for j,p in enumerate((G,(D if k in M else D.parent)/'maps')):
        a,_=R.read(p/(k+'.tex'));t=Image.fromarray(a[...,:3])
        if k=='2664fb97':t=Image.composite(t,Image.new('RGB',t.size,(70,100,150)),Image.fromarray(a[...,3]))
        t=t.resize((200,200),3)
        for n in range(9):S.paste(t,(x+n%3*200,y+16+j*604+n//3*200))
S.save(D/'tile3x3.jpg',quality=92)
