"""wares.py prep|build|look [KEY...]: fan.py plus the parts of the old map which are kept: sign letters, SPQR, the coin, carved faces and beasts."""
import sys
sys.dont_write_bytecode=True;sys.path.insert(0,'..')
import core,fan
from core import *
from PIL import ImageFilter as I
# boxes x0,y0,x1,y1 in map texels
LET={'6ccd2fbd':[(690,115,1710,385),(780,655,1610,784),(835,1165,1530,1305),(635,1690,1805,1828)],'6c814d91':[(800,155,1650,278)]}
COIN=(342,236,124)   # centre and radius in 6c814d91
FIELD=[(226,108,474,357)]   # the square field with the coin
CALM={'788d313d':.78,'3289c50b':.85}   # colour strength: spice and herbs, orange ceiling frame
KEEP=[(425,480,745,955),(30,285,500,800),(765,285,1024,1560),(130,1430,400,1740)]   # f08a7249: mask, griffin, right-hand figures, small beast
def old(k):return R.read(G/(k+'.tex'))[0][...,:3].astype(float)
def disc(h,w,r):y,x=np.mgrid[:h,:w];return np.hypot(x-COIN[0],y-COIN[1])<r
def pil(a,f):return np.asarray(Image.fromarray(a.clip(0,255).astype(np.uint8)).filter(f)).astype(float)
def soft(m,s):return pil(m*255.,I.GaussianBlur(s))/255   # 0..1 mask
def letters(k,o):
    l=o.mean(2);d=(l-pil(l,I.GaussianBlur(40))>24)*boxes(l.shape,LET[k])
    d=pil(d*255.,I.MedianFilter(7))   # drops thin scratches of the old wood
    return soft(pil(d,I.MaxFilter(11))/255,1.5)[...,None]
def boxes(shape,bs):
    m=np.zeros(shape)
    for x0,y0,x1,y1 in bs:m[y0:y1,x0:x1]=1
    return m
RAMP=np.array([(0,0,0),(34,23,12),(90,62,28),(152,111,52),(212,170,94),(248,218,152)],float)   # old worn gold, dark to light
def gold(c,o,vis,mix):
    """f08a7249: one old gold with the brightness spread of the old map. The red bands keep their paint, black spill stays black for core.build."""
    y=np.arange(len(c));w=np.array([.3,.59,.11]);z=vis&~(((y>168)&(y<282)|(y>1948))[:,None])&(c.max(2)>=26)
    l,g=c@w,o@w;q=np.linspace(0,100,65);t=np.interp(l,np.percentile(l[z],q)+np.arange(65)*1e-3,np.percentile(g[z],q)) if c is not o else l
    n=np.stack([np.interp(t,RAMP@w,RAMP[:,i]) for i in range(3)],2)*mix+(1-mix)*c*(t/np.maximum(l,1))[...,None]
    n*=np.maximum(1,28/np.maximum(n.max(2),1))[...,None]   # deep shadow, but not taken for a hole
    return np.where(z[...,None],n,c)
def paint0(k):
    im=Image.open(D/k/'new.png').convert('RGB')
    if k in CALM:return Image.blend(im.convert('L').convert('RGB'),im,CALM[k])
    if k not in (*LET,'c906592f','f08a7249'):return im
    o=old(k);h,w=o.shape[:2];c=np.asarray(im.resize((w,h),3)).astype(float)
    if k in LET:m=letters(k,o)
    if k=='6c814d91':m=np.maximum(m,soft(boxes((h,w),FIELD),3)[...,None])
    if k=='f08a7249':m=boxes((h,w),KEEP)[...,None]
    if k=='c906592f':
        l=o.mean(2);q=np.clip(l/pil(l,I.GaussianBlur(30)),.35,1.6);m=soft(boxes((h,w),[(58,1430,222,2012)]),4)
        # only the carved strokes, not the old grain
        m*=soft(pil((np.abs(pil(q*100,I.GaussianBlur(1))/100-1)>.14)*255.,I.MaxFilter(7))/255,1.5);c*=(1+(q-1)*m)[...,None]
        z=np.s_[1345:1925,276:];c[z]=c[z]*.55+.45*c[z].mean(2,keepdims=True)*np.array([.95,1.01,1.04])   # basin tiles: blue-grey as in the game
    else:
        if k=='f08a7249':v=R.read(G/(k+'.tex'))[0][...,3]>=96;c=gold(c,o,v&(m[...,0]<.5),.8);e=np.maximum(o,(28,20,11));o=gold(e,e,v,.8)
        c=c*(1-m)+o*m
    return Image.fromarray((c+.5).clip(0,255).astype(np.uint8))
