"""Install the worn edges of real holds. Needs the houses layer, whose quiet pass check it shares."""
from pathlib import Path
import shutil,struct,subprocess,sys
HERE=Path(__file__).resolve().parent
def code():
    b=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-',str(HERE/'holds.hlsl')],stdout=subprocess.PIPE,check=True).stdout
    w=['0x%08x'%x for x in struct.unpack('<%dI'%(len(b)//4),b)]
    return '\n'.join(['/* Generated from holds.hlsl: python3 next/holds/apply.py --code. */','static const DWORD HoCode[] = {']+['    '+','.join(w[i:i+8])+',' for i in range(0,len(w),8)]+['};'])+'\n'
def apply(g):
    if not (g/'window_d9.h').exists():raise ValueError('The holds layer needs the houses layer')
    if (g/'holds_d9.h').exists():raise ValueError('Already patched')
    f=g/'blades.c'; s=f.read_text()
    a=': Draw0(d, t, b, mi, nv, s, n); if (!r && !hs && !vs)'
    for a,b in (('#include "window_d9.h"\n','#include "window_d9.h"\n#include "holds_d9.h"\n'),('log; wallInit(d);','log; wallInit(d); hoInit(d);'),('\n    hwRelease();','\n    hoRelease();\n    hwRelease();'),
                (a,a.replace('if (!r','if (!r && !hs && !vs && t == D3DPT_TRIANGLELIST) hoDraw(d, b, mi, nv, s, n); if (!r'))):
        if s.count(a)!=1:raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    f.write_text(s)
    for name in ('holds_d9.h','holds_code.h'):shutil.copyfile(HERE/name,g/name)
if __name__=='__main__' and sys.argv[1:]==['--code']:(HERE/'holds_code.h').write_text(code())
