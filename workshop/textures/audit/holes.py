"""holes.py : провалы в картах высот w_*: большие ровные пятна, заметно ниже соседей, там, где цвет обычный (не чёрная пустота атласа) -> holes.tsv, holes.jpg"""
from scan import *; from PIL import ImageDraw,ImageFilter
def w(p):
    b=p.read_bytes(); L=[x for x in levels(b) if max(x.shape)>=8]; a=next((x for x in L if max(x.shape[:2])<=512),L[-1])[...,0]; f=IN/(p.stem[2:]+'.tex'); c=next((x for x in levels(f.read_bytes()) if x.shape[:2]==a.shape),None) if f.exists() else None
    F=lambda m,q,k: np.asarray(Image.fromarray(m.astype('u1')).filter((ImageFilter.MaxFilter if q else ImageFilter.MinFilter)(k)))
    flat=F(a,1,5).astype(int)-F(a,0,5)<=3; todo=set(zip(*np.nonzero(flat[2::4,2::4]))); r=[]      # пятна по решётке 4 точки
    while todo:
        q=[todo.pop()]; m=np.zeros(flat[2::4,2::4].shape,bool)
        while q:
            y,x=q.pop(); m[y,x]=1
            for z in ((y+1,x),(y-1,x),(y,x+1),(y,x-1)):
                if z in todo: todo.remove(z); q.append(z)
        if m.sum()<.004*m.size: continue
        M=m.repeat(4,0).repeat(4,1)[:a.shape[0],:a.shape[1]]; ring=(F(M,1,21)>0)&~(F(M,1,11)>0); core=F(M,0,5)>0
        if not ring.any() or not core.any(): continue
        drop=float(np.median(a[ring])-np.median(a[core])); z=c[...,:3][core] if c is not None else np.zeros((1,3))
        if drop>40 and z.mean()>25: yy,xx=np.nonzero(m); r.append((p.stem,round(float(m.mean()),4),round(drop),round(float(z.mean())),round(float(z.std())),int(yy.mean()*4),int(xx.mean()*4),*a.shape))
    return r
if __name__=='__main__':
    with ProcessPoolExecutor(5) as e: R=[x for r in e.map(w,sorted(IN.glob('w_*.tex')),chunksize=4) for x in r]
    R.sort(key=lambda r:-r[1]*r[2]); open(D/'holes.tsv','w').write('\n'.join('\t'.join(map(str,(*r,N.get(r[0][2:],['?'])[0]))) for r in R)); print(len(R),'пятен в',len({r[0] for r in R}),'картах'); [print(*r,N.get(r[0][2:],['?'])[0]) for r in R[:24]]
    o=Image.new('RGB',(1640,1275)); d=ImageDraw.Draw(o); K=list(dict.fromkeys(['w_fa5d36d6',*[r[0] for r in R]]))[:6]
    for i,k in enumerate(K):
        for j,n in enumerate((k,k[2:])): u,t=(2*(i%2)+j)*410,i//2*425; a=next(levels((IN/f'{n}.tex').read_bytes()))[...,:3]; im=Image.fromarray(a.astype('u1')); im.thumbnail((400,400)); o.paste(im,(u,t+22)); d.text((u,t+4),n+' '+N.get(k[2:],['?'])[0][:34],fill=(255,255,0))
    o.save(D/'holes.jpg',quality=90)
