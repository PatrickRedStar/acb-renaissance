"""seamstep.py FAMILY...  does seamless() add a step? For each painted tile (atlas 0): soft step across the border over the usual
step inside, worst of both directions, 1 = no seam. painting | after the repo's seamless | after the band version | shipped map"""
from review import *
def band(a,part=.06,b=.02):
    """seamless() of redraw.py, but the step is the median of a band at each side, not one row: a thread or a joint on the very edge is not a step."""
    for axis in (0,1):
        a=np.moveaxis(a,axis,0).copy();n=len(a);k=max(2,int(n*part));q=max(2,int(n*b));ramp=(1-np.arange(k)/k)[:,None,None]
        gap=(np.median(a[:q],0)-np.median(a[-q:],0))/2;f=np.exp(-(np.fft.rfftfreq(len(gap))*40)**2)[:,None]
        gap=np.fft.irfft(np.fft.rfft(gap,axis=0)*f,len(gap),axis=0);a[:k]-=gap*ramp;a[-k:]+=(gap*ramp)[::-1];a=np.moveaxis(a,0,axis)
    return a
def step(a):
    l=a@np.array([.3,.59,.11]);o=[]
    for x in(l,l.T):
        x=np.stack([R.np.convolve(np.r_[r[-20:],r,r[:20]],np.ones(41)/41,'valid') for r in x]);n=len(x);b=6
        s=lambda i:np.abs(x[np.arange(i,i+b)%n].mean(0)-x[np.arange(i-b,i)%n].mean(0)).mean()
        o.append(s(0)/np.median([s(i) for i in range(60,n-60,23)]))
    return max(o)
if __name__=='__main__':
    for f in sys.argv[1:]:
        for k,v in json.loads((F/f/'spec.json').read_text()).items():
            p=F/f/k/'new.png'
            if v.get('atlas') or not p.exists():continue
            a=np.asarray(Image.open(p).convert('RGB').resize((1024,1024),3)).astype(float);m=F/f/'maps'/(k+'.tex')
            r=[step(a),step(R.seamless(a)),step(band(a))]
            if m.exists():r.append(step(R.fit(R.read(m)[0][...,:3].astype(float),1024,1024)))
            print(f,k,' '.join('%.1f'%x for x in r),'ADDED' if r[1]>max(r[0],1.3)*1.15 else '',flush=True)
