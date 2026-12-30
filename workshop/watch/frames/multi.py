# usage: multi.py out.jpg HHMMSS:x0,y0,x1,y1 ...  -> montage of full-res crops, 2 columns, each fitted into 1200x700; also saves each crop to crops/
import sys, os
from PIL import Image, ImageDraw
D = os.path.dirname(os.path.abspath(__file__))
out, specs = sys.argv[1], sys.argv[2:]
W, H = 1200, 700
cols = 2 if len(specs) > 1 else 1
sh = Image.new('RGB', (cols*W, -(-len(specs)//cols)*H), (40, 40, 40))
d = ImageDraw.Draw(sh)
for i, s in enumerate(specs):
    f, box = s.split(':'); box = tuple(map(int, box.split(',')))
    im = Image.open(f'{D}/frames/{f}.jpg').convert('RGB').crop(box)
    im.save(f'{D}/crops/{f}_{box[0]}_{box[1]}.jpg', quality=92)
    k = min(W/im.width, H/im.height)
    im = im.resize((int(im.width*k), int(im.height*k)), Image.LANCZOS)
    x, y = (i % cols)*W, (i//cols)*H
    sh.paste(im, (x, y)); d.text((x+5, y+5), s, fill=(255, 255, 0))
sh.save(out, quality=88)
