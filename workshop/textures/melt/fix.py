"""fix.py [--out DIR] KEY...: убирает оплавленный рисунок из цветной карты и её карты нормалей.
Крупнее S0 точек остаётся карта, которая сейчас в игре (тон, пятна, цвет). Мельче берётся HD-пакет: он повторяет формы Ubisoft (совпадение 0,98-1,0) и несёт
настоящее зерно. Где после этого карта мягче прежней, добавляется зерно песчаника 8cf6cf8c: два случайно сдвинутых слоя через мягкую случайную маску, без повтора и шва. Сила мелкого не выше, чем была у нас. keep=1: наши тёмные швы и трещины остаются на месте (карты, где они перерисованы не по Ubisoft).
keep=2: нашими остаются все длинные линии: кромки карнизов, волокна дерева, прожилки (связность направления на S0 точках); меняется только мелкая чешуя между ними.
На краю плитки, если новый стык заметнее прежнего, последние 16 точек остаются нашими.
Средний цвет, насыщенность, альфа, размер, формат и число уровней как у карты в игре."""
import sys,shutil,struct,os;from pathlib import Path
from lib import *
F=D.parent;S_=sys.modules.pop('scan');sys.path[:0]=[str(F/'calm')]     # у calm свой модуль scan
from importlib.util import spec_from_file_location,module_from_spec
s_=spec_from_file_location('calmfix',F/'calm/fix.py');K=module_from_spec(s_);s_.loader.exec_module(K);R,sat,clean=K.R,K.sat,K.clean;sys.modules.pop('scan');from detect import tens,coh;seam=S_.seam;W=np.array([.3,.59,.11],'f4')
# ключ: нормаль (None: не трогаем), S0 в точках карты 2048, keep, наибольшая доля силы HD
M={'1edf6f5a':('f6e8d6be',9,2,1.),'2b8ea71f':(None,9,1,1.),'a9ad9535':('c0998276',9,2,1.),'0ee03349':('37b3f468',9,2,1.),'8e294ee9':(None,7,2,1.),'0854c490':(None,7,2,1.),
 '723be0a5':(None,9,2,1.),'66d444ef':(None,7,2,1.),'17152215':(None,9,0,1.),'5e640629':(None,6,2,1.),'f85e39d8':(None,9,1,1.),'fc1f7b74':(None,9,2,1.),'3d955f02':(None,9,2,1.),'9f798707':(None,7,2,1.),'f1349b86':(None,9,2,1.),'c49519ff':(None,9,1,1.),'d8ce8566':(None,9,2,1.),'3c8bcb93':(None,9,2,1.)}
B=lambda a,s:np.stack([blur(a[...,i],s) for i in range(a.shape[2])],2)
sm=lambda x:x.clip(0,1)**2*(3-2*x.clip(0,1))
def src(k):   # копия карты, которая в игре на момент работы
    p=D/'src'/f'{k}.tex'
    if not p.exists():shutil.copyfile(path(k),p)
    return p
