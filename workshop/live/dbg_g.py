import graze,tempfile,numpy as np
from graze import *
with tempfile.TemporaryDirectory() as t:
    s=scene(t,'n',2,first=('1edf6f5a','f6e8d6be'))
    import struct; a=struct.unpack('<%dI'%(len(s.v['code'])//4),s.v['code']); i=1; k=0
    while a[i]!=0xFFFF and k<75:
        op,l=a[i]&0xFFFF,a[i]>>24&15
        if op==0xFFFE: i+=1+(a[i]>>16&0x7FFF); continue
        if op==0x51 and a[i+1]&2047>=206: print('def c%d'%(a[i+1]&2047),struct.unpack('<4f',struct.pack('<4I',*a[i+2:i+6])))
        i+=1+l; k+=1
    im,P,hit=s.shot((40.3,-.35,1.7),(41.3,0,1.35),(30,56),weight=lambda X,Z:0*X); print(np.isnan(im).mean(),im[...,:3].min(),im[...,:3].max(),im[10,10])
