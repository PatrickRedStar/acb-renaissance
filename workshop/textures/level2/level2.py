"""level2.py KEY...: as level.py, but in linear light, which is what holds/contrast.py (and the lamp in the game) sees: every strip of an atlas gets the game's brightness back.
Starts from src/ (the map before), writes accepted2/maps by rename."""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path[:0]=[str(D.parent/'rings'),str(D.parent/'level')]
import clean
from clean import *
D=Path(__file__).resolve().parent;L=np.array([.2126,.7152,.0722]);lin=lambda a:(a/255)**2.2@L
def level(k,c,old,vis):
    f=lambda a,s:R.blur(np.where(vis,lin(a),0.),s)/np.maximum(R.blur(vis.astype(float),s),1e-3)
    start=c
    for s in((max(c.shape)/40,) if k in WALLS else (max(c.shape)/60,max(c.shape)/200,max(c.shape)/200)):
        g=((f(old,s)+.002)/(f(c,s)+.002)).clip(.3,3.)**(1/2.2);c=(c*g[...,None]).clip(0,255)
    if k in BANDS:   # an edge strip can be 8 px high: 2.5 px across, long along the band
        H,V=c.shape[:2];y,x=np.fft.fftfreq(H)[:,None],np.fft.rfftfreq(V)[None];w=np.exp(-2*np.pi**2*((2.5*y)**2+(BANDS[k]*x)**2));f=lambda a:np.fft.irfft2(np.fft.rfft2(np.where(vis,lin(a),0.))*w,(H,V))/np.maximum(np.fft.irfft2(np.fft.rfft2(vis.astype(float))*w,(H,V)),1e-3)
        for _ in range(2):c=(c*(((f(old).clip(0)+.002)/(f(c).clip(0)+.002)).clip(.4,2.5)**(1/2.2))[...,None]).clip(0,255)
    return np.where(vis[...,None],c,start)   # under a hole the colour stays
BANDS={**dict.fromkeys('0567e7f1 b1ac1478 008d08d7 9f798707 8e294ee9 3d35fdda 8737c7d1 f1349b86'.split(),80),'469065ea':6,'b662d5f2':6}   # px along the band; short where the pieces are small
HOLES={'c972dd49','2664fb97'}   # elsewhere the alpha is the gloss of glass or metal, not a hole
WALLS={'1edf6f5a':1.}   # a repeating wall: only the broad patches, no strips
if __name__=='__main__':
    (D/'src').mkdir(exist_ok=True)
    for k in sys.argv[1:]:
        s=D/'src'/f'{k}.tex';g=G/f'{k}.tex'
        if not s.exists():s.write_bytes(best(k).read_bytes())
        o,_=R.read(g);b=R.read(s)[0].astype(float);x5=g.open('rb').read(20)[12:16]==b'DXT5';v=o[...,3]>=96;vis=v if k in HOLES else np.ones(v.shape,bool);old=o[...,:3].astype(float);c=level(k,b[...,:3],old,vis)
        write(k,c,b[...,3:],g);print(k,name[k],'linear mean game %.4f was %.4f now %.4f'%tuple(lin(x)[vis].mean() for x in(old,b[...,:3],c)),flush=True)