def sq(a):return R.fit(a[...,None].astype(float),1024,1024)[...,0]
def band(l,v):
    """Detail at the scale of edges and their shadows (as in ../holds.py), visible texels only."""
    f=lambda s:R.blur(l*v,s)/np.maximum(R.blur(v,s),1e-3)
    return f(5)-f(40)
def relief(k,c):
    """Old and new edge contrast plus the old band, all on 1024x1024."""
    a=R.read(G/(k+'.tex'))[0];v=np.ones(a.shape[:2]) if M[k][5] is None else (a[...,3]>=96)*1.
    w=np.array([.299,.587,.114]);v=sq(v);b=band(sq(a[...,:3]@w),v);n=band(sq(c@w),v);z=v>.5
    return b,n,z
def paint(k):
    """Climbing holds must stay readable: where edges came out weaker than in the game map, the old light rims and shadows are added back in place."""
    h,w=head(G/(k+'.tex'))[1::-1];c=np.asarray(paint0(k).resize((w,h),3)).astype(float)
    if k=='788d313d':return Image.fromarray(c.astype(np.uint8))   # heaps of food moved a little: old shadows would not fit
    if k=='0459d741':   # bars: light upper rim, shadow along the lower edge; the map is stored upside down
        v=R.read(G/(k+'.tex'))[0][...,3]>=96;f=np.ones((h,w))
        for i in range(1,8):f+=(v&~np.roll(v,-i,0))*.13;f-=(v&~np.roll(v,i,0))*.1
        c*=f[...,None]
    b,n,z=relief(k,c);goal=b[z].std()*(1.16 if k=='f08a7249' else 1.03);a=0.
    while (n+a*b)[z].std()<goal and a<1.2:a+=.05
    if a:
        l=sq(c@np.array([.299,.587,.114]));q=np.clip(1+a*b/np.maximum(R.blur(l,5),20),.35,1.8);c*=R.fit(q[...,None],w,h)
        c[c.max(2)<27]=(27,20,12) if k=='f08a7249' else c[c.max(2)<27]
    print(k,'edges game %.1f, painted %.1f, now %.1f'%(b[z].std(),n[z].std(),relief(k,c)[1][z].std()),flush=True)
    return Image.fromarray((c+.5).clip(0,255).astype(np.uint8))
core.paint=paint
class Sub:   # lit.py cannot light a colour map with a smaller normal: show plain colour instead, so that the header checks still run
    @staticmethod
    def run(cmd,**kw):
        k,n=cmd[-1].split(':')
        if head(D/'old'/(n+'.tex'))[:2]==head(D/'old'/(k+'.tex'))[:2]:return subprocess.run(cmd,**kw)
        S=Image.new('RGB',(910,1820))
        for i,p in enumerate(('old','maps')):S.paste(Image.fromarray(R.read(D/p/(k+'.tex'))[0][:900,:900,:3]),(0,i*910))
        S.save(D/cmd[-2],quality=92)
core.subprocess=Sub
def prep(ks):
    fan.prep(ks)
    for k in ks:
        if k not in ('f08a7249','6c814d91'):continue
        o=Image.open(D/k/'old.png');c=np.asarray(o).copy();w,h=head(G/(k+'.tex'))[:2]
        if k=='f08a7249':m=boxes((h,w),KEEP)>0;v=0
        else:m=disc(h,w,COIN[2]-8);v=(98,86,58)
        c[np.asarray(Image.fromarray(m).resize(o.size,0))]=v;Image.fromarray(c).save(D/k/'old.png')
if __name__=='__main__':
    ks=sys.argv[2:] or list(M)
    if sys.argv[1]=='look':
        for k in ks:paint(k).save(D/k/'look.png')
    else:sys.exit({'prep':prep,'build':fan.make}[sys.argv[1]](ks))
