import sys,json,struct,io,zlib;T=__import__('os').path.abspath(__file__+'/../../..')
sys.dont_write_bytecode=True
sys.path[:0]=[T+'/../upstream/ai_textures']
from forge import entries;from datafile import chunks;from repack import *
import numpy as np;from PIL import Image;from pathlib import Path
GA=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')
N=json.load(open(T+'/night/names.json'))
def orig(keys,forge=None):
    want={N[k][0].encode():k for k in keys};out={}
    for fo in ([forge] if forge else sorted({N[k][7] for k in keys})):
        f,e,_=entries(str(GA/fo))
        for o,i,s in e:
            f.seek(o);raw=f.read(0x1b8+s)
            if raw[:8]!=b'FILEDATA':continue
            try:c=chunks(raw)
            except Exception:continue
            if len(c)<2:continue
            h,d=c[0][1],c[1][1];q=0
            for k in range(struct.unpack_from('<H',h)[0]):
                rid,sz=struct.unpack_from('<II',h,2+10*k)
                if struct.unpack_from('<I',d,q)[0]==0xa2b7e917 and d[q+12:q+12+struct.unpack_from('<I',d,q+8)[0]] in want:
                    rid=d[q+12:q+12+struct.unpack_from('<I',d,q+8)[0]]
                    r=d[q:q+sz]
                    try:
                        b,w,hh,fmt,mips,size=parse(r);out.setdefault((want[rid],'%08x'%zlib.crc32(r)),(fo,w,hh,fmt,mips,np.asarray(Image.open(io.BytesIO(dds(w,hh,mips,FOURCC[fmt],r[b+D:b+D+size]))).convert('RGBA'))))
                    except Exception as x: print('fail',rid,x)
                q+=sz
    return out
if __name__=='__main__':
    for fo in ('DataPC_ACR_Rome.forge',None):
        for (k,c),v in orig(['06557073','a165697d'],fo).items():
            print(k,c,v[:5],v[5].shape,'alpha',v[5][...,3].min(),v[5][...,3].max());np.save(f'/tmp/acb-lab/o_{k}_{c}.npy',v[5])
