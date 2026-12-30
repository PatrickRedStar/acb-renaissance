"""soft.py: вес глубины с настоящим контрастом игры K (c129): уровень 6 как есть и с пределом контраста G -> shots/sus.jpg в live"""
import sys; from pom import *
P=[('570fea68','41d2a220',32),('8cf6cf8c','41d2a220',10),('8cf6cf8c','e67402af',8),('c9af77f2','9181d647',16)]
def go(k1,k2,K,x,y,n=150,z=3,ty=6.,G=None,mip=6,shift=None):
    c1,c2,h1,h2=[lev(path(k)).astype('f4') for k in(k1,k2,'w_'+k1,'w_'+k2)];h1,h2=h1[...,0]/255.,h2[...,0]/255.;d1=min(WK[k1]*1e-4*GAIN,LIMIT);d2=min(WK[k2]*1e-4*GAIN,LIMIT);m=max(d1,d2);H,W=c1.shape[:2]
    def low(a,q):
        for _ in range(q):a=(a[::2,::2]+a[1::2,::2]+a[::2,1::2]+a[1::2,1::2])/4
        return a
    A1,A2=c1[...,3]/255.,c2[...,3]/255.;B1,B2=low(A1,mip),low(A2,mip);s=-np.median(low(A2,4)-low(A1,4))*K/2 if shift is None else shift
    q=(np.arange(n*z)+.5)/z;u,v=np.meshgrid((x+q)/W,(y+q)/H);raw=(tap(B2,u,v)-tap(B1,u,v))*K/2+s;w0=np.clip(.5+raw*(1 if G is None else min(1,G/K)),0,1)
    sy=-ty*m/STEP;a,b,t=u.copy(),v.copy(),np.zeros_like(u);k=1.
    for i in range(STEP+BIS):
        if i>=STEP:k*=.5
        p1,p2=(1-w0)*d1/m,w0*d2/m;e=np.where(t-(p1+p2-tap(h1,a,b)*p1-tap(h2,a,b)*p2)>=0,0. if i<STEP else -k,k);b+=e*sy;t+=e/STEP
    f=lambda a,b:np.clip(.5+(tap(A2,a,b)-tap(A1,a,b))*K/2+s,0,1)[...,None]
    c=f(a,b);fold=(np.diff(b,axis=0)*H*z<0).mean();stretch=(abs(np.diff(b,axis=0)*H*z)<.25).mean();return tap(c1[...,:3],a,b)*(1-c)+tap(c2[...,:3],a,b)*c,fold,stretch
if __name__=='__main__':
    S_=Image.new('RGB',(5*455,len(P)*470));d=ImageDraw.Draw(S_)
    for r,(a,b,K) in enumerate(P):
        for c,(nm_,kw) in enumerate((('mip0 (was)',dict(mip=0)),('mip6',{}),('mip6 G=4',dict(G=4)),('mip6 G=2',dict(G=2)),('mip6 G=1',dict(G=1)))):
            q,fo,st=go(a,b,K,700,600,**kw);S_.paste(Image.fromarray(q.clip(0,255).astype('u1')),(c*455,r*470+16));d.text((c*455,r*470+2),f'{a}+{b} K={K} {nm_} back {fo:.3f} stretched {st:.3f}')
    S_.save('../../live/shots/sus.jpg',quality=92)
