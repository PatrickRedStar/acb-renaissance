"""The place where the sun shadow is sampled must not depend on the soft map: only the width of the penumbra (K.y) may.
Follows the soft map (s13) through the generated ps_3_0 code, component by component."""
import re,struct,sys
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
def light(h,name,height,wide=.15):
    """Runs the sampling part (after B X Y K are ready) at one point. height(x,y): the nearest thing to the sun over the point, metres above it."""
    words=lambda n:[int(x,16) for x in re.findall('0x[0-9a-f]{8}',h[h.index('DWORD '+n):].split('};')[0])]
    f=lambda x:struct.unpack('<f',struct.pack('<I',x))[0]
    con=[f(x) for x in words(name+'C[')]; t=words(name+'B['); reg={B:[0,0,0,0],X:[1,0,0,0],Y:[0,1,0,0],K:[.004,wide,1,.0033]}; i=0; on=[]; run=False
    def get(p):
        r=p&0x7ff; v=con[(r-1024)*4:][:4] if p>>28&7==2 else reg.setdefault(r,[0]*4)
        return [(-1 if p>>24&15==1 else 1)*v[p>>16+2*q&3] for q in range(4)]
    while i<len(t):
        op,n,mode=t[i]&0xffff,t[i]>>24&15,t[i]>>16&7; a=t[i+1:i+1+n]; i+=1+n
        if op==0x29 and [p&0x7ff for p in a]==[K,K]: run=True
        if not run: continue
        if op==0x29: l,r=get(a[0])[0],get(a[1])[0]; on.append(l>r if mode==1 else l<r); assert mode in (1,4); continue
        if op==0x2a: on[-1]=not on[-1]; continue
        if op==0x2b: on.pop(); continue
        if not all(on): continue
        v=[get(p) for p in a[1:2 if op==0x5f else None]]
        if op==0x5f: v=[float(height(v[0][0],v[0][1])<=v[0][2])]*4
        else: v=[{1:lambda x:x,2:lambda x,y:x+y,4:lambda x,y,z:x*y+z,5:lambda x,y:x*y,10:min,11:max}[op](*c) for c in zip(*v)]
        d=reg.setdefault(a[0]&0x7ff,[0]*4)
        for q in range(4):
            if a[0]>>16+q&1: d[q]=v[q]
    return reg[4][0]
leaf=lambda x,y:max(abs(x),abs(y))<.03      # two texels of the widest cell, 25 m above
for name,wall,lo,hi in (('leaf over a shadow',2,0,.001),('leaf alone',0,.5,1),('nothing',0,1,1)):
    at=lambda x,y:25 if name!='nothing' and leaf(x,y) else wall
    v=light(new,'Sh',at); assert lo<=v<=hi,(name,v)
    if not wall: assert abs(v-light(old,'Sun',at))<1e-6,name
assert light(old,'Sun',lambda x,y:25 if leaf(x,y) else 2)>.5,'The check does not see the bright square'
assert light(new,'Sh',lambda x,y:2)==0
if '--rebuild' in sys.argv: assert apply.own(apply.cell())==new and apply.cell((),())==old,'sun_cell.h is stale'
print('sun shadow cell OK: the soft map sets only the width, no bright squares under a far leaf')
