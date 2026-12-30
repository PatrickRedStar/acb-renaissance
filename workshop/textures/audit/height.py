"""height.py : карты высот w_КЛЮЧ: ступенька на стыке против самого сильного обычного перепада; рядом тот же стык у карты цвета -> height.jpg"""
from scan import *; from visible import st; from PIL import ImageDraw
def w(p): a=next(levels(p.read_bytes()))[...,:3]; return p.stem,*st(a),*seam(a)
if __name__=='__main__':
    with ProcessPoolExecutor(5) as e: R=list(e.map(w,sorted(IN.glob('w_*.tex')),chunksize=4))
    X=sorted(((r[1+x],r[0],x,r[3+x]) for r in R for x in (0,1)),reverse=True); [print('%.1f'%a,k,N.get(k[2:],['?'])[0],'верх' if x==0 else 'бок','x%.1f'%q) for a,k,x,q in X[:16]]; print(sum(a>6 for a,*_ in X),'из',2*len(R),'стыков со ступенькой больше 6')
    o=Image.new('RGB',(4*410,3*425)); d=ImageDraw.Draw(o)
    for i,(s,k,x,q) in enumerate(X[:6]):
        for j,n in enumerate((k,k[2:])):
            f=IN/f'{n}.tex'
            if not f.exists(): continue
            a=next(levels(f.read_bytes()))[...,:3]; h,v=a.shape[:2]; z=np.roll(a,(h//2,v//2)[x],x); y0,x0=max(h//2-200,0),max(v//2-200,0); u,t=(2*(i%2)+j)*410,i//2*425; o.paste(Image.fromarray(z[y0:y0+400,x0:x0+400].astype('u1')),(u,t+22)); d.text((u,t+4),f'{n} {N.get(k[2:],["?"])[0][:30]} {s:.1f} '+('--' if x==0 else '|'),fill=(255,255,0))
    o.save(D/'height.jpg',quality=90)
