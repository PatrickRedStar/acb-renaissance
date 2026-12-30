"""pair.py ВЫХОД ПОДПИСЬ1 ФАЙЛ1 ПОДПИСЬ2 ФАЙЛ2 [x0 y0 x1 y1]: до/после одной точки, друг под другом"""
import sys; from PIL import Image, ImageDraw, ImageFont
o,a,fa,b,fb,*c=sys.argv[1:]; F=ImageFont.truetype('/usr/share/fonts/TTF/DejaVuSans-Bold.ttf',40) if __import__('os').path.exists('/usr/share/fonts/TTF/DejaVuSans-Bold.ttf') else ImageFont.load_default(40)
I=[Image.open(f).convert('RGB') for f in (fa,fb)]
if c: I=[i.crop(tuple(map(int,c))) for i in I]
w,h=I[0].size; s=1920/w; I=[i.resize((1920,int(h*s)),Image.LANCZOS) for i in I]; h=I[0].size[1]
r=Image.new('RGB',(1920,2*h+8)); r.paste(I[0],(0,0)); r.paste(I[1],(0,h+8)); d=ImageDraw.Draw(r)
for y,t in ((h-70,a),(2*h-62,b)): d.rectangle((16,y,40+d.textlength(t,font=F)+16,y+56),fill=(0,0,0)); d.text((40,y+4),t,font=F,fill='white')
r.save(o,quality=90)
