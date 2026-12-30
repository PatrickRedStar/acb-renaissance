"""fix.py [KEY...]: smooth blend masks. The HD pack enlarged the alpha of the game's maps in steps (one flat 4x4 block per original texel), and the two-layer
shader cuts it with a hard threshold (scale up to 32), so borders came out as stairs. New alpha = Ubisoft's own alpha, bicubic, every mip; colour blocks stay bit for bit."""
import sys,io,json,struct;from pathlib import Path
D=Path(__file__).resolve().parent;F=D.parent;T=F.parent;sys.dont_write_bytecode=True;args=sys.argv[1:];sys.argv=['x']
sys.path[:0]=[str(F/'rings'),str(T.parent/'upstream/ai_textures')]
from scan import R,G,name
from forge import entries;from datafile import chunks;import repack as Q
import numpy as np;from PIL import Image
GAME=G.parent;SRC=T/'build13/maps';OUT=D/'maps';N=json.load(open(T/'night/names.json'))
def originals(keys):
    out={}
    for fo in sorted({N[k][7] for k in keys}):
        want={N[k][0].encode():k for k in keys if N[k][7]==fo};f,e,_=entries(str(GAME/fo))
        for o,i,s in e:
            f.seek(o);raw=f.read(0x1b8+s)
            if raw[:8]!=b'FILEDATA':continue
            c=chunks(raw)
            if len(c)<2:continue
            h,d=c[0][1],c[1][1];q=0
            for k in range(struct.unpack_from('<H',h)[0]):
                sz,=struct.unpack_from('<I',h,6+10*k);t,_,nl=struct.unpack_from('<III',d,q);n=d[q+12:q+12+nl]
                if t==0xa2b7e917 and n in want:
                    r=d[q:q+sz];b,w,y,fm,m,z=Q.parse(r);out.setdefault(want[n],[]).append(np.asarray(Image.open(io.BytesIO(Q.dds(w,y,m,Q.FOURCC[fm],r[b+Q.D:b+Q.D+z]))).convert('RGBA'))[...,3])
                q+=sz
    return out
def size(a,w,h):
    """bicubic up (the map repeats), box down"""
    H,W=a.shape
    if w<=W:return a.astype(float).reshape(h,H//h,w,W//w).mean((1,3)) if h and H%h==0 and W%w==0 else np.asarray(Image.fromarray(a.astype('f4')).resize((w,h),Image.BOX)).astype(float)
    p=8;q=np.pad(a,p,'wrap').astype('f4');s=w//W;v=np.asarray(Image.fromarray(q).resize(((W+2*p)*s,(H+2*p)*s),Image.BICUBIC));return v[p*s:p*s+h,p*s:p*s+w].astype(float).clip(0,255)
def alpha(a):
    """DXT5 alpha blocks, 8 levels between the block's minimum and maximum"""
    h,w=a.shape;a=np.pad(a,((0,-h%4),(0,-w%4)),'edge');h,w=a.shape;b=a.reshape(h//4,4,w//4,4).transpose(0,2,1,3).reshape(-1,16)
    hi=np.round(b.max(1)).astype(np.uint8);lo=np.round(b.min(1)).astype(np.uint8);d=np.maximum(hi.astype(float)-lo,1)[:,None]
    n=np.round((hi[:,None]-b)/d*7).clip(0,7).astype(np.uint64);n=np.where(n==0,0,np.where(n==7,1,n+1)).astype(np.uint64);n[hi==lo]=0
    bits=(n<<(3*np.arange(16,dtype=np.uint64))).sum(1,dtype=np.uint64);o=np.zeros((len(b),8),np.uint8);o[:,0]=hi;o[:,1]=lo;o[:,2:]=bits[:,None].view(np.uint8).reshape(-1,8)[:,:6];return o
def grid(a):
    e=t=0
    for x in(np.abs(np.diff(a,axis=0)),np.abs(np.diff(a,axis=1)).T):s=[(x[i::4]**2).sum()/max(x[i::4].size,1) for i in range(4)];e+=s[3];t+=sum(s)/4
    return e/t if t else 1.
if __name__=='__main__':
    scale=json.load(open(D/'multi.json'));dxt5=lambda k:(SRC/f'{k}.tex').exists() and (SRC/f'{k}.tex').open('rb').read(16)[12:]==b'DXT5'
    ks=args or [k for k in sorted(scale) if dxt5(k) and not any(x in name[k] for x in('Roots','Alpha','Veg'))];A=originals(ks);rows=['key\tname\tscale\toriginal\tours\tgrid before\tafter\trms to original before\tafter\tresult']
    for k in ks:
        b=(SRC/f'{k}.tex').read_bytes();w,h,_,m=struct.unpack('<4I',b[4:20]);old=R.read(SRC/f'{k}.tex')[0][...,3].astype(float)
        if old.std()<1:rows.append(f'{k}\t{name[k]}\t{scale.get(k)}\t-\t{w}x{h}\t-\t-\t-\t-\tflat alpha, left');continue
        r=lambda x,a:float(np.sqrt(((size(x,a.shape[1],a.shape[0])-a)**2).mean()));c=[a for a in A.get(k,[]) if w%a.shape[1]==0 and w*a.shape[0]==h*a.shape[1]]
        a=min(c,key=lambda a:r(old,a),default=None)
        if a is None or r(old,a)>10:rows.append(f'{k}\t{name[k]}\t{scale.get(k)}\t{None if a is None else a.shape}\t{w}x{h}\t{grid(old):.2f}\t-\t{-1 if a is None else r(old,a):.1f}\t-\tno matching original, left');continue
        z=bytearray(b);o=20
        for i in range(m):
            x,y=max(w>>i,1),max(h>>i,1);n=((x+3)//4)*((y+3)//4);v=np.frombuffer(z,np.uint8,n*16,o).reshape(-1,16).copy();v[:,:8]=alpha(size(a,x,y));z[o:o+n*16]=v.tobytes();o+=n*16
        assert o==len(b);t=OUT/f'{k}.tmp';t.write_bytes(z);t.replace(OUT/f'{k}.tex');new=R.read(OUT/f'{k}.tex')[0][...,3].astype(float)
        c0,c1=(np.frombuffer(q,np.uint8,offset=20).reshape(-1,16)[:,8:] for q in(b,bytes(z)));assert len(z)==len(b) and z[:20]==b[:20] and (c0==c1).all()
        rows.append(f'{k}\t{name[k]}\t{scale.get(k)}\t{a.shape[1]}x{a.shape[0]}\t{w}x{h}\t{grid(old):.2f}\t{grid(new):.2f}\t{r(old,a):.1f}\t{r(new,a):.1f}\twritten')
    (D/'fix.tsv').write_text('\n'.join(rows)+'\n');print('\n'.join(rows))
