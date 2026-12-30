"""fix.py KEY...: takes a listed map back to the game's saturation, slow variation, p95 and mean brightness. Shapes, grain, cracks and hue stay.
Base: the newest map (accepted2, else build11), kept in src/. Writes accepted2/maps by rename."""
import sys;from pathlib import Path
C=Path(__file__).resolve().parent;sys.path.insert(0,str(C))
from audit import *
import clean,clean2,shutil,os
clean.OUT=F/'accepted2/maps'
def calm(c,old,v,satf=1.,slowf=1.04,top=1.0,tone=1.,p99=False,back=1.):
    """c, old: display colours; v: visible texels; tone: extra linear gain of the mean"""
    o=stat(old,v);first=c;mean0=float((tolin(c)@L)[v].mean());h,w=v.shape
    up=lambda b:np.asarray(Image.fromarray(np.pad(b,2,mode='wrap').astype('f4')).resize((w+4*(w//b.shape[1]),h+4*(h//b.shape[0])),2))[2*(h//b.shape[0]):,2*(w//b.shape[1]):][:h,:w]
    goal=min(mean0,o[0])*tone if tone<=1. else o[0]*tone
    s0=clean2.sharp(c)[0]*back
    if sat(c,v)>o[3]*1.04:a,b=c[v].mean(0).clip(1),old[v].mean(0).clip(1);c=c*((b/b.sum())/(a/a.sum()))**.7     # most of the way to the game's own hue
    for turn in range(5):
        if turn:     # fine detail lost with the highlights comes back on the dark side: pores, cracks, joints
            r=s0/clean2.sharp(c)[0]
            if r>1.01:y=c@W;d=y-R.blur(y,2.*max(h,w)/2048);a=min(2.2*(r-1),.6);c=(c*((y+a*np.where(d<0,d,.25*d)).clip(1)/y.clip(1))[...,None]).clip(0,255)
        q=sat(c,v)
        if q>o[3]*satf:y=(c@W)[...,None];c=y+(c-y)*(o[3]*satf/q)
        q=slow(c,v)
        if q>o[4]*slowf:
            k=1-max(o[4],.5)*slowf/q
            b,_=low(c,v);c=np.stack([c[...,i]-(up(b[...,i])-c[...,i][v].mean())*k for i in range(3)],2)
        c=c.clip(0,255);Y=(tolin(c)@L).clip(1e-5);mu=Y[v].mean()
        Y2=Y*(goal/mu);lim=o[1]*top
        if np.percentile(Y2[v],95)>lim:     # bright patches come down as a whole, the grain on them stays; what is left over is taken from the whole map
            u=5.*max(h,w)/2048;wv=np.maximum(R.blur(v.astype(float),u),1e-3);B=(R.blur(np.where(v,Y2,0.),u)/wv).clip(1e-5);x,z=.6,1.
            for _ in range(7):
                g=(x+z)/2;t=Y2*np.where(B>goal,(B/goal)**(g-1),1.);t=t*(goal/t[v].mean());x,z=(g,z) if np.percentile(t[v],95)<=lim else (x,g)
            t=Y2*np.where(B>goal,(B/goal)**(x-1),1.);t=t*(goal/t[v].mean());Y2=t*min(1.,lim/np.percentile(t[v],95));goal=float(Y2[v].mean())
        if p99:     # white flakes and crumbs: a soft shoulder that ends at the game's p99
            z=o[2];k0=min(max(o[1],.8*z),.93*z);Y2=np.where(Y2>k0,k0+(z-k0)*np.tanh((Y2-k0)/(z-k0)),Y2)
        c=(c*((Y2/Y)**(1/2.2))[...,None]).clip(0,255)
    return np.where(v[...,None],c,first)
def work(k):
    s=C/'src'/f'{k}.tex';b=F/'accepted2/maps'/s.name
    if not s.exists():shutil.copyfile(b if b.exists() else T/'build11/maps'/s.name,s)
    g=G/s.name;o=R.read(g)[0].astype(float);n=R.read(s)[0].astype(float);v=mask(k,o);c=n[...,:3];old=o[...,:3];r=calm(c,old,v,satf=1.,top=float(os.environ.get("TOP",1)),tone=TONE.get(k,1.));write_(k,r,n[...,3:],g)
    for _ in range(3):     # what the DXT steps still add
        q=sat(R.read(clean.OUT/s.name)[0][...,:3].astype(float),v);z=max(stat(old,v)[3],.01)
        if q<=z*1.03:break
        y=(r@W)[...,None];r=np.where(v[...,None],y+(r-y)*max(z/q,.7),r).clip(0,255);write_(k,r,n[...,3:],g)
    e=R.read(b)[0][...,:3].astype(float);a0,a1,a2=stat(old,v),stat(c,v),stat(e,v);s0,s1,s2=[clean2.sharp(x)[0] for x in(old,c,e)]
    return k,name[k],over(a0,a1)[0] or '-',over(a0,a2)[0] or 'ok',a0,a1,a2,(s0,s1,s2)
def write_(k,c,alpha,g):
    """as clean.write, but every level gets a random shift of half a colour step per 4x4 block: DXT keeps red and blue in steps of 8, so a calm surface
    snapped to one step and the whole map turned warmer (up to 25 % more colour), the small levels seen from afar too"""
    o=g.read_bytes();x5=o[12:16]==b'DXT5';f=clean.OUT/(g.name+'.tmp');lv=R.mips(np.concatenate([c,alpha],2))[:struct.unpack('<4I',o[4:20])[3]];z=np.random.default_rng(int(k,16));out=[]
    for a in lv:
        h,w=a.shape[:2];a=a.astype(float).copy()
        if min(h,w)>=4:
            n=z.uniform(-.5,.5,(h//4,w//4,2)).repeat(4,0).repeat(4,1);b=a[...,:3]@W;b=b.reshape(h//4,4,w//4,4);t=(1-(b.max((1,3))-b.min((1,3)))/60).clip(.8,1).repeat(4,0).repeat(4,1)
            a[...,0]+=n[...,0]*8.2*t;a[...,2]+=n[...,1]*8.2*t;a[...,:3]=np.where(a[...,:3].max(2,keepdims=True)<9,0,a[...,:3]) if (lv[0][...,:3].max(2)<2).mean()>.02 else a[...,:3]
        out.append(a.clip(0,255))
    R.encode(T/'pack',f,'bc3' if x5 else 'bc1',out);q=f.read_bytes();assert len(q)==len(o) and q[:20]==o[:20],k
    if x5:
        y=np.frombuffer(q,np.uint8,offset=20).reshape(-1,16).copy();y[:,:8]=np.frombuffer(o,np.uint8,offset=20).reshape(-1,16)[:,:8];f.write_bytes(o[:20]+y.tobytes())
    os.replace(f,clean.OUT/g.name)
TONE=json.loads((C/'tone.json').read_text()) if (C/'tone.json').exists() else {}
if __name__=='__main__':
    new=not (C/'fix.tsv').exists()
    with ProcessPoolExecutor(int(os.environ.get("JOBS",2))) as e,open(C/'fix.tsv','a') as f:
        if new:f.write('key\tname\twas\tnow\t'+'\t'.join(f'{m} {w}' for m in('mean','p95','p99','sat','slow') for w in('game','before','after'))+'\tsharp game\tbefore\tafter\n')
        for k,n,x,y,a,b,c,s in e.map(work,sys.argv[1:]):f.write('\t'.join([k,n,x,y]+['%.4g'%q for t in zip(a,b,c) for q in t]+['%.2f'%q for q in s])+'\n');f.flush()
