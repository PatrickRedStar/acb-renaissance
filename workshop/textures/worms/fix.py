"""fix.py [OUT]: grass, grass-ground and moss maps without the worm strokes of the redraw.
Grass (329d5179, ad2142e5): a blade was about 12 mm wide in the game, now half that; relief ec862f5e is shrunk the same way, so it still fits the blades, and lies on Ubisoft's own softened humps.
Ground 2d38ef06 and moss 4bb8b548: shapes of the pack map, a clean enlargement of Ubisoft's. Their normals 1f514f3d and 9cb2e8e8: Ubisoft's own, enlarged.
Broad tone (above 1/64 of the map), mean colour, saturation and blend mask always come from the map in use."""
import sys,os,struct;from pathlib import Path
D=Path(__file__).resolve().parent;F=D.parent;sys.path[:0]=[str(F/'calm'),str(D)]
import orig;from importlib.util import spec_from_file_location,module_from_spec
_s=spec_from_file_location('calmfix',F/'calm/fix.py');K=module_from_spec(_s);_s.loader.exec_module(K);globals().update({k:v for k,v in vars(K).items() if not k.startswith('__')})
import clean;D=Path(__file__).resolve().parent;F=D.parent;clean.OUT=Path(sys.argv[1]) if len(sys.argv)>1 else D/'try'
def cur(k):return D/'src'/f'{k}.tex'     # the maps in use on 28.12: textures/fixes/maps for 329d5179 and 4bb8b548 (repaired masks), build14/maps for the rest
def ubi(k):return list(orig.orig([k],orig.N[k][7]).values())[0][5][...,:3].astype(float)
def rgb(p):return R.read(p)[0][...,:3].astype(float)
def box(a,s):h,w=a.shape[:2];return a.reshape(h//s,s,w//s,s,-1).mean((1,3))
def up(a,n):     # periodic enlargement
    s=n//a.shape[0];p=8;q=np.pad(a,((p,p),(p,p),(0,0)),'wrap')
    return np.stack([np.asarray(Image.fromarray(q[...,i].astype('f4')).resize((q.shape[1]*s,)*2,Image.BICUBIC))[p*s:p*s+n,p*s:p*s+n] for i in range(a.shape[2])],2).astype(float)
def low(a,s):q=box(a,16);return up(np.stack([R.blur(q[...,i],s/16) for i in range(3)],2),a.shape[0])
def tone(c,t):   # mean colour and saturation of t
    v=np.ones(c.shape[:2],bool)
    for _ in range(4):
        c=c*(t.reshape(-1,3).mean(0)/c.reshape(-1,3).mean(0));y=(c@W)[...,None];c=(y+(c-y)*min(sat(t,v)/sat(c,v),1.15)).clip(0,255)
    return c
def small(d,s,normal=False):
    """detail s times smaller; two layers, one mirrored, mixed by a soft random mask, so that the smaller tile does not repeat"""
    d=box(d,s);m=d.shape[0];e=np.roll(d,(m//3,m//5),(0,1))[:,::-1]*([-1,1] if normal else 1);z=np.random.default_rng(7).normal(size=(16,16,1));w=(up(z,m*s)*1.5+.5).clip(0,1)
    d,e=[np.tile(x,(s,s,1)) for x in(d,e)];return d*np.sqrt(w)+e*np.sqrt(1-w)
def colour(k):
    p=cur(k);n=R.read(p)[0].astype(float);c=n[...,:3];b=low(c,c.shape[0]//64)
    if k in GRASS:u=up(ubi(k),c.shape[0]);d=.9*small(c-b,2)+.25*((u-low(u,c.shape[0]//64))@W)[...,None]*(b/(b@W)[...,None])
    else:u=rgb(G/p.name);d=u-low(u,c.shape[0]//64)
    r=tone((b+d).clip(0,255),c);write_(k,r,n[...,3:],p);return k
GRASS=('329d5179','ad2142e5')
def soft(t,m):l=np.linalg.norm(t,axis=2,keepdims=True);return t*(m*np.tanh(l/m)/np.maximum(l,1e-6))
def normal(k):
    p=cur(k);c=(rgb(p)-127.5)/127.5;n=c.shape[0];t=up((ubi(k)-127.5)/127.5,n)[...,:2]
    if k=='ec862f5e':t=.7*soft(t,.45)+.55*small(c[...,:2],2,True)
    o=p.read_bytes();f=clean.OUT/(p.name+'.tmp');lv=[]
    for i in range(struct.unpack('<4I',o[4:20])[3]):
        q=max(n>>i,1);x=soft(box(t,n//q),.95);lv.append(np.concatenate([x,np.sqrt(1-(x**2).sum(2,keepdims=True)),np.ones((q,q,1))],2)*127.5+127.5)
    R.encode(T/'pack',f,'bc1',lv);q=f.read_bytes();assert len(q)==len(o) and q[:20]==o[:20],k;os.replace(f,clean.OUT/p.name);return k
def rough(a):return float(np.sqrt((((a-127.5)/127.5)[...,:2]**2).sum(2).mean()))
def check(k):
    """prints old against new and stops on anything the game or the owner would notice"""
    p=cur(k);q=clean.OUT/p.name;a,b=R.read(p)[0].astype(float),R.read(q)[0].astype(float);v=np.ones(a.shape[:2],bool);x,y=p.read_bytes(),q.read_bytes()
    assert len(x)==len(y) and x[:20]==y[:20],k
    if k in NORMALS:print(k,'tilt Ubisoft %.3f was %.3f now %.3f'%(rough(ubi(k)),rough(a),rough(b)));return
    assert np.array_equal(a[...,3],b[...,3]),k+' mask'
    e=lambda t,s:(box(t[...,:3],s)@W).std();s=a.shape[0]//512;m0,m1=a[...,:3].mean((0,1)),b[...,:3].mean((0,1));s0,s1=sat(a[...,:3],v),sat(b[...,:3],v)
    j=lambda t:np.abs(t[0]-t[-1]).mean()/np.abs(np.diff(t,axis=0))[3::4].mean();seam=lambda t:max(j(t[...,:3]),j(t[...,:3].swapaxes(0,1)))     # against the other DXT block borders
    print(k,'mean',m0.round(1),'->',m1.round(1),'sat %.3f -> %.3f'%(s0,s1),'contrast fine %.1f -> %.1f broad %.1f -> %.1f'%(e(a,s),e(b,s),e(a,s*16),e(b,s*16)),'edge step against inner: Ubisoft %.2f, %.2f -> %.2f'%(seam(ubi(k)),seam(a),seam(b)))
    assert np.abs(m0-m1).max()<1.5 and abs(s1/s0-1)<.05 and seam(b)<=max(1.2,seam(a)),k
NORMALS=('ec862f5e','9cb2e8e8','1f514f3d')
if __name__=='__main__':
    clean.OUT.mkdir(exist_ok=True)
    for k in(*GRASS,'2d38ef06','4bb8b548'):colour(k);check(k)
    for k in NORMALS:normal(k);check(k)
