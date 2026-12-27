"""stageview.py ПАПКА ВЫХОД x y w h — вырезка кадра после каждого шага: кадр игры, + углы, + отражённый, + детали; снизу карты углов"""
import sys,numpy as np; sys.path.insert(0,'ai_textures')
from stages import *
from PIL import ImageDraw
d=pre(load(sys.argv[1])); x,y,w,h=map(int,sys.argv[3:7]); P=[('кадр игры',d['c']),('+ углы',apply(d,GIK=0,GIA=1)),('+ отражённый',d['g']),('+ детали',d['f']),('карта углов',np.repeat(1-np.clip(d['a'][...,:1],0,1),3,2))]
k=min(1,560/w); W2,H2=int(w*k),int(h*k); o=Image.new('RGB',(W2*4+12,H2*2+4),'white')
for i,(n,p) in enumerate(P):
    c=Image.fromarray((np.clip(p[y:y+h,x:x+w],0,1)*255).astype(np.uint8)).resize((W2,H2),3); ImageDraw.Draw(c).text((6,4),n.encode('ascii','ignore').decode() or str(i),fill=(255,255,0)); ImageDraw.Draw(c).text((6,H2-14),str(i),fill=(255,60,60)); o.paste(c,((i%4)*(W2+4),(i//4)*(H2+4)))
o.save(sys.argv[2],quality=93)
