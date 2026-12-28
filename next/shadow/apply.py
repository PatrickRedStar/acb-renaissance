"""Cast the added geometry into the game's sun shadow map. Needs the props and houses layers applied first."""
from pathlib import Path
import shutil,struct,subprocess,sys
HERE=Path(__file__).resolve().parent
FILES=('shadow_math.h','shadow_code.h','shadow_d9.h')
def code():
    out=['/* Generated exclusively from shadow.hlsl: python3 next/shadow/apply.py --code. */']
    for name,profile,define in (('ShVertexCode','vs_3_0','VERTEX'),('ShSolidCode','ps_3_0','SOLID'),('ShLeafCode','ps_3_0','LEAF')):
        source=('#define '+define+'\n').encode()+(HERE/'shadow.hlsl').read_bytes()
        b=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p',profile,'-e','main','-o','-'],input=source,stdout=subprocess.PIPE,check=True).stdout
        w=['0x%08x'%x for x in struct.unpack('<%dI'%(len(b)//4),b)]
        out+=['static const DWORD '+name+'[] = {']+['    '+','.join(w[i:i+8])+',' for i in range(0,len(w),8)]+['};']
    return '\n'.join(out)+'\n'
def apply(g):
    for need in ('props_d9.h','window_d9.h'):
        if not (g/need).is_file(): raise ValueError('The shadow layer needs the props and houses layers')
    def edit(name,pairs):
        s=(g/name).read_text()
        for a,b in pairs:
            if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:60])
            s=s.replace(a,b)
        (g/name).write_text(s)
    edit('softmap.h',(
        ('static HRESULT smRestore;\n','static HRESULT smRestore; static void shNote(const float *l, const float (*c)[4]); static void shCast(Dev *d, void *map);\n'),
        ('    /* baseSP не меняет учёт шейдера игры в SunSet. */\n','    shCast(d, sh);\n    /* baseSP не меняет учёт шейдера игры в SunSet. */\n'),
        ('    if (!smRays(cmW, l, y) ||','    shNote(l, (const float (*)[4])c);\n    if (!smRays(cmW, l, y) ||')))
    # sunCut itself stays as it is: other tests replay it.
    edit('sun.h',(('static void sunAdd(','static void shSharp(DWORD *o, UINT m);\nstatic void sunAdd('),
        ('UINT m = sunCut(a, n, o, 8192);','UINT m = sunCut(a, n, o, 8192); shSharp(o, m);')))
    edit('blades.c',(('#include "window_d9.h"\n','#include "window_d9.h"\n#include "shadow_math.h"\n#include "shadow_d9.h"\n'),
        ('    sunBegin(d); if (smRestore) return smRestore;\n','    shWatch(d, s, n); sunBegin(d); if (smRestore) return smRestore;\n')))
    for name in FILES:
        if (g/name).exists(): raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
if __name__=='__main__' and '--code' in sys.argv: (HERE/'shadow_code.h').write_text(code())
