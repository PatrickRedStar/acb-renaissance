"""pom.py: ход луча по карте высот, как в upstream/gfx/walls.h (18 шагов + 4 деления), на процессоре.
view(k, h, tx, ty, ...) рисует кусок стены крупно: z экранных точек на точку карты, взгляд с наклоном tan = (tx, ty)."""
from lib import *
WK={a:int(b) for a,b in re.findall(r'\{\s*0x([0-9a-f]{8})u?,\s*(\d+)',(T.parent/'upstream/gfx/wall_keys.h').read_text())};GAIN,LIMIT,STEP,BIS=1.8,.07,18,4
def tap(m,u,v):
    h,w=m.shape[:2];x,y=u*w-.5,v*h-.5;i,j=np.floor(x).astype(int),np.floor(y).astype(int);fx,fy=x-i,y-j
    if m.ndim==3:fx,fy=fx[...,None],fy[...,None]
    g=lambda a,b:m[(j+a)%h,(i+b)%w];return (g(0,0)*(1-fx)+g(0,1)*fx)*(1-fy)+(g(1,0)*(1-fx)+g(1,1)*fx)*fy
def march(H,u,v,depth,tx,ty):
    m=min(depth*1e-4*GAIN,LIMIT);sx,sy,sz=-tx*m/STEP,-ty*m/STEP,1./STEP;a,b,z=u.copy(),v.copy(),np.zeros_like(u);k=1.
    for q in range(STEP+BIS):
        if q>=STEP:k*=.5
        s=np.where(z-(1-tap(H,a,b))>=0,0. if q<STEP else -k,k);a+=s*sx;b+=s*sy;z+=s*sz
    return a,b
def view(c,H,depth,x,y,n=150,z=4,tx=0.,ty=2.5):
    """c: цвет, H: высоты 0..1; x, y, n в точках карты"""
    h,w=c.shape[:2];g=(np.arange(n*z)+.5)/z;u,v=np.meshgrid((x+g)/w,(y+g)/h);a,b=march(H,u,v,depth,tx,ty);return tap(c[...,:3],a,b)
def view2(k1,k2,w,x,y,n=150,z=4,tx=0.,ty=2.5,lx=1.,k_=8.,how='now',mip=3):
    """Двухслойная стена: k1 камень, k2 штукатурка; w сдвиг веса, k_ контраст смеси по альфам, lx повтор второй карты.
    how: 'now' вес для глубины берётся один раз в несдвинутой точке (как в шейдере), 'soft' там же, но из уровня mip альфы, 'march' заново на каждом шаге (верно, но дорого)."""
    c1,c2,h1,h2=[lev(path(k)).astype('f4') for k in(k1,k2,'w_'+k1,'w_'+k2)];h1,h2=[q[...,0]/255. for q in(h1,h2)];d1=min(WK[k1]*1e-4*GAIN,LIMIT);d2=min(WK[k2]*1e-4*GAIN,LIMIT)/lx;m=max(d1,d2);H,W=c1.shape[:2]
    def low(a):
        for _ in range(mip):a=(a[::2,::2]+a[1::2,::2]+a[::2,1::2]+a[1::2,1::2])/4
        return a
    A1,A2=[c[...,3]/255. for c in(c1,c2)];B1,B2=(low(A1),low(A2)) if how=='soft' else (A1,A2);wt=lambda P,Q,a,b:np.clip((tap(Q,a*lx,b*lx)-tap(P,a,b))*k_+w,0,1)
    q=(np.arange(n*z)+.5)/z;u,v=np.meshgrid((x+q)/W,(y+q)/H);w0=wt(B1,B2,u,v);sx,sy=-tx*m/STEP,-ty*m/STEP;a,b,t=u.copy(),v.copy(),np.zeros_like(u);k=1.
    for i in range(STEP+BIS):
        if i>=STEP:k*=.5
        if how=='march':w0=wt(A1,A2,a,b)
        p1,p2=(1-w0)*d1/m,w0*d2/m;s=np.where(t-(p1+p2-tap(h1,a,b)*p1-tap(h2,a*lx,b*lx)*p2)>=0,0. if i<STEP else -k,k);a+=s*sx;b+=s*sy;t+=s/STEP
    c=wt(A1,A2,a,b)[...,None];return tap(c1[...,:3],a,b)*(1-c)+tap(c2[...,:3],a*lx,b*lx)*c,c
