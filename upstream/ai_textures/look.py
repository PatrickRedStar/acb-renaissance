"""look.py ПАПКА_ВЫХОДА кадр... — кадры игры на один лист по четыре, половинного размера, с подписью времени и долей пересвета. Без имён берёт последние четыре."""
import sys,os
from PIL import Image,ImageDraw
import numpy as np
os.nice(15); D=os.path.expanduser('~/.local/share/acb-build/кадры/'); a=sys.argv[2:] or sorted(f for f in os.listdir(D) if f.endswith('.jpg'))[-4:]; o=Image.new('RGB',(2560,1440*((len(a)+1)//2)//2)); d=ImageDraw.Draw(o)
for n,f in enumerate(a):
    i=Image.open(D+f).convert('RGB'); w=np.asarray(i)[230:1000]; x,y=1280*(n%2),720*(n//2); o.paste(i.resize((1280,720),3),(x,y)); d.rectangle((x+400,y,x+760,y+16),fill=(0,0,0)); d.text((x+404,y+2),'%s white %.2f%% max %.2f%% mean %.0f'%(f[5:11],(w.min(-1)>=250).mean()*100,(w.max(-1)>=250).mean()*100,w.mean()),fill=(255,255,0))
p=sys.argv[1]+'/look.jpg'; o.save(p,quality=88); print(p,a)
