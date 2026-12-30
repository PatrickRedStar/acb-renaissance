# usage: sheet.py out.jpg f1 f2 ... (3 columns, 853x480 cells) | sheet.py --crop out.jpg frame x0 y0 x1 y1 [scale]
import sys
from PIL import Image, ImageDraw
if sys.argv[1] == '--crop':
    out, f, x0, y0, x1, y1 = sys.argv[2], sys.argv[3], *map(int, sys.argv[4:8])
    im = Image.open(f).crop((x0, y0, x1, y1))
    if len(sys.argv) > 8:
        s = float(sys.argv[8]); im = im.resize((int(im.width*s), int(im.height*s)), Image.LANCZOS)
    im.save(out, quality=90)
else:
    out, fs = sys.argv[1], sys.argv[2:]
    cols = 3 if len(fs) > 4 else 2
    rows = -(-len(fs)//cols)
    W, H = (853, 480) if cols == 3 else (1280, 720)
    sh = Image.new('RGB', (cols*W, rows*H))
    d = ImageDraw.Draw(sh)
    for i, f in enumerate(fs):
        im = Image.open(f).convert('RGB').resize((W, H), Image.LANCZOS)
        x, y = (i % cols)*W, (i//cols)*H
        sh.paste(im, (x, y))
        d.text((x+W//2-30, y+4), f.split('/')[-1][:6], fill=(255, 255, 0))
    sh.save(out, quality=85)
