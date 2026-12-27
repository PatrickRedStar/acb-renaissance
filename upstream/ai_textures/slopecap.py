"""slopecap.py ПАПКА [ключ...] — предел крутизны карт высот w_*.tex: столбики уходят, швы и крупная форма остаются. Без ключей берёт все карты, где наклон p90 выше 1,5.
Среднее нижней и верхней огибающих с наклоном не больше S: шип шире не становится, а просто срезается с двух сторон."""
import os,sys,struct,numpy as np; os.nice(19); sys.path.insert(0,'ai_textures')
from PIL import Image
from steep import entries,hmap,steep,G,CAP
S=1.15; worst=0
def env(m,s,sg):      # нижняя (sg=1) или верхняя (sg=-1) огибающая с наклоном не круче s на точку, края замкнуты
    a=m*sg
    for _ in range(400):
        b=a.copy()
        for ax in (0,1):
            for r in (1,-1): np.minimum(b,np.roll(a,r,ax)+s,out=b)
        for r in (1,-1):
            for t in (1,-1): np.minimum(b,np.roll(a,(r,t),(0,1))+s*1.4142,out=b)
        if np.abs(b-a).max()<1e-4: break
        a=b
    return a*sg
def cap(m,d,lim=S):
    s=lim/(m.shape[1]*d); return (env(m,s,1)+env(m,s,-1))*.5
def save(p,m):
    im=Image.fromarray((m.clip(0,1)*255+.5).astype(np.uint8)); o=[np.asarray(im.resize((max(1024>>s,1),)*2,Image.BOX)).tobytes() for s in range(11)]; open(p+'.new','wb').write(b'HD01'+struct.pack('<4I',1024,1024,50,11)+b''.join(o)); os.replace(p+'.new',p)
if __name__=='__main__':
    out=sys.argv[1]; os.makedirs(out,exist_ok=True); only={int(x,16) for x in sys.argv[2:]}; n=0
    for k,a,asp in entries():
        if only and k not in only or not os.path.exists(f'gfx/hd/w_{k:08x}.tex'): continue
        m=hmap(k); d=min(a*1e-4*G,CAP)
        if d<=0: continue
        p,_=steep(m,d,asp)
        if p[1]<=1.5 and not only: continue
        r=cap(m,d*max(1,asp)); q,_=steep(r,d,asp); save(f'{out}/w_{k:08x}.tex',r); r=hmap(k,out); one=max(np.percentile(np.hypot(np.abs(np.roll(r,-1,1)-r),np.abs(np.roll(r,-1,0)-r)*asp)*r.shape[1]*d,90),steep(r,d,asp)[0][1]); worst=max(worst,one); n+=1; b=m[::8,::8]-m.mean(); c=r[::8,::8]-r.mean(); print('%08x глубина %.4f: наклон p90 %.2f -> %.2f, сходство крупной формы %.2f, размах %.2f -> %.2f'%(k,d,p[1],q[1],(b*c).mean()/(b.std()*c.std()+1e-9),np.ptp(np.percentile(m,[2,98])),np.ptp(np.percentile(r,[2,98]))),flush=True)
    print('карт',n,'наибольший наклон p90 после записи %.2f'%worst)
