"""The place where the sun shadow is sampled must not depend on the soft map: only the width of the penumbra (K.y) may.
Follows the soft map (s13) through the generated ps_3_0 code, component by component."""
import re,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent; sys.path.insert(0,str(HERE)); sys.dont_write_bytecode=True
import apply
B,X,Y,K=6,7,8,9; WISE={1,2,4,5,10,11,12,13,18,19,35,80,88}
def tainted(h,name):
    t=[int(x,16) for x in re.findall('0x[0-9a-f]{8}',h[h.index('DWORD '+name+'[] = {'):])]; bad=set(); i=dep=0
    kind=lambda p:p>>28&7|p>>8&0x18
    while i<len(t):
        op,n=t[i]&0xffff,t[i]>>24&15; a=t[i+1:i+1+n]; i+=1+n
        if op==0x29 and [p&0x7ff for p in a]==[K,K]: return {'BXYK'[r-B]+'xyzw'[c] for r,c in bad if B<=r<=K}
        if op in (0x28,0x29): dep+=1; continue
        if op==0x2b: dep-=1; continue
        if op==0x2a or not n: continue
        dst,src=a[0],a[1:]
        for c in range(4):
            if not dst>>16+c&1: continue
            read={(p&0x7ff,p>>16+2*q&3) for p in src if kind(p)==0 for q in ((c,) if op in WISE else range(4))}
            hit=bool(read&bad) or any(kind(p)==10 and p&0x7ff==13 for p in src)
            if hit: bad.add((dst&0x7ff,c))
            elif not dep: bad.discard((dst&0x7ff,c))
    raise ValueError('No soft branch')
new,old=(HERE/'sun_cell.h').read_text(),(HERE.parents[1]/'upstream/gfx/sun_ps.h').read_text()
assert tainted(new,'ShB')=={'Ky'},tainted(new,'ShB')
assert {'Bx','By'}<=tainted(old,'SunB'),'The check does not see the old fault'
C=[int(x,16) for x in re.findall('0x[0-9a-f]{8}',new[new.index('{',new.index('ShC[')):new.index('ShB[')])]
assert [C[24],C[45],C[48]]==[0x45800000,0x3f000000,0x3fc00000],'shSharp patches 4096, .5 and 1.5 at these places'
if '--rebuild' in sys.argv: assert apply.own(apply.cell())==new and apply.cell(())==old,'sun_cell.h is stale'
print('sun shadow cell OK: the soft map sets only the width')
