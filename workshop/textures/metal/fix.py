"""fix.py: the builds core.py cannot finish, run it after fan.py build. d2cd55d6: less ripple and rust, thin laps. efe8183c: light and dark bar edges. 96a07aec, 49329af4: more contrast. 49329af4: normal is half size, so the light preview needs an enlarged copy.
19af8682: DXT1 cut-out, the encoder drops its 1-bit alpha, so blocks with holes are packed again with the old mask."""
import sys,tempfile
sys.path.insert(0,'..');sys.dont_write_bytecode=True
import fan,core
from core import *
HOLD=.55   # strength of the light and dark edges of the grille
def strong(k):   # the grey sheet came out almost flat: the same hammer marks and rust, twice the contrast
    c=np.asarray(Image.open(D/k/'new.png').convert('RGB')).astype(float)
    if k=='d2cd55d6':   # the painter left a worm-like ripple of a few pixels: halve it, keep strong edges (seams, laps, nails)
        b=np.stack([R.blur(c[...,i],3) for i in range(3)],2);d=c-b;e=R.blur(abs(d).mean(2),3)[...,None];c=(b+d*np.clip(e/np.percentile(e,97),.35,1)).clip(0,255)
        g=c.mean(2);q=c-g[...,None];m=q.mean((0,1));c=g[...,None]+m+(q-m)*.6   # rust beside the seams showed the repeat
        H,W=g.shape;r=np.arange(H)[:,None]
        for i,rows in enumerate(((.5,.987),(.2235,.704),(.309,.787),(.248,.724))):   # sheet laps: a thin line, not a step
            x0,x1=int((i/4+.006)*W),int(((i+1)/4-.006)*W)
            for y in rows:
                y=int(y*H);z=g[y-9:y+10,x0:x1].argmin(0)+y-9;z=np.array([np.median(z[max(0,j-12):j+13]) for j in range(len(z))])[None]
                e=np.exp(-((r-z)/7)**4)[...,None];s=c[:,x0:x1];f=(np.roll(s,9,0)+np.roll(s,-9,0)+np.roll(s,12,0)+np.roll(s,-12,0))/4
                c[:,x0:x1]=(s*(1-e)+f*e)*(1-.3*np.exp(-((r-z)/1.3)**2))[...,None]
    if k=='efe8183c':   # climbing hold: light upper faces, dark lower edges, as strong as in the game map
        o=R.read(G/(k+'.tex'))[0];h,w=o.shape[:2];v=(o[...,3]>=96)*1.;c=R.fit(c,w,h)
        soft=lambda z,m,q:np.stack([R.blur(z[...,i]*m,q) for i in range(3)],2)/np.maximum(R.blur(m,q),1e-3)[...,None]
        u=(v>0)&~grow((c.min(2)>110)&grow(v==0,3),1);c=np.where(u[...,None],c,soft(c,u*1.,2.5))   # white of the holes that ran over an edge
        b=soft(c,v,6);a=R.blur(v,1.6);s=np.roll(a,-2,0)-np.roll(a,2,0)+.5*(np.roll(a,-2,1)-np.roll(a,2,1))
        c=(b+(c-b)*1.3)*np.exp(HOLD*s)[...,None];c=(c*50/c[v>0].mean()).clip(0,105)   # below the level that core.py takes for hole colour
    if k in ('96a07aec','49329af4'):m=c.mean((0,1));c=(m+(c-m)*2).clip(0,255)
    return Image.fromarray(c.astype(np.uint8))
core.paint=strong
def preview(k,n):
    with tempfile.TemporaryDirectory(dir='.') as t:
        t=Path(t);w,h=head(G/(k+'.tex'))[:2];(t/'repo').symlink_to(T.parent)
        for d in 'old','maps':
            (t/d).mkdir();shutil.copy(D/d/(k+'.tex'),t/d);shutil.copy(D/'old'/('w_'+k+'.tex'),t/d)
            R.encode(T/'pack',t/d/(n+'.tex'),'bc1',[R.fit(R.read(D/d/(n+'.tex'))[0].astype(float),w,h)])
        subprocess.run([sys.executable,'-IB',str(T/'lit.py'),str(D/'lit'/(k+'.jpg')),k+':'+n],cwd=t,check=True)
def cutout(k):
    f=D/'maps'/(k+'.tex');b=bytearray(f.read_bytes());o=20
    for x,y in zip(fan.levels(G/(k+'.tex')),fan.levels(f)):
        h,w=x.shape[:2]
        for j in range(0,h,4):
            for i in range(0,w,4):
                a=x[j:j+4,i:i+4,3];c=y[j:j+4,i:i+4,:3];hole=a<128
                if hole.any():   # c0<=c1: three colours, index 3 is transparent
                    e=np.zeros((2,3))
                    if not hole.all():v=c[~hole];l=v.sum(1);e=np.stack([v[l.argmin()],v[l.argmax()]])
                    q=sorted(int(r/255*31+.5)<<11|int(g/255*63+.5)<<5|int(u/255*31+.5) for r,g,u in e)
                    p=np.array([[(z>>11)*255/31,(z>>5&63)*255/63,(z&31)*255/31] for z in q]);p=np.stack([p[0],p[1],p.mean(0)])
                    s=((c[:,:,None]-p)**2).sum(3).argmin(2);s[hole]=3;m=np.full((4,4),3);m[:s.shape[0],:s.shape[1]]=s
                    b[o:o+8]=struct.pack('<HHI',*q,sum(int(z)<<2*n for n,z in enumerate(m.flat)))
                o+=8
    f.write_bytes(b)
if __name__=='__main__':
    build('d2cd55d6');fan.check('d2cd55d6')
    build('efe8183c');fan.check('efe8183c')
    build('96a07aec');fan.check('96a07aec')
    try:build('49329af4')
    except subprocess.CalledProcessError:pass   # only the preview fails, the maps are written before it
    preview('49329af4','55050318');(D/'maps/w_49329af4.tex').unlink(missing_ok=True);fan.check('49329af4')
    build('19af8682');cutout('19af8682');fan.check('19af8682')
    for x,y in zip(fan.levels(G/'19af8682.tex'),fan.levels(D/'maps/19af8682.tex')):assert (x[...,3]==y[...,3]).all(),'mask'
