"""old_new.jpg: every whole atlas, old left, new right; details.jpg: ledges and windows at one texel per pixel, old above new."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True;sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
from PIL import ImageDraw
CROP={'f9ab42ef':(1310,0),'ebf92f10':(1480,2560),'202ac87c':(0,2800),'6cede788':(2020,1100),'95a7a2d8':(650,850),'61064932':(620,0)}
q=1200;rows=[];S=Image.new('RGB',(len(CROP)*704,1420));d=ImageDraw.Draw(S)
for i,(k,(x,y)) in enumerate(CROP.items()):
    p=[Image.fromarray(R.read(r/(k+'.tex'))[0][...,:3]) for r in (G,D/'maps')];h=q*p[0].height//p[0].width;r=Image.new('RGB',(2*q+4,h+18));ImageDraw.Draw(r).text((4,2),k+'  old | new',fill='white')
    for j,m in enumerate(p):r.paste(m.resize((q,h),3),(j*(q+4),16));S.paste(m.crop((x,y,x+700,y+700)),(i*704,16+j*704))
    d.text((i*704+4,2),k+'  old / new',fill='white');rows.append(r)
W=Image.new('RGB',(2*q+4,sum(r.height for r in rows)));y=0
for r in rows:W.paste(r,(0,y));y+=r.height
W.save('old_new.jpg',quality=90);S.save('details.jpg',quality=92)
