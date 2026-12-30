"""calmtrial.py KEY...: bold trial -> calm trial. Same drawing, cracks, pores, moss and relief; differences between stones, saturation, p95 and p99 as in the game."""
import sys;from pathlib import Path
C=Path(__file__).resolve().parent;sys.path.insert(0,str(C))
from fix import *
import shutil
clean.OUT=C/'maps'
WIN={'0b0e13b5':5,'f3b755f5':13};NRM={'2b8ea71f':'92030ac5','f3b755f5':'a0e48ae6','0b0e13b5':'f24cd70c','f85e39d8':'47753c95','fc1f7b74':'c3e1033c'}
DET={'f3b755f5':1.,'f85e39d8':.55,'0b0e13b5':.7}
HUE={'f3b755f5':.25}
TON={'0b0e13b5':1.,'f3b755f5':1.}
if (C/'trialtone.json').exists():TON.update(json.loads((C/'trialtone.json').read_text()))
def base(c,win):
    """colour of each stone: median at 1/4 size keeps the step from stone to stone and drops joints, pores and cracks"""
    h,w=c.shape[:2];q=Image.fromarray(c.clip(0,255).astype(np.uint8)).resize((w//4,h//4),4);r=win//2
    q=Image.fromarray(np.pad(np.asarray(q),((2*r,)*2,(2*r,)*2,(0,0)),mode='wrap')).filter(ImageFilter.MedianFilter(win)).filter(ImageFilter.MedianFilter(win));q=np.asarray(q)[2*r:-2*r,2*r:-2*r].astype('f4')
    p=np.pad(q,((2,2),(2,2),(0,0)),mode='wrap');return np.stack([np.asarray(Image.fromarray(p[...,i]).resize((w+16,h+16),2))[8:-8,8:-8] for i in range(3)],2).astype(float)
def spread(b):y=b@W;return float(np.sqrt(y.var()+(b-y[...,None]).reshape(-1,3).var(0).sum()))
def chroma(c):y=c@W;return np.abs(c-y[...,None]).sum(2)/np.maximum(y,12)
def trial(k):
    g=G/f'{k}.tex';o=R.read(g)[0].astype(float);old=o[...,:3];c=R.read(F/'bold/maps'/g.name)[0][...,:3].astype(float);v=np.ones(c.shape[:2],bool);win=WIN.get(k,11);s0=slow(c,v)
    bo=spread(base(old,win));b=base(c,win);f=min(1.,bo/spread(b));m=c.mean((0,1));c=m+(b-m)*f+(c-b)*DET.get(k,.75)     # the detail itself a little softer in contrast: pores dark, not black
    y=(c.clip(1,255)@W)[...,None];q=c.clip(1,255)/y;q0=q.mean((0,1));c=y*(q0+(q-q0)*HUE.get(k,.7))     # stones of one family of colour
    t=old.mean((0,1));a=c.mean((0,1));c=c.clip(1,255)*((.15*a/a.sum()+.85*t/t.sum())/(a/a.sum()))     # the game's own tone
    for _ in range(3):     # strong single colours (brick red, orange) end where the game's strongest ones do
        q,z=chroma(c),np.percentile(chroma(old),97);k0=.55*z;n=np.where(q>k0,k0+(z*1.05-k0)*np.tanh((q-k0)/(z*1.05-k0)),q);y=(c@W)[...,None];c=y+(c-y)*(n/np.maximum(q,1e-6))[...,None]
    c=calm(c,old,v,satf=.97,slowf=1.,tone=TON.get(k,1.),p99=True,back=0.);write_(k,c,o[...,3:],g)
    e=R.read(C/'maps'/g.name)[0][...,:3].astype(float);print(k,'stone differences: factor %.2f'%f,'| spread stone to stone game %.1f bold %.1f calm %.1f'%(bo,spread(b),spread(base(e,win))))
    cu=R.read(T/'build11/maps'/g.name)[0][...,:3].astype(float);bd=R.read(F/'bold/maps'/g.name)[0][...,:3].astype(float)
    for w,x in(('game',old),('build11',cu),('bold',bd),('calm',e)):q=stat(x,v);print('   %-8s mean %.3f p95 %.3f p99 %.3f sat %.3f slow %.1f | sharp %.1f %.1f'%(w,*q,*clean2.sharp(x)),flush=True)
    for n in(NRM.get(k),'w_'+k):
        if n and (F/'bold/maps'/f'{n}.tex').exists():shutil.copyfile(F/'bold/maps'/f'{n}.tex',C/'maps'/f'{n}.tex')
if __name__=='__main__':
    for k in sys.argv[1:]:trial(k)
