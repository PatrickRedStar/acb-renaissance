"""cmp.py X Y РАЗМЕР ЯРКОСТЬ кадр кадр ... : один и тот же кусок кадров рядом, в shots/sus.jpg"""
import sys; from PIL import Image,ImageEnhance
x,y,s=map(int,sys.argv[1:4]); f=float(sys.argv[4]); n=sys.argv[5:]; w=min(1200,2400//len(n)); o=Image.new('RGB',((w+4)*len(n),w))
for i,k in enumerate(n): o.paste(ImageEnhance.Brightness(Image.open(f'shots/{k}').convert('RGB').crop((x,y,x+s,y+s))).enhance(f).resize((w,w),Image.LANCZOS),(i*(w+4),0))
o.save('shots/sus.jpg',quality=91)
