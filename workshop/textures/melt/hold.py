"""hold.py ПАПКА: сколько силы длинных кромок и швов прежней карты осталось в новой, на 1.5, 4 и 8 точках (для сравнения: сколько их у Ubisoft)."""
import sys;sys.path.insert(0,sys.argv[1]);from lib import *;from detect import tens,coh
W=np.array([.3,.59,.11],'f4')
g=lambda c,s:[np.roll(q,-1,i)-np.roll(q,1,i) for q in[blur(c,s)] for i in(0,1)]
for p in sorted((D/'maps').glob('*.tex')):
    k=p.stem
    if N[k][5]=='nrm':continue
    u=D/'src'/f'u_{k}.npy';a,b=[lev(q)[...,:3].astype('f4')@W for q in(D/'src'/p.name,p)];r=[]
    U=None
    if u.exists():
        U=np.load(u)[...,:3].astype('f4')@W;U=np.asarray(Image.fromarray(U).resize(a.shape[::-1],3))
    for s in(1.5,4,8):
        A,B=g(a,s),g(b,s);e=np.hypot(*A);t=(e>np.percentile(e,90))&(coh(tens(blur(a,s)),6*s)[0]>.6);f=lambda X:100*float((A[0]*X[0]+A[1]*X[1])[t].sum()/(e[t]**2).sum());r.append('%3.0f/%s'%(f(B),'%3.0f'%f(g(U,s)) if U is not None else '--'))
        if s==4:
            q=blur(np.where(t,e**2-(A[0]*B[0]+A[1]*B[1]),0).astype('f4'),60);y,x=np.unravel_index(q.argmax(),q.shape)
    print(k,nm(k),a.shape,'кромки 1.5/4/8 точек (стало/Ubisoft):',*r,'худшее место',f'{k},{max(0,x-190)},{max(0,y-190)}')
