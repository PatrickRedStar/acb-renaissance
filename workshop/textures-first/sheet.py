"""lit/*.jpg -> old_new.jpg: 16 maps, old above new under one light."""
from PIL import Image,ImageDraw
import re
ks=re.findall(r'^(?:LIST=.)?([0-9a-f]{8}) \S+ --',open('build.sh').read(),re.M);assert len(ks)==16
S=Image.new('RGB',(8*400,2*820));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    x,y=i%8*400,i//8*820;S.paste(Image.open(f'lit/{k}.jpg').resize((396,800),3),(x,y+16));d.text((x+4,y+2),k+'  old / new',fill='white')
S.save('old_new.jpg',quality=92)
