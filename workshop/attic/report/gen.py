"""gen.py НОВАЯ: картинки отчёта из live/shots: маршрут o2 (оригинал), e13 (сборка 13) и НОВАЯ; крупные планы исправлений."""
import sys; from pathlib import Path; from PIL import Image
S=Path(__file__).resolve().parent.parent/'shots'; O=Path(__file__).resolve().parent/'img'; O.mkdir(exist_ok=True); new=sys.argv[1]
def save(src,dst,box=None,size=(1600,900),q=84): i=Image.open(S/src).convert('RGB'); i=i.crop(box) if box else i; i.resize(size,Image.LANCZOS).save(O/dst,quality=q,optimize=True,progressive=True)
for r in (0,2,3,4,5,8,10):
    for k,p in (('o','o2'),('b','e13'),('n',new)): save(f'{p}_r{r}.png',f'r{r}_{k}.jpg')
for name,a,b,box in (('paving','e13_r3.png',f'{new}_r3.png',(1000,740,2050,1440)),('box','c13_r1.png','c14_r1.png',(687,270,1137,570)),('puddle','e13_r10.png',f'{new}_r10.png',(1180,560,1930,1060))):
    save(a,name+'_a.jpg',box,(1200,800),88); save(b,name+'_b.jpg',box,(1200,800),88)
save('e13_r0.png','rocks_a.jpg',(240,880,1080,1440),(1200,800),88); save(f'{new}_r0.png','rocks_b.jpg',(240,880,1080,1440),(1200,800),88)
if len(sys.argv)>2:      # ступни: файл и середина кадра до и после
    for k,q in (('a',sys.argv[2]),('b',sys.argv[3])): f,x,y=q.split(':'); x,y=int(x),int(y); save(f,f'feet_{k}.jpg',(x-150,y-100,x+150,y+100),(1200,800),88)
save('e13_r5.png','meadow_a.jpg',(960,1010,1590,1430),(1200,800),88); save(f'{new}_r5.png','meadow_b.jpg',(960,1010,1590,1430),(1200,800),88)
for r in (0,2,3):      # ночь: без мода, до правки, новая
    for k,p in (('o','o14n'),('b','f14n'),('n','p14n')):
        if (S/f'{p}_r{r}.png').exists(): save(f'{p}_r{r}.png',f'n{r}_{k}.jpg')
save('e13_r4.png','lattice_a.jpg',(1040,115,1190,215),(1200,800),88); save(f'{new}_r4.png','lattice_b.jpg',(1040,115,1190,215),(1200,800),88)
w=Image.open(S.parent.parent/'bench/results/relief-panel-before-after.png').convert('RGB')      # стенд: слева до, в середине после
for k,x in (('a',0),('b',606)): w.crop((x+2,30,x+592,423)).resize((1200,800),Image.LANCZOS).save(O/f'panel_{k}.jpg',quality=88)
print(sum(f.stat().st_size for f in O.glob('*.jpg'))//1024,'КБ',len(list(O.glob('*.jpg'))),'файлов')
def pair(name,a,ba,b,bb,gain=1):      # свои рамки у каждого кадра; gain: одинаковое осветление обоих
    for k,f,box in (('a',a,ba),('b',b,bb)):
        i=Image.open(S/'keep'/f if not str(f).startswith('/') else f).convert('RGB').crop(box); i=i.point(lambda v:min(255,int(v*gain))) if gain!=1 else i; i.resize((1200,800),Image.LANCZOS).save(O/f'{name}_{k}.jpg',quality=88,optimize=True,progressive=True)
C='/tmp/acb-lab/'
pair('loops','wl1.png',(1900,280,2500,680),'loops_b.png',(1960,430,2560,830),1.8)
pair('field','ma0_015.jpg',(0,640,1200,1440),'fld_c.png',(0,342,1200,1142))
pair('glow','ma0_017.jpg',(1020,400,1560,760),'glow_c.png',(1030,440,1570,800))
pair('cloud',C+'skyfix/before_after_x4.png',(0,30,480,350),C+'skyfix/before_after_x4.png',(600,30,1080,350))
pair('veil',C+'veil/veil_x4.png',(0,80,480,400),C+'veil/veil_x4.png',(480,80,960,400))
pair('smoke','wm_000.jpg',(860,480,1640,1000),'wm3.png',(0,760,480,1080))
pair('horizon','hz_a.png',(0,330,1050,1030),'hz_b.png',(0,330,1050,1030))
pair('river','river_a.png',(300,253,2080,1440),'river_b.png',(300,253,2080,1440))
