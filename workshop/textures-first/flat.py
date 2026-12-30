"""flat.py OLD KEY NORMAL: neutral stand-ins for a map the game has no normal or height for. Never shipped."""
import struct,sys
from pathlib import Path
d,k,n=Path(sys.argv[1]),sys.argv[2],sys.argv[3]
w,h=struct.unpack('<2I',(d/(k+'.tex')).read_bytes()[4:12])
if not (d/(n+'.tex')).exists():   # one grey DXT1 colour in every block
    (d/(n+'.tex')).write_bytes(b'HD01'+struct.pack('<2I4sI',w,h,b'DXT1',1)+struct.pack('<HHI',0x7bef,0x7bef,0)*(w//4*(h//4)))
if not (d/('w_'+k+'.tex')).exists():
    (d/('w_'+k+'.tex')).write_bytes(b'HD01'+struct.pack('<4I',w,h,50,1)+b'\x80'*(w*h))
