"""detect.py OUT [KEY...]: сортировка карт по «оплавленности», окончательно решает глаз.
Завиток = рядом (сигма 2,5) линии идут строго вместе, а на 12 точках направление уже другое, и зерна мельче 2 точек почти нет.
Счёт клетки 128x128; карта получает 97-й процентиль и долю клеток выше 0,3. У нормали берутся x и y."""
from lib import *;from concurrent.futures import ProcessPoolExecutor
def tens(l,g=1.):
    b=blur(l,g);x=(np.roll(b,-1,1)-np.roll(b,1,1))/2;y=(np.roll(b,-1,0)-np.roll(b,1,0))/2;return x*x,y*y,x*y
def coh(t,s):a,b,c=[blur(q,s) for q in t];return np.sqrt((a-b)**2+4*c*c)/np.maximum(a+b,1e-3),a+b
def melt(ch):
    """карта счёта по точкам и сила рисунка"""
    t=[sum(q) for q in zip(*[tens(l) for l in ch])];s,e=coh(t,2.5);L,_=coh(t,12);f=sum(blur((l-blur(l,.7))**2,8) for l in ch);m=sum(blur((blur(l,1.)-blur(l,4))**2,8) for l in ch)
    grain=np.sqrt(f.clip(0)/np.maximum(m,1e-3));return s*(1-L)*np.exp(-grain*1.2),np.sqrt(m.clip(0)),s,L,grain
def tiles(q,n=128):h,w=q.shape;return q[:h//n*n,:w//n*n].reshape(h//n,n,w//n,n).mean((1,3))
def chans(a,nrm):
    a=a[:2048,:2048].astype('f4');return ([a[...,3],a[...,1]] if a[...,3].std()>3 and a[...,0].std()<a[...,3].std() else [a[...,0],a[...,1]]) if nrm else [a[...,:3]@np.array([.3,.59,.11],'f4')]
def one(k):
    try:
        a=lev(path(k));nrm=N.get(k,'??????')[5]=='nrm'
        if min(a.shape[:2])<256:return
        q,m,s,L,g=map(tiles,melt(chans(a,nrm)));v=np.where(m>1.5,q,0)
        i=np.unravel_index(v.argmax(),v.shape);return k,nm(k),where(k),'nrm' if nrm else 'dif',a.shape[1],a.shape[0],*[round(float(z),3) for z in(np.percentile(v,97),(v>.3).mean(),v[m>1.5].mean() if (m>1.5).any() else 0,m.mean(),s.mean(),L.mean(),g.mean())],i[1]*128,i[0]*128
    except Exception as e:return k,nm(k),'ОШИБКА',repr(e)[:60]
BAD=re.compile('^(CR|CN|CH|U|NPC|UI|GFX|FX|TX|EXO|exo|VPR|SKY|MP|DLC|PNJ|HUD)_|Face|Head|Hair|Body|Cloth|Robe|Skin|Eye|Hand|Logo|Icon|LightMap|Sky|Cloud|Cookie|Flag|LOD|Ezio|Weapon|Sword|Armor|Horse|Portrait|Painting|Map_|Water|Smoke|Fire|Fake|Glow|Glyph|Blood',re.I)
if __name__=='__main__':
    t=np.random.default_rng(0);y,x=np.mgrid[:256,:256];n=blur(t.normal(size=(256,256)),1.2)*300;w=np.sin(blur(t.normal(size=(256,256)),14)*330)*30;f=np.sin(x*2*np.pi/8)*30
    a,b,c=[float(melt([q.astype('f4')])[0].mean()) for q in(w,n,f)];assert a>1.5*b and a>3*c,(a,b,c)
    out,*ks=sys.argv[1:];ks=ks or sorted({p.stem for d in(R01,HD) for p in d.glob('*.tex')}&set(N));ks=[k for k in ks if len(sys.argv)>2 or N[k][5] in('dif','nrm') and not BAD.search(N[k][0])];print(len(ks),flush=True)
    with ProcessPoolExecutor(5) as e:r=[z for z in e.map(one,ks,chunksize=4) if z]
    r.sort(key=lambda z:-z[6] if len(z)>6 else 0);open(out,'w').write('ключ\tимя\tнабор\tвид\tш\tв\tp97\tдоля\tсреднее\tсила\tсвязн\tкрупно\tзерно\tx\ty\n'+'\n'.join('\t'.join(map(str,z)) for z in r))
    print(len(r),'ошибок',sum(z[2]=='ОШИБКА' for z in r))
