"""Install street props into a private copy of the sources. Needs the surfaces layer for its pass check."""
from pathlib import Path
import shutil,struct,subprocess,sys
HERE=Path(__file__).resolve().parent
FILES=('props_keys.h','props_mesh.h','props_place.h','props_hang.h','props_code.h','props_d9.h')
def code():
    out=['/* Generated exclusively from props.hlsl: python3 next/props/apply.py --code. */']
    for name,define in (('PrShadeCode','SHADE'),('PrGlowCode','GLOW')):
        source=('#define '+define+'\n').encode()+(HERE/'props.hlsl').read_bytes()
        b=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],input=source,stdout=subprocess.PIPE,check=True).stdout
        w=['0x%08x'%x for x in struct.unpack('<%dI'%(len(b)//4),b)]
        out+=['static const DWORD '+name+'[] = {']+['    '+','.join(w[i:i+8])+',' for i in range(0,len(w),8)]+['};']
    return '\n'.join(out)+'\n'
def apply(g):
    if not (g/'stone_d9.h').is_file(): raise ValueError('Props require the surfaces layer')
    f=g/'blades.c'
    s=f.read_text()
    for a,b in (
        ('#include "clutter.h"\n','#include "clutter.h"\n#include "props_d9.h"\n'),
        ('static int wetSkip(Dev *d, const DWORD *key, INT b, UINT mi, UINT s, UINT n);\n','static int wetSkip(Dev *d, const DWORD *key, INT b, UINT mi, UINT s, UINT n);\nstatic void prContact(Dev *d, int wet);\n'),
        ('    if (wetKey(wk_)) { HRESULT wr;','    prContact(d, wetKey(wk_)); if (wetKey(wk_)) { HRESULT wr;'),
        ('{ T0 coverNote(d, b, mi, nv, s, n); T1(ftC) }','{ T0 coverNote(d, b, mi, nv, s, n); prNote(d, b, mi, nv, s, n); T1(ftC) }'),
        ('HRESULT r = DrawX(d, t, b, mi, nv, s, n);','HRESULT r = DrawX(d, t, b, mi, nv, s, n); if (!r) prDraw(d, t);'),
        ('\n    swRelease();','\n    swRelease(); prRelease();'),
    ):
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    for name in FILES:
        if (g/name).exists(): raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
    f.write_text(s)
if __name__=='__main__' and sys.argv[1:]==['--code']: (HERE/'props_code.h').write_text(code())
