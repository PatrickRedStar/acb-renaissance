import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D))
from scan import *
from PIL import ImageDraw
ks=sys.argv[2:];S=Image.new('RGB',(3*644,-(-len(ks)//3)*340));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    x,y=i%3*644,i//3*340
    for j,p in enumerate((D/'src'/f'{k}.tex',F/'accepted2/maps'/f'{k}.tex')):
        a=R.read(p)[0];h,w=a.shape[:2];t=a[h//3:h//3+160,w//3:w//3+160,:3];S.paste(Image.fromarray(t).resize((320,320),0),(x+j*321,y+18))
    d.text((x+3,y+3),k+' '+name[k][:-11]+'  before | after, 2:1',fill='white')
S.save(sys.argv[1],quality=92)
