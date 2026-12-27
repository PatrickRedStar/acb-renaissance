"""Чёрная кайма у вырезанных текстур: под прозрачными точками чёрный цвет, и при сглаживании он лезет на край. Красим прозрачное ближайшим непрозрачным, саму прозрачность не меняем.
Только родной формат 3 (DXT1 с вырезом): там альфа — точно вырез, а не блеск. edgefix.py scan | fix КЛЮЧ... | fixall. Прежние файлы — gfx/hd_edge"""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from multiprocessing import Pool
from PIL import Image
L_=np.array([.3,.59,.11],np.float32)
def levels(p):
    b=open(p,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); q=20; out=[]
    for l in range(m): X,Y=max(w>>l,1),max(h>>l,1); c=((X+3)//4)*((Y+3)//4)*(8 if f==b'DXT1' else 16); out.append((X,Y,q,c)); q+=c
    return b,f,out
def scan(k):
    from cmpmean import dds
    p=f'gfx/hd/{k:08x}.tex'
    if not os.path.exists(p): return
    b,f,L=levels(p); X,Y,q,c=next((x for x in L if max(x[:2])<=256),L[-1])
    if min(X,Y)<4 or f not in (b'DXT5',b'DXT3',b'DXT1'): return
    a=dds(X,Y,f,b[q:q+c]).astype(np.float32); al=a[...,3]; u=al<20; o=al>200
    if u.mean()<.01 or o.mean()<.01: return
    return k,f.decode(),(L[0][0],L[0][1]),float((a[u][:,:3]@L_).mean()),float((a[o][:,:3]@L_).mean()),float(u.mean())
def grow(c,a):      # цвет непрозрачного растекается: пирамида средних с весом прозрачности
    H,W=a.shape; w=(a/255.)[...,None].astype(np.float32); P=[(c*w,w)]
    while min(P[-1][1].shape[:2])>1: x,v=P[-1]; h2,w2=v.shape[0]//2,v.shape[1]//2; P.append(tuple(t[:h2*2,:w2*2].reshape(h2,2,w2,2,-1).mean((1,3)) for t in (x,v)))
    r=P[-1][0]/np.maximum(P[-1][1],1e-4)
    for x,v in P[-2::-1]: r=np.repeat(np.repeat(r,2,0),2,1)[:v.shape[0],:v.shape[1]]; k=np.clip(v*4,0,1); r=np.where(v>1e-3,x/np.maximum(v,1e-3),r)*k+r*(1-k)
    return r
def gauss(q,s):
    R=int(3*s+1); k=np.exp(-.5*(np.arange(-R,R+1)/s)**2).astype(np.float32); k/=k.sum(); p=np.pad(q,R,'wrap'); f=lambda v,ax:sum(k[i]*np.take(v,range(i,i+v.shape[ax]-2*R),ax) for i in range(2*R+1)); return f(f(p,0),1)
def shape(k):      # новые цвет и прозрачность верхнего уровня, прежние доли непрозрачного по уровням
    from cmpmean import dds
    from covers import M
    b,f,L=levels(f'gfx/hd_edge/{k:08x}.tex' if os.path.exists(f'gfx/hd_edge/{k:08x}.tex') else f'gfx/hd/{k:08x}.tex'); X,Y,q,c=L[0]; a=dds(X,Y,f,b[q:q+c]).astype(np.float32); fr=[]
    for x,y,q,c in L: fr.append(float((dds(x,y,f,b[q:q+c])[...,3]>128).mean()) if min(x,y)>=4 else None)
    sc=max(1,X/max(M[k][1],1)); al=a[...,3]; raw=al
    if f==b'DXT1' and sc>=2: g=gauss(al,min(.5*sc,2.)); al=np.clip((g/255-.46)*(1.6*min(sc,4)/2)+.5,0,1)*255      # ступеньки родной сетки -> ровный край шириной около двух точек
    return a[...,:3],al,fr,len(L),f,b,raw
def fix(k):
    c,al,fr,n,f,b,raw=shape(k); H,W=al.shape; d=[]; from PIL import ImageFilter
    lum=c@L_; o0=(raw>128); e1=np.asarray(Image.fromarray((o0*255).astype(np.uint8)).filter(ImageFilter.MinFilter(5 if min(H,W)>=512 else 3)),np.float32)/255      # внутренность; кайма в 2 точки впитала чёрное ещё при увеличении
    g=grow(c,e1*255+(1-e1)*o0*(3 if f==b'DXT1' else 40)*np.clip(lum/40,.05,1)); C=c*e1[...,None]+(1-e1[...,None])*np.where(o0[...,None],np.maximum(c*.35+g*.65,np.minimum(c,g*1.15)),g) if f==b'DXT1' else np.where(o0[...,None],c,g); A=al
    for l in range(n):
        h,w=A.shape; o=A.copy(); v=fr[l]
        if v is not None and l and v>0: o=np.clip(A*next((q for q in np.linspace(.7,2.6,39) if (A*q>128).mean()>=v),2.6),0,255)      # доля непрозрачного на каждом уровне прежняя: вдали ничего не тает
        near=o>8
        for _ in range(3): near=near|np.roll(near,1,0)|np.roll(near,-1,0)|np.roll(near,1,1)|np.roll(near,-1,1)      # красим только полоску у края, дальше остаётся чёрное, как было
        q=np.dstack([np.where(near[...,None],C,0),o]); z=io.BytesIO(); Image.fromarray(q.round().clip(0,255).astype(np.uint8)).save(z,'DDS',pixel_format='DXT5'); d.append(z.getvalue()[128:])
        if h==1 and w==1: break
        y_,x_=2 if h>1 else 1,2 if w>1 else 1; e=A.reshape(h//y_,y_,w//x_,x_).mean((1,3)); C=C.reshape(h//y_,y_,w//x_,x_,3).mean((1,3)); A=e
    o=struct.pack('<4s2I4sI',b[:4],W,H,b'DXT5',len(d))+b''.join(d); p=f'gfx/hd/{k:08x}.tex'; os.makedirs('gfx/hd_edge',exist_ok=True); w=f'gfx/hd_edge/{k:08x}.tex'
    if not os.path.exists(w): shutil.copy2(p,w)
    open(p+'.tmp','wb').write(o); os.replace(p+'.tmp',p); return k,'готова'
if __name__=='__main__':
    from covers import M
    if sys.argv[1]=='scan':
        with Pool(8) as p: R=[x for x in p.imap_unordered(scan,[k for k,v in M.items() if v[3]==3],16) if x]
        B=[x for x in R if x[3]<8 and x[4]>x[3]+15]; print('с вырезом',len(R),'с чёрным под прозрачным',len(B)); import collections; print(collections.Counter(x[1] for x in B)); open('gfx/edge_keys.txt','w').write('\n'.join('%08x'%x[0] for x in B))
        for x in sorted(B,key=lambda x:-x[5])[:60]: print('%08x %s %s %s под %.0f внутри %.0f прозрачно %.0f%%'%(x[0],M[x[0]][0][:44],x[1],x[2],x[3],x[4],x[5]*100))
    else:
        K=[int(x,16) for x in (sys.argv[2:] if sys.argv[1]=='fix' else open('gfx/edge_keys.txt').read().split())]
        with Pool(6) as p:
            for i,(k,s) in enumerate(p.imap_unordered(fix,K)): print('%08x %s'%(k,s)) if len(K)<20 or s!='готова' else None
        print('всего',len(K))
