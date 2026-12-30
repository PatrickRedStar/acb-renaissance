"""Warm daylight, lifted shade and light haze in the existing final colour pass. Recompiles GrPs and GrMb.

The pass replaces the game's own colour table draw, before the interface, and is
already skipped in eagle vision. No new pass, target or texture read: the 1x1 frame
tint it already reads now also carries mean brightness. Bounce light and the middle
detail band only get larger constants."""
from pathlib import Path
import re, shutil, struct, subprocess
HERE=Path(__file__).resolve().parent

# v is sqrt(linear Y). In order: slightly cool shade and warm sun, calmer orange and green (low blue
# against green, so red cloth is left alone), a lift that favours shade, grows in dark frames
# like an eye getting used to them and stops where the strongest channel has no headroom,
# then a light golden haze with distance.
SHADERS={'GrPs':('grade',[(' r *= y/max(dot(r, LW), 1e-10);',''' float v = sqrt(y), a = saturate(z*.001 - 1.5), e = G.w*(1 - a);
    r *= lerp(1, lerp(float3(.98, 1, 1.02), float3(1.03, 1, .88), t), e); r += (y - r)*(e*.35*saturate(1.8 - 3*r.z/max(r.y, 1e-5))); r *= y/max(dot(r, LW), 1e-10);
    v += e*(.08 + .6*saturate(8 - 7*tex2Dlod(Im, float4(.5, .5, 0, 0)).w))*v*saturate(1.7 - 1.7*v)*saturate(2 - 2*max(r.x, max(r.y, r.z))); v = v*v/max(y, 1e-10); r *= v; x *= v; y *= v;
    v = G.w*lerp(.25*z/(z + 600), .2, a); r = lerp(r, float3(.61, .48, .36), v); y = lerp(y, .5, v);''')]),
    'GrMb':('grmb',[('max(o.w, step(.99, r))','lerp(o.w, 1 + s.w, r)*max(step(.5, o.w), step(.99, r))')])}
EDITS={'blades.c':[('#include "ao.h"\n','#include "grade_state.h"\n#include "ao.h"\n')],
    'grade.h':[('z ? GRSKY : 0 }','z ? GRSKY : 0, gdForce() }')],
    'gi.h':[('float k[4] = { LV(43, CLM), LV(44, CLF)','float k[4] = { LV(43, CLM) + GD_BAND*gdForce(), LV(44, CLF)'),
        ('k[4][1] = LV(39, GIS)/LV(34, GIK);','k[4][1] = LV(39, GIS)/(LV(34, GIK) + GD_GI*gdForce());'),
        ('{ LV(34, GIK), LV(35, GIA), LV(36, 2.f),','{ LV(34, GIK) + GD_GI*gdForce(), LV(35, GIA), LV(36, 2.f) + GD_LIM*gdForce(),')]}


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
