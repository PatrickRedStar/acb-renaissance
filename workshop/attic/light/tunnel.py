from sim import *
import sim
from real import B11,undo_with
from PIL import Image
def n(a):
    a=np.asarray(Image.fromarray((np.clip(a,0,1)*255+.5).astype('uint8')).resize((640,360),Image.BOX),'f4')/255;a=a[36:];y=a@np.array([.2126,.7152,.0722],'f4');return 'mean %.3f p50 %.3f p90 %.3f R/B %.2f'%(y.mean(),*np.percentile(y,[50,90]),a[...,0].mean()/a[...,2].mean())
o=Image.new('RGB',(1930,1090))
for i,f in enumerate(('bright','grey')):
    a=img(T/('live/owner/tunnel_%s.png'%f),960);h=np.linspace(60,4,a.shape[0])[:,None]*np.ones(a.shape[:2]);z,m=undo_with(B11,a,h.astype('f4'))
    print(f,'mean linear %.3f'%m);print('  as shot        ',n(a));print('  my tone removed',n(z));sim.OUT=0.;w=np.clip(sh(NEW,band(z,.065,.65,.65),.65,m,h.astype('f4')),0,1);print('  new           ',n(w));Image.fromarray((w*255+.5).astype('uint8')).save('/tmp/acb-lab/light/tn_%s.png'%f)
    for j,x in enumerate((a,w)):o.paste(Image.fromarray((x*255+.5).astype('uint8')),(j*970,i*550))
o.save('/tmp/acb-lab/light/tun2.png')
