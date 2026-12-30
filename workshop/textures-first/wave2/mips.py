"""mips.py: visible mean brightness per mip, game map against new map, and exact alpha check for DXT5 maps."""
import sys,io,struct;sys.dont_write_bytecode=True
from build import *
def lev(p):
    b=p.read_bytes();w,h,c,n=head(p);o=20;s=16 if struct.pack('<I',c)==b'DXT5' else 8;cc=struct.pack('<I',c)
    for l in range(n):
        z=max(1,(w+3)//4)*max(1,(h+3)//4)*s
        dds=struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,cc,0,0,0,0,0,0x1000,0,0,0)
        yield np.asarray(Image.open(io.BytesIO(dds+b[o:o+z])).convert('RGBA')).astype(float);o+=z;w=max(1,w//2);h=max(1,h//2)
for k in sys.argv[1:] or M:
    f=D/'maps'/(k+'.tex')
    if not f.exists():continue
    r=[];al=0
    for x,y in zip(lev(G/(k+'.tex')),lev(f)):
        al+=np.abs(x[...,3]-y[...,3]).sum();m=x[...,3]>=96
        r.append('%.0f/%.0f'%(x[m][:,:3].mean(),y[m][:,:3].mean()) if m.any() else '-')
    print(k,'alpha diff',al,*r[:9])
