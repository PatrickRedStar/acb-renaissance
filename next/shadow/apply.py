"""Cast the added geometry into the game's sun shadow map. Needs the props and houses layers applied first."""
from pathlib import Path
import shutil,struct,subprocess,sys,tempfile
HERE=Path(__file__).resolve().parent
FILES=('shadow_math.h','shadow_code.h','sun_cell.h','shadow_d9.h')
AO=HERE.parents[1]/'upstream/gfx/ao'
# The soft shadow of upstream/gfx/ao/sun.hlsl took a coarser cell of the map where the penumbra is wide. The game draws people into
# one or two cells only, so their shadow vanished there in squares. Now every pixel reads the finest cell that holds it, and the penumbra is cut to 48 texels of that cell.
CELL=(('float in_(float2 u, float2 m, float w) { float2 a = min(u, 1 - u) - m; return min(min(a.x, a.y) - E0.x, FAR - w) >= 0; }',
       'float in_(float2 u, float2 m) { float2 a = min(u, 1 - u) - max(m, FAR); return min(min(a.x, a.y) - E0.x, FAR - m.x) >= 0; }'),
      (', w = max(m.x, nearR); ','; '),
      *((f'abs(S{k}.xy)*w, abs(S{k}.x)*w)',f'abs(S{k}.xy)*nearR)') for k in (1,2,3)),
      ('float rn = max(R0.x*tx, nearR);','float rn = max(R0.x*tx, nearR); m.x = min(m.x, FAR/abs(s.x));'))
def cell(edits=CELL):
    s=(AO/'sun.hlsl').read_text()
    for a,b in edits:
        if s.count(a)!=1: raise ValueError('Unknown sun.hlsl: '+a[:60])
        s=s.replace(a,b)
    with tempfile.TemporaryDirectory() as t:
        t=Path(t); (t/'sun.hlsl').write_text(s)
        subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main',t/'sun.hlsl','-o',t/'sun.bin'],check=True)
        subprocess.run([sys.executable,'-I',AO/'sunps.py',t/'sun.bin',t/'sun.h'],check=True,stdout=subprocess.DEVNULL)
        return (t/'sun.h').read_text()
def own(h):
    if '#define SUNR 4\n#define SUNT 10\n' not in h: raise ValueError('Other registers than sun_ps.h')
    return '/* Generated from upstream/gfx/ao/sun.hlsl: python3 next/shadow/apply.py --code. */\n'+h[h.index('static const DWORD SunC'):].replace('SunC','ShC').replace('SunB','ShB')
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
    # sunCut itself stays as it is: other tests replay it. shCut is the same code over the tables of sun_cell.h.
    sun=(g/'sun.h').read_text(); at=sun.index('static UINT sunCut('); end=sun.index('\n}\n',at)+3
    cut=sun[at:end]; new=cut.replace('sunCut(','shCut(').replace('SunC','ShC').replace('SunB','ShB')
    edit('sun.h',((cut,cut+'#include "sun_cell.h"\n'+new+'static int shCell(void); static void shSharp(DWORD *o, UINT m);\n'),
        ('UINT m = sunCut(a, n, o, 8192);','UINT m = shCell() ? shCut(a, n, o, 8192) : sunCut(a, n, o, 8192); shSharp(o, m);')))
    edit('blades.c',(('#include "window_d9.h"\n','#include "window_d9.h"\n#include "shadow_math.h"\n#include "shadow_d9.h"\n'),
        ('    sunBegin(d); if (smRestore) return smRestore;\n','    shWatch(d, s, n); sunBegin(d); if (smRestore) return smRestore;\n')))
    for name in FILES:
        if (g/name).exists(): raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
if __name__=='__main__' and '--code' in sys.argv: (HERE/'shadow_code.h').write_text(code()); (HERE/'sun_cell.h').write_text(own(cell()))
