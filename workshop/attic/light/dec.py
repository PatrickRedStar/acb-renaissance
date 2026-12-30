import struct,sys,numpy as np
from PIL import Image
import io
def dds(p):
    b=open(p,'rb').read(); w,h=struct.unpack('<2I',b[4:12]); cc=b[12:16]; n=struct.unpack('<I',b[16:20])[0]
    hd=struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,cc,0,0,0,0,0,0x1000,0,0,0)
    return b,w,h,cc,n,hd
def img(p):
    b,w,h,cc,n,hd=dds(p)
    return Image.open(io.BytesIO(hd+b[20:])).convert('RGBA'),cc,n
if __name__=='__main__':
    t=[]
    for p in sys.argv[2:]:
        try:
            im,cc,n=img(p); a=np.asarray(im).astype(int); e=np.concatenate([a[0],a[-1],a[:,0],a[:,-1]])
            print(p[-12:-4],im.size,cc,n,'край rgb max',e[:,:3].max(0),'mean',e[:,:3].mean(0).round(1),'alpha край',e[:,3].min(),e[:,3].max(),'alpha',a[...,3].min(),a[...,3].max())
            c=Image.new('RGB',(600,300)); c.paste(im.convert('RGB').resize((300,300)),(0,0)); c.paste(im.getchannel('A').resize((300,300)),(300,0)); t.append(c)
        except Exception as x: print(p[-12:],'err',x)
    s=Image.new('RGB',(1800,300*((len(t)+2)//3)))
    for i,c in enumerate(t): s.paste(c,(600*(i%3),300*(i//3)))
    s.save(sys.argv[1])
