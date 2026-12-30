"""Which (skin, atlas faces, all faces) belong to a far copy (LOD1..) that has a LOD0; clashes with near ones."""
import struct
from pathlib import Path
N=[l.rstrip('\n').split(' ',1)[1] for l in open('run/all.txt')]; b=Path('run/all.in').read_bytes(); q=0; far={}; near={}; k=0
names=set(N)
while q<len(b):
    h=struct.unpack_from('<6i',b,q); q+=24+h[1]*40+h[2]*6; n=N[k]; k+=1; key=(h[5],h[4],h[2])
    (far if '_LOD' in n and not n.endswith('LOD0') and n[:-1]+'0' in names else near)[key]=n
print(len(far),len(near),'clash',[(far[x],near[x]) for x in far if x in near],'alone',[n for n in near.values() if not n.endswith('LOD0')])
print(sorted(far))
