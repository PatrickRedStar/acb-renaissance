"""No coloured glow on the ground round a figure. Repairs the bounce light gi.hlsl, recompiles GiPs.

The pass walks over the screen and takes the colour of whatever rises over the horizon of a point. Seen from above, the
lit collar of the hero rises over the grass 1.5 m below it, so the grass round the hood turned orange. The grass faces the
other side of the cloth, which the picture does not show. Now a surface gives light only to points in front of the side
we see: its slope comes from the next step of the same walk. A wall and the floor at its foot still light each other."""
from pathlib import Path
import re, struct, subprocess
OLD='''[unroll] for (int s = 0; s < 12; s++) { float2 cs; sincos((s + j)*.52359878, cs.y, cs.x); float h = .06;'''
NEW='''[unroll] for (int s = 0; s < 12; s++) { float2 cs; sincos((s + j)*.52359878, cs.y, cs.x); float h = .06; float3 last = 0, wait = 0, t = 0;
        #define SEEN { float3 n1 = dot(last + c, t)/(dot(t, t) + 1e-8)*t - last - c; E += wait*saturate(.5 - 3*dot(last, n1)*rsqrt(dot(last, last)*dot(n1, n1) + 1e-12)); }      /* n1: нормаль источника к глазу в плоскости хода, наклон t берётся со следующего шага; источник светит, только если точка перед этой его стороной */'''
EDITS=[(OLD,NEW),
       ('a = dot(v, n)/(d + .02);\n','a = dot(v, n)/(d + .02); t = v - last; SEEN last = v; wait = 0;\n'),
       ('{ E += q.xyz*(a*a - h*h)*f; h = lerp(h, a, f); } } }','{ wait = q.xyz*(a*a - h*h)*f; h = lerp(h, a, f); } } SEEN }')]


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=60,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def programs(ao):
    common,gi=(ao/'common.hlsl').read_text(),(ao/'gi.hlsl').read_text(); new=gi
    for a,b in EDITS:
        if new.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        new=new.replace(a,b)
    return compile_ps(common+gi),compile_ps(common+new)


def apply(g):
    header=g/'ao_sh.h'; text=header.read_text(); line=re.compile(r'static const DWORD GiPs\[\] = \{([^}]*)\};'); found=line.findall(text); old,new=programs(g/'ao')
    if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=old: raise ValueError('Bounce light bytecode does not match its source')
    header.write_text(line.sub('static const DWORD GiPs[] = { '+', '.join('0x%08x'%w for w in new)+' };',text))
