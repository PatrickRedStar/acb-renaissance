"""Corner shadows that show every ledge, neutral in the sun and cool in the shade.

No new pass or target: short sun shadows march the depth inside the corner pass and share its
blur. ACB_CONTACT=0 drops only them. The original
programs stay in the module and are the ones created with ACB_SHADE=0."""
from pathlib import Path
import shutil, struct, subprocess
HERE=Path(__file__).resolve().parent
# At an outline the quarter-size surroundings belong to the other surface: the bounce took its brightness
# and left a row of light and dark specks. The pixel's own brightness stands in there.
JOIN=[('float m = dot(env.xyz, float3(.3, .59, .11)),','float m = lerp(l*l, dot(env.xyz, float3(.3, .59, .11)), saturate(1 - abs(env.w - a.y)*h)),'),
      ('o *= .82*(1 - .6*saturate((l - .42)*2.1))','float su = saturate((l - .42)*2.1); o *= 1'),
      ('return float4(r*(1 - o + o*r*.4) + n, c.w);','float3 o3 = o*lerp(float3(1.03, 1, .95), 1, su); return float4(r*(1 - o3 + o3*r*.4) + n, c.w);')]
EDITS={'ao.h':[('#include "ao_sh.h"\n','#include "ao_sh.h"\n#include "shade_sh.h"\n#include "shade_state.h"\n'),
        ('CreatePixelShader(d, AoPS,','CreatePixelShader(d, shOn() ? ShPs : AoPS,'),
        ('{ aoT[2] } }; IDirect3DDevice9_SetPixelShaderConstantF(d, 0, k[0], 5);','{ aoT[2] } }; if (shOn()) { float u[3][4]; shConst(k, u, shDay(frameNo, ltF, ltDay), cmF == frameNo ? cmW : 0, ltL, (float)aoH, frameNo - shWaterF < 3 ? cmE[2] - shWater : 1e6f); IDirect3DDevice9_SetPixelShaderConstantF(d, 5, u[0], 3); IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)aoR->r[aC]); } IDirect3DDevice9_SetPixelShaderConstantF(d, 0, k[0], 5);')],
    'wet.h':[('#ifndef WETLOG\n    if (kind == 1 && n > 60) return 0;\n#endif\n    if (!kind)','    if (!kind)'),
        ('    e->fr = frameNo;\n','    e->fr = frameNo; if (kind == 1) { DWORD zw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); if (zw && (shWaterF != frameNo || e->p[2] < shWater)) { shWater = e->p[2]; shWaterF = frameNo; } if (n > 60) return 0; }      /* the river writes depth, ripple squares over puddles do not; of several waters the lowest */\n')],
    'gi.h':[('CreatePixelShader(d, GiAp,','CreatePixelShader(d, shOn() ? ShAp : GiAp,')]}


def swap(s,pairs):
    for a,b in pairs:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    return s


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=60,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def programs(ao):
    common=(ao/'common.hlsl').read_text()
    return {'ShPs':compile_ps(common+(HERE/'corner.hlsl').read_text()),
            'ShAp':compile_ps(common+swap((ao/'giapply.hlsl').read_text(),JOIN))}


def apply(g):
    if (g/'shade_state.h').exists(): raise ValueError('Already patched')
    done={n:swap((g/n).read_text(),pairs) for n,pairs in EDITS.items()}
    code=''.join('static const DWORD %s[] = { %s };\n'%(n,', '.join('0x%08x'%w for w in c)) for n,c in programs(g/'ao').items())
    for n,s in done.items(): (g/n).write_text(s)
    (g/'shade_sh.h').write_text(code)
    shutil.copyfile(HERE/'shade_state.h',g/'shade_state.h')
