"""visible.py : видимая ступенька на стыке в единицах цвета (0–255) сверх обычной, только там, где HD сходится -> visible.jpg, худшие 12"""
from scan import *; from PIL import ImageDraw
def st(a):
    k=np.ones(9)/9; r=[]
    for b in (a,a.swapaxes(0,1)): s=lambda p,q: np.abs(np.convolve((p-q).mean(-1),k,'valid')).mean(); r.append(float(s(b[0],b[-1])-np.percentile([s(b[i],b[i+1]) for i in range(8,len(b)-9,max(1,len(b)//256))],99)))
    return r
def w(p):
    f=p.read_bytes()[12:16]
    if f==b'2\0\0\0' or not (HD/p.name).exists(): return
    return p.stem,*st(next(levels(p.read_bytes()))[...,:3]),*st(next(levels((HD/p.name).read_bytes()))[...,:3])
if __name__=='__main__':
    with ProcessPoolExecutor(5) as e: R=[r for r in e.map(w,sorted(IN.glob('*.tex')),chunksize=8) if r]
    X=sorted((( r[1+x]-max(r[3+x],0),r[0],x) for r in R for x in (0,1) if r[3+x]<1.5),reverse=True); [print('%.1f'%a,k,N[k][0],'верх' if x==0 else 'бок') for a,k,x in X[:26]]
    Z=[z for z in X if not __import__('re').search('veg|tree|olivier|liere|treil|fougere|alpha',N[z[1]][0],2)][:16]; o=Image.new('RGB',(4*410,4*425)); d=ImageDraw.Draw(o)
    for i,(s,k,x) in enumerate(Z):
        a=next(levels((IN/f'{k}.tex').read_bytes()))[...,:3]; h,v=a.shape[:2]; q=np.roll(a,(h//2,v//2)[x],x); y0,x0=max(h//2-200,0),max(v//2-200,0); u,t=i%4*410,i//4*425; o.paste(Image.fromarray(q[y0:y0+400,x0:x0+400].astype('u1')),(u,t+22)); d.text((u,t+4),f'{k} {N[k][0][:30]} {s:.1f} '+('--' if x==0 else '|'),fill=(255,255,0))
    o.save(D/'visible.jpg',quality=90)
