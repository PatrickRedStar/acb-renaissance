"""sheet.py ИМЯ ОТ ДО [ШАГ] : контактный лист кадров прогулки 3 в ряд -> shots/sheet.jpg"""
import sys,os; from PIL import Image,ImageDraw
n,a,b=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); F=[i for i in range(a,b,int(sys.argv[4]) if len(sys.argv)>4 else 1) if os.path.exists(f'shots/{n}_{i:03d}.jpg')]
o=Image.new('RGB',(3*805,455*((len(F)+2)//3))); d=ImageDraw.Draw(o)
for j,i in enumerate(F): x=Image.open(f'shots/{n}_{i:03d}.jpg').convert('RGB').resize((800,450),Image.LANCZOS); o.paste(x,(j%3*805,j//3*455)); d.text((j%3*805+5,j//3*455+430),str(i),fill=(255,255,0))
o.save('shots/sheet.jpg',quality=90); print(len(F))
