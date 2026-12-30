from sim import *
from PIL import Image
W=T.parent
S=lambda a,b,x:(lambda t:t*t*(3-2*t))(min(1,max(0,(x-a)/(b-a))))
day=lambda h:.65*S(5.4,6.4,h)*(1-S(19.5,20.75,h))
F={'night':W/'look/night.jpg','lamp':W/'look/lamp.jpg','shop':W/'night/samples2/1227-210413.jpg','torch tunnel':W/'night/samples2/1227-210453.jpg','dusk':W/'look/dusk.jpg'}
print('hour:force',' '.join('%.2f:%.3f'%(h/4,day(h/4)) for h in range(74,86)))
for n,p in F.items():
    a=img(p);m=mean(a);z=sh(BASE,a,0,m);o=sh(NEW,a,0,m)
    fr=[sh(NEW,a,f,m) for f in(.65,.3)]
    full=abs(fr[0]-o).max(-1)*255;y=luma(z);warm=(z[...,0]>z[...,2]*1.35)&(np.sqrt(y)>np.percentile(np.sqrt(y),93))
    hue=lambda X:(lambda c:'R/G %.2f B/G %.2f'%(c[0]/c[1],c[2]/c[1]))(lin(X[warm]).mean(0))
    print(n,'mean %.3f'%m,'force 0: differs by %.3f/255'%(abs(z-o).max()*255),'| lit spots off',hue(z),'half dusk',hue(fr[1]),'| whole effect med %.1f p99 %.1f, first eased frame p99 %.2f/255'%(np.median(full),np.percentile(full,99),np.percentile(full,99)*.012))