def fine(l,s=1.3):return l-blur(l,s)
def sand(k,h,w):
    """поле зерна h x w: среднее 0, разброс 1, периодическое"""
    z=np.random.default_rng(int(k,16));t=fine(lev(path('8cf6cf8c'))[...,:3].astype('f4')@W);t=(t/np.sqrt(blur(t*t,12).clip(1e-3))).clip(-2.5,2.5);n=t.shape[0]
    cut=lambda q:np.tile(np.roll(q,tuple(z.integers(0,n,2)),(0,1)),(-(-h//n),-(-w//n)))[:h,:w] if max(h,w)>=n else None
    if min(h,w)<n:cut=lambda q:q[(y:=int(z.integers(0,n-h+1))):y+h,(x:=int(z.integers(0,n-w+1))):x+w]
    m=blur(z.normal(size=(h,w)),min(h,w)/16);m=(m/m.std()+.5).clip(0,1);g=cut(t)*np.sqrt(m)+cut(t[:,::-1])*np.sqrt(1-m);return (g/g.std()).astype('f4')
def joined(lc,d,o,scale=1.):
    """lc+d; если стык плитки стал заметнее прежнего, у этого края мелкое плавно переходит в наше"""
    was=seam((lc+o)*scale);now=seam((lc+d)*scale)
    for ax in(0,1):
        if now[ax]>max(1.25,1.1*was[ax]):
            n=d.shape[ax];q=np.minimum(np.arange(n),np.arange(n)[::-1]);w=sm((q-3)/13.).astype('f4').reshape((-1,1,1) if ax==0 else (1,-1,1));d=d*w+o*(1-w)
    return lc+d
def limit(d,m):return m*np.tanh(d/m)
def colour(k):
    n,s0,keep,g=M[k];p=src(k);a=lev(p);c=a[...,:3].astype('f4');h=lev(HD/f'{k}.tex')[...,:3].astype('f4');s=s0*c.shape[1]/2048
    lc=B(c,s);d=h-B(h,s);o=c-lc;e=lambda q:float((q@W).std());g=min(g,e(o)/e(d));d=limit(d*g,3.2*e(d)*g)
    if keep==1:q=c@W;q=blur(q,.25*s)-blur(q,1.3*s);m=blur(sm((-q/q.std()-1.1)/1.),.15*s).clip(0,1)[...,None]
    if keep==2:m=sm((coh(tens(c@W,.12*s),.9*s)[0]-.4)/.25)[...,None]
    if keep:d=d*(1-m)+o*m
    f0,f1=[float(fine(q@W).std()) for q in(o,d)];x=np.sqrt(max((.7*f0)**2-f1**2,0.));x=min(x,6.)
    if x>.5:l=(lc@W)[...,None];d=d+x*sand(k,*c.shape[:2])[...,None]*(lc/np.maximum(l,8))*(l/l.mean()).clip(.5,1.4)*((1-m) if keep else 1)
    r=joined(lc,d,o);v=np.ones(r.shape[:2],bool)
    for _ in range(4):
        r=r*(c.reshape(-1,3).mean(0)/r.reshape(-1,3).mean(0));y=(r@W)[...,None];r=(y+(r-y)*min(sat(c,v)/sat(r,v),1.15)).clip(0,255)
    K.write_(k,r.astype(float),a[...,3:].astype(float),p);return g,x
def slopes(a,x5):return np.stack([a[...,3],a[...,1]] if x5 else [a[...,0],a[...,1]],2).astype('f4')/127.5-1
def normal(k,s0):
    p=src(k);raw=p.read_bytes();x5=raw[12:16]==b'DXT5';c,h=[slopes(lev(q),x5) for q in(p,HD/f'{k}.tex')];s=s0*c.shape[1]/2048;lc=B(c,s);d=h-B(h,s);e=lambda q:float(np.sqrt((q**2).sum(2).mean()));g=min(1.,1.15*e(c-lc)/e(d));o=c-lc;d=limit(d*g,3.2*e(d)*g)     # наши швы и кромки остаются
    q=[a+b for a,b in zip(tens(c[...,0]*99,.12*s),tens(c[...,1]*99,.12*s))];m=sm((coh(q,.9*s)[0]-.45)/.25)[...,None];t=joined(lc,d*(1-m)+o*m,o,127.5)
    t=t/np.maximum(1,np.hypot(t[...,0],t[...,1])/.95)[...,None];X,Y=[(t[...,i]+1)*127.5 for i in(0,1)];f=np.full(X.shape,255.);n=np.stack([f,Y,Y,X] if x5 else [X,Y,(np.sqrt((1-(t**2).sum(2)).clip(0))+1)*127.5,f],2)
    q=clean.OUT/(p.name+'.tmp');R.encode(T/'pack',q,'bc3n' if x5 else 'bc1',R.mips(n)[:struct.unpack('<4I',raw[4:20])[3]]);z=q.read_bytes();assert len(z)==len(raw) and z[:20]==raw[:20],k;os.replace(q,clean.OUT/p.name);return g
def edges(a,b):
    """доля силы длинных кромок и швов прежней карты (10 % самых резких, направление связно на 9 точках), которая есть в новой"""
    f=lambda c:[np.roll(q,-1,i)-np.roll(q,1,i) for q in[blur((c@W).astype('f4'),1.5)] for i in(0,1)];p,q=f(a),f(b);e=np.hypot(*p);t=(e>np.percentile(e,90))&(coh(tens((a@W).astype('f4')),9)[0]>.6);return float((p[0]*q[0]+p[1]*q[1])[t].sum()/(e[t]**2).sum())
def check(k):
    p=D/'src'/f'{k}.tex';q=clean.OUT/p.name;x,y=p.read_bytes(),q.read_bytes();assert len(x)==len(y) and x[:20]==y[:20],k;a,b=[lev(t).astype(float) for t in(p,q)]
    if N[k][5]=='nrm':
        x5=x[12:16]==b'DXT5';t=lambda a:float(np.sqrt((slopes(a,x5)**2).sum(2).mean()));return 'наклон %.3f -> %.3f'%(t(a),t(b))
    assert np.array_equal(a[...,3],b[...,3]),k+' альфа';v=np.ones(a.shape[:2],bool);m0,m1=[t[...,:3].mean((0,1)) for t in(a,b)];s0,s1=[sat(t[...,:3],v) for t in(a,b)];f=lambda t:float(np.sqrt((np.diff(t[...,:3]@W,axis=0)**2).mean()+(np.diff(t[...,:3]@W,axis=1)**2).mean()))
    assert np.abs(m0-m1).max()<1.5 and (abs(s1/s0-1)<.06 or abs(s1-s0)<.008),(k,m0,m1,s0,s1);return 'средний %s -> %s, насыщ. %.3f -> %.3f, контраст %.1f -> %.1f, резкость %.1f -> %.1f, длинные кромки сохранены на %.0f %%'%(m0.round(0),m1.round(0),s0,s1,(a[...,:3]@W).std(),(b[...,:3]@W).std(),f(a),f(b),100*edges(a[...,:3],b[...,:3]))
if __name__=='__main__':
    ks=sys.argv[1:];clean.OUT=D/'maps'
    if ks[:1]==['--out']:clean.OUT=Path(ks[1]);ks=ks[2:]
    clean.OUT.mkdir(exist_ok=True)
    for k in ks or M:
        g=colour(k);print(k,nm(k),'доля HD %.2f, зерно %.1f'%g,check(k),flush=True);n=M[k][0]
        if n:g=normal(n,M[k][1]);print(' ',n,nm(n),'доля HD %.2f'%g,check(n),flush=True)
