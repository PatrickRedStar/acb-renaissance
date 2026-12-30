"""look.py КЛЮЧ... : стык карты в середине кадра, у нас и в HD-наборе -> look.jpg; числа: стык против самого сильного обычного перепада рядов"""
import sys; sys.argv,K=sys.argv[:1],sys.argv[1:]; from scan import *; from PIL import ImageDraw
o=Image.new('RGB',(4*410,len(K)*425)); d=ImageDraw.Draw(o)
for i,k in enumerate(K):
    for j,p in enumerate((IN/(k+'.tex'),D/'maps'/(k+'.tex'))):
        a=next(levels(p.read_bytes()))[...,:3]; h,w=a.shape[:2]; t=[]
        for x,b in enumerate((a,a.swapaxes(0,1))):
            r=np.abs(np.diff(b,axis=0)).mean((1,2)); e=np.abs(b[0]-b[-1]).mean(); t.append('%.2f'%(e/np.percentile(r,99.5)))
            q=np.roll(a,(h//2,w//2)[x],x); c=(h//2-min(200,h//2),w//2-min(200,w//2)); im=Image.fromarray(q[c[0]:c[0]+400,c[1]:c[1]+400].astype('u1')); o.paste(im,((2*j+x)*410,i*425+22))
        d.text((2*j*410,i*425+4),f"{k} {'была' if j==0 else 'стала'} {N[k][0][:34]} стык/макс: верх {t[0]} бок {t[1]}",fill=(255,255,0)); print(k,N[k][0],'была' if j==0 else 'стала',*t)
o.save(D/'look2.jpg',quality=90)
