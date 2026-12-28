"""Deepen daylight contrast in the existing final colour pass. Recompiles GrPs and GrMb.

The pass replaces the game's own colour table draw, before the interface, and is
already skipped in eagle vision. No new pass, target or texture read: the 1x1 frame
tint it already reads now also carries mean brightness."""
from pathlib import Path
import re, shutil, struct, subprocess
HERE=Path(__file__).resolve().parent

# Curve fitted to the brightness percentiles of the reference pair; v is sqrt(linear Y).
# It fixes 0, .5 and 1, and lifts light only where the strongest channel has headroom. Tint: shade a little cooler, sunlit stone a little warmer.
SHADERS={'GrPs':('grade',[(' r *= y/max(dot(r, LW), 1e-10);',''' float v = sqrt(y), e = G.w*smoothstep(1.09, 1.14, tex2Dlod(Im, float4(.5, .5, 0, 0)).w)*(1 - saturate(z*.001 - 1.5));
    r *= lerp(1, lerp(float3(.97, 1, 1.04), float3(1.03, 1, .95), t), e); r *= y/max(dot(r, LW), 1e-10);
    float u = e*2.5*v*v*(1 - v)*(v - .5); u *= u > 0 ? saturate(3 - 3*max(r.x, max(r.y, r.z))) : 1; v += u; v = v*v/max(y, 1e-10); r *= v; x *= v; y *= v;''')]),
    'GrMb':('grmb',[('max(o.w, step(.99, r))','lerp(o.w, 1 + s.w, r)*max(step(.5, o.w), step(.99, r))')])}
EDITS={'blades.c':[('#include "ao.h"\n','#include "grade_state.h"\n#include "ao.h"\n')],
    'grade.h':[('z ? GRSKY : 0 }','z ? GRSKY : 0, gdForce() }')],
    'ao.h':[('{ AOS, AOL, 45, 1/90.f }','{ AOS*(1 + GD_AO*gdForce()), AOL*(1 + GD_AO*gdForce()), 45, 1/90.f }')]}


def swap(s,pairs):
    for a,b in pairs:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    return s


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=15,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def programs(ao,name):
    stem,pairs=SHADERS[name]
    common,s=(ao/'common.hlsl').read_text(),(ao/(stem+'.hlsl')).read_text()
    return compile_ps(common+s),compile_ps(common+swap(s,pairs))


def apply(g):
    if (g/'grade_state.h').exists(): raise ValueError('Already patched')
    header=g/'ao_sh.h'; text=header.read_text()
    for name in SHADERS:
        before,after=programs(g/'ao',name)
        line=re.compile(r'static const DWORD '+name+r'\[\] = \{([^}]*)\};')
        found=line.findall(text)
        if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=before:
            raise ValueError('Colour bytecode does not match its source: '+name)
        text=line.sub('static const DWORD '+name+'[] = { '+', '.join('0x%08x'%w for w in after)+' };',text)
    done={n:swap((g/n).read_text(),pairs) for n,pairs in EDITS.items()}
    for n,s in done.items(): (g/n).write_text(s)
    header.write_text(text)
    shutil.copyfile(HERE/'grade_state.h',g/'grade_state.h')
