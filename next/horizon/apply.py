"""The night sky meets the game's haze, and dawn colours the clouds no earlier than the sun.

Under 6 degrees the dome keeps the game's own sky, which is as pale as the haze on the far hills. By day ours is
pale there too. At night ours is near black, so the hills stood against it like cut paper: after dark the change
from one to the other takes 21 degrees. It is made where the dome is drawn: the alpha of the sky target also carries
the clouds that hide the stars. At dawn the red of the clouds rose 24 minutes before the light that
makes it and hung on a black sky. Now both start together, and the sky itself pales an hour earlier, as the stars go."""
from pathlib import Path
import re, struct, subprocess
SHADER=[('float4 Hz : register(c205);','float4 Hz : register(c205); float4 Hs : register(c206);      /* Hs.x: сколько у горизонта уступить небу игры */'),
        ('[branch] if (B.w > 0) s.xyz += stars((vp + .5)*Z.xy*float2(2, -2) + float2(-1, 1), s);',
         'float2 n = (vp + .5)*Z.xy*float2(2, -2) + float2(-1, 1); [branch] if (B.w > 0) s.xyz += stars(n, s); float3 ray = A.xyz + n.x*B.xyz + n.y*C.xyz;'),
        ('saturate(s.w)*Z.w)','saturate(s.w)*Z.w*lerp(1, smoothstep(-.005, .36, ray.z*rsqrt(max(dot(ray, ray), 1e-12))), Hs.x))')]
SKY=[('gold = skS(5.f, 6.3f, hr)*','gold = skS(5.4f, 6.4f, hr)*'),('float day = skS(5.6f, 8.2f, hr)*','float day = skS(4.6f, 8.2f, hr)*'),('float old[24], st[6][4];','float old[28], st[7][4] = { { 0 } };'),
     ('GetPixelShaderConstantF(d, 200, old, 6)','GetPixelShaderConstantF(d, 200, old, 7)'),('SetPixelShaderConstantF(d, 200, old, 6)','SetPixelShaderConstantF(d, 200, old, 7)'),
     ('ok = !IDirect3DDevice9_SetPixelShaderConstantF(d, 200, st[0], 6)','st[6][0] = hr > 12 ? st[2][3] : 1 - skS(5.4f, 6.6f, hr);\n    ok = !IDirect3DDevice9_SetPixelShaderConstantF(d, 200, st[0], 7)')]


def swap(s,pairs):
    for a,b in pairs:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    return s


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=60,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def apply(g):
    source,common=(g/'ao/skyup.hlsl').read_text(),(g/'ao/common.hlsl').read_text()
    header=g/'ao_sh.h'; text=header.read_text(); line=re.compile(r'static const DWORD SkUp\[\] = \{([^}]*)\};'); found=line.findall(text)
    if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=compile_ps(common+source): raise ValueError('Dome bytecode does not match its source')
    sky=swap((g/'sky.h').read_text(),SKY); code=compile_ps(common+swap(source,SHADER))
    header.write_text(line.sub('static const DWORD SkUp[] = { '+', '.join('0x%08x'%w for w in code)+' };',text)); (g/'sky.h').write_text(sky)
