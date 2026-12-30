"""clean2.py [--put] KEY...: as clean.py, but the grain is not made up and not weaker: it is the map's own residual with its phases shuffled
(same spectrum, same histogram, same local strength), so the curls go and the sharpness stays. Writes v2/, with --put accepted2/maps, and only when sharpness is not below the source."""
import clean
from clean import *
V=D/'v2';V.mkdir(exist_ok=True)
def sharp(c):
    """rms brightness slope at full and at half size"""
    f=lambda l:float(np.sqrt((np.diff(l,axis=0,append=l[:1])**2+np.diff(l,axis=1,append=l[:,:1])**2).mean()));l=c@W;h=l[::2,::2]+l[1::2,::2]+l[::2,1::2]+l[1::2,1::2];return f(l),f(h/4)
def grain(t,k):
    """texture synthesis of a stationary field: random phases, then the histogram, three rounds"""
    A=np.abs(np.fft.rfft2(t));z=np.sort(t.ravel());x=np.random.default_rng(int(k,16)).normal(size=t.shape)
    for _ in range(3):
        X=np.fft.rfft2(x);x=np.fft.irfft2(X/np.maximum(np.abs(X),1e-9)*A,t.shape);o=np.empty(x.size,np.int64);o[np.argsort(x.ravel(),kind='stable')]=np.arange(x.size);x=z[o].reshape(t.shape)
    return x
def treat2(c,k,gain=1.,part=.9):
    u=max(c.shape)/2048;l=c@W;im=Image.fromarray(c.clip(0,255).astype(np.uint8));base=np.asarray(im.filter(ImageFilter.MedianFilter(2*round(3.5*u)+1))).astype(float)
    b=c-base;t=b@W;s=np.sqrt(R.blur(t*t,14*u).clip(1e-6));dark=sm((-t/s-1.2)/1.2)
    # real edges stay whole: a step also shows in the median picture, a curl does not
    gy,gx=[np.roll(base@W,-1,i)-np.roll(base@W,1,i) for i in(0,1)];e=np.sqrt(R.blur(gy*gy+gx*gx,2.5*u).clip(1e-6));m=sm((e/np.median(e)-1.5)/1.2);m=np.maximum(m,sm((s/np.median(s)-1.5)/.8))
    w=part*(1-dark)*(1-m);n=(t/s*(1-dark)).clip(-1.6,1.9);n-=n.mean();n/=n.std();g=grain(n,k);s=np.minimum(s,1.25*np.median(s))
    # where w<1 old and new grain add as noise, so the new one takes the missing energy, not the missing amplitude
    return (c-b*w[...,None]+(g*s*gain*np.sqrt(1-(1-w)**2))[...,None]*(c/np.maximum(l,8)[...,None])).clip(0,255)
def kept(a,b):
    """share of the source's real edges (steps of the 7 px median picture) that are still there"""
    f=lambda c:[np.roll(q,-1,i)-np.roll(q,1,i) for q in[R.blur(c@W,1.5)] for i in(0,1)];a,b=f(a),f(b);e=np.hypot(*a);t=e>np.percentile(e,90);return float((a[0]*b[0]+a[1]*b[1])[t].sum()/(e[t]**2).sum())
def work2(a):
    k,put=a;src=R.read(D/'src'/f'{k}.tex')[0].astype(float);c=src[...,:3];s0=sharp(c);gain=.7;x5=G/f'{k}.tex'
    clean.OUT=V
    lo,hi,step=.3,1.7,0
    def go(gain):
        n=treat2(c,k,gain);n*=c.mean((0,1))/n.mean((0,1));write(k,n.clip(0,255),src[...,3:],x5);v=R.read(V/f'{k}.tex')[0][...,:3].astype(float);s1=sharp(v);return v,s1,min(s1[0]/s0[0],s1[1]/s0[1])
    for _ in range(5):     # the weakest grain that keeps the sharpness
        gain=(lo+hi)/2;r=go(gain)[2];lo,hi=(lo,gain) if r>=1.005 else (gain,hi)
    gain=hi;v,s1,r=go(gain)
    ok=r>=1
    if put and ok:os.replace(V/f'{k}.tex',F/'accepted2/maps'/f'{k}.tex')
    o=R.read(F/'accepted2/maps'/f'{k}.tex')[0][...,:3].astype(float) if not put else v
    g0=R.read(x5)[0][...,:3].astype(float)
    return k,name[k],*['%.2f'%x for x in(*sharp(g0),*s0,*sharp(o),*s1)],'%.2f'%gain,'kept %.2f first %.2f'%(kept(c,v),kept(c,R.read(D/'v1'/f'{k}.tex')[0][...,:3].astype(float))),lines(g0),lines(c),lines(v),'ok' if ok else 'BELOW'
if __name__=='__main__':
    a=sys.argv[1:];put='--put' in a;a=[x for x in a if x!='--put']
    print('key name | full/half: game, before, first cleaning, now | gain | bright lines: game before now')
    with ProcessPoolExecutor(2) as e:
        for r in e.map(work2,[(k,put) for k in a]):print(*r,sep='\t',flush=True)
