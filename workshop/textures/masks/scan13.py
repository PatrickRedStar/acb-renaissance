from sim import *
from concurrent.futures import ProcessPoolExecutor
import struct
I=G.parent/'gfx_r01'
def grid(a):
    """share of edge energy on the 4 px block grid against the share expected (1 = no blocks)"""
    a=a.astype(float);e=0;t=0
    for x in(np.abs(np.diff(a,axis=0)),np.abs(np.diff(a,axis=1)).T):
        s=[(x[i::4]**2).sum()/max(x[i::4].size,1) for i in range(4)];e+=s[3];t+=sum(s)/4
    return e/t if t>0 else 1.
def one(p):
    b=p.read_bytes();k=p.stem;w,h,fm,m=struct.unpack('<4I',b[4:20]);f4=b[12:16];g=G/p.name;ins=I/p.name
    same=ins.exists() and ins.read_bytes()==b;o=g.read_bytes() if g.exists() else b''
    hdr=o[:20]==b[:20] and len(o)==len(b);nm=name.get(k.removeprefix('w_'),'?')
    if k.startswith('w_'):
        a=np.asarray(R.read(p)[0]);a=a[...,0] if a.ndim==3 else a;return k,nm,'height',same,hdr,'-',len(np.unique(a)),round(grid(a),3),'-'
    if f4 not in(b'DXT5',b'DXT3',b'DXT1'):return k,nm,'other',same,hdr,'-','-','-','-'
    kind='normal' if 'Normal' in nm else 'colour'
    if kind=='normal':return k,nm,kind,same,hdr,'-','-','-','-'
    if f4==b'DXT1':
        def cut(x):
            q=np.frombuffer(x,np.uint8,offset=20).reshape(-1,8);c=q[:,:4].copy().view('<u2');z=q[:,4:].copy().view('<u4')[:,0];t=c[:,0]<=c[:,1]
            return np.where(t,z&(z>>1)&0x55555555,0)
        if not hdr:return k,nm,'DXT1',same,hdr,'?','-','-','-'
        x,y=cut(b),cut(o);d=int((x!=y).sum());n=int((y>0).sum());return k,nm,'DXT1 '+('mask' if n or (x>0).any() else 'opaque'),same,hdr,d,n,'-','-'
    q=lambda x:np.frombuffer(x,np.uint8,offset=20).reshape(-1,16)[:,:8]
    d=int((q(b)!=q(o)).any(1).sum()) if hdr else '?'
    n=np.asarray(R.read(p)[0])[...,3];go=np.asarray(R.read(g)[0])[...,3] if hdr else n
    return k,nm,f4.decode(),same,hdr,d,'%d-%d'%(n.min(),n.max()),round(grid(n),3),round(grid(go),3)
if __name__=='__main__':
    ps=sorted(B.glob('*.tex'));out=[]
    with ProcessPoolExecutor(2) as e:
        for r in e.map(one,ps,chunksize=8):out.append(r)
    open('scan13.tsv','w').write('key\tname\tkind\tinstalled same\theader\talpha blocks differ\trange/levels\tgrid ours\tgrid game\n'+'\n'.join('\t'.join(map(str,r)) for r in out)+'\n')
    from collections import Counter
    print(len(out),Counter(r[2] for r in out));print('not installed as is',[r[0] for r in out if not r[3]][:20]);print('header differs',[(r[0],r[1]) for r in out if not r[4]][:80])
    print('alpha differs',[r for r in out if r[5] not in('-',0)])
    m=[r for r in out if r[2]=='DXT5' and r[6]!='255-255'];print('masks',len(m),'grid>1.15',sorted([(r[7],r[8],r[0],r[1]) for r in m if r[7]>1.15],reverse=True)[:25])
    print('heights grid>1.1 or few levels',[(r[0],r[1],r[6],r[7]) for r in out if r[2]=='height' and (r[7]>1.1 or r[6]<100)])
