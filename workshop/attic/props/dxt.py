import struct,io
from PIL import Image
def tex(p,s):
    b=open(p,'rb').read();mag,w,h,f,m=struct.unpack_from('<5I',b);four=struct.pack('<I',f);bs=8 if four==b'DXT1' else 16;at=20
    while w>s and m>1: at+=(w+3)//4*((h+3)//4)*bs;w=max(w//2,1);h=max(h//2,1);m-=1
    hd=b'DDS '+struct.pack('<7I',124,0x1007,h,w,0,0,1)+b'\0'*44+struct.pack('<2I4s5I',32,4,four,0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
    return Image.open(io.BytesIO(hd+b[at:]))
