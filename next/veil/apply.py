"""Dissolved leaves without dots or hatching. Repairs the pattern of fade.h and how taa.h averages it, recompiles TaN.

Only sample 0 reaches the depth texture, and it carried the pattern: the detail pass, which runs after the averaging and
treats sky and leaf differently, printed it on the finished frame again and again. Now sample 0 has a leaf where at least
half of the leaf is left, and no pattern; the other three share the rest, so the share left at each distance is the same.
The thresholds of the four samples lay a quarter apart and the old shift, times 52.98, moved them by 2.98 quarters a
frame: the pattern stood still and could not average out. Now it is a lattice in which every 3x3 pixels hold all nine
thresholds, moved by .618 a frame.
TaN looked for the pattern in the depth, where it no longer is. Now it reads the 3x3 pixels in the order of their
thresholds: dissolved leaves make a single step there, while bars, ropes, edges and gradients go up and down. Only that
step is averaged. One sample of four changes a colour by a quarter at most, so stronger contrast is left alone, and so
is a pixel that equals its own past: a still picture without leaves stays as it is."""
from pathlib import Path
import re, struct, subprocess
FADE=[('{ .06711056f, .00583715f, 52.9829189f, 3 }, { .5f, .0675f, 0, 0 }','{ 5/9.f, 1/3.f, .25f, 3 }, { .5f, .0675f, 0, .875f }'),
      ('F3(5, R | dY, FR(R, Y), FC(210, Z)) F3(2, R | dY, FR(R, Y), FR(V, W)) F2(19, R | dY, FR(R, Y))      /* номер точки целиком, а доля V.w разводит 4 подвыборки по порогам ровно на четверть: сетка вчетверо бледнее */',
       '/* порог g: номер точки целиком, без доли V.w */\n'
       '      F3(2, V | dX, FR(R, X), FC(211, X) | NG) F3(2, R | dZ, FR(V, W), FC(210, Z) | NG) F3(11, R | dZ, FR(R, Z), FR(V, X))      /* подвыборка 0 (V.w = .125), её одну видно в глубине: лист есть, когда его осталось не меньше половины */\n'
       '      F4(4, R | dY, FR(R, Y), FC(210, Z), FR(V, W)) F4(0x58, V | dY, FR(V, X), FC(206, W), FC(211, W)) F3(2, V | dY, FR(V, Y), FR(V, X))      /* остальные три делят остаток: доля*4 - (0 или 1) - g - (0, 1, 2) */'),
      ('F3(2, R | 0xF0000, FR(R, X), FR(R, Y) | NG)','F3(2, R | dY, FR(V, Y), FR(R, Y) | NG)'),
      ('c[2] = (frameNo & 63)*.618034f; c[2] -= (int)c[2];','c[2] = fdShift(); c[3] = .625f;')]
TAA=[('static int fdLast; static float fdH[4], fdC[4], fdFar;      /* из fade.h: растворение листвы у камеры */',
      'static int fdLast; static float fdH[4], fdC[4], fdFar;      /* из fade.h: растворение листвы у камеры */\n'
      'static float fdShift(void) { float j = (frameNo & 63)*.618034f; return j - (int)j + .004f; }      /* сдвиг порогов fade.h за кадр; .004 держит их в стороне от девятых долей */'),
     ('if (nr) { float c[2][4]; for (int j = 0; j < 3; j++) c[0][j] = -(cmW[4*j]*fdH[0] + cmW[4*j+1]*fdH[1] + cmW[4*j+2]*fdH[2])*(j < 2 ? aoT[j] : 1); c[0][3] = -fdH[3]; c[1][0] = fdC[0] ? (1 - fdC[1])/fdC[0] : 0; c[1][1] = fdFar; c[1][2] = c[1][3] = 0; nr = !IDirect3DDevice9_SetPixelShaderConstantF(d, 8, c[0], 2); }',
      'if (nr) { float c[4] = { fdShift() }; nr = !IDirect3DDevice9_SetPixelShaderConstantF(d, 8, c, 1); }')]
MIX=[('float4 Nh : register(c8); float4 Nk : register(c9);      /* направление на героя в осях камеры, до какого пути там прозрачны ветки; край просвета по тангенсу^2, граница у самой камеры */',
      'float J : register(c8);      /* сдвиг порогов fade.h в этом кадре */'),
     ('    lo = max(lo, av - sd*Q.y);','''#ifdef NEAR   /* листва у камеры растворена узором (fade.h). По порядку порогов девять точек дают ровно одну ступень, прут, край или переход скачут чаще. Ступень заменяем средним 3x3: в нём есть все девять порогов */
    { float4 p = float4(c.x, m0.x, m2.x, n1.x), q4 = float4(n2.x, n3.x, n0.x, m3.x); float g = 8.5 - 9*frac(dot(floor(uv/e), float2(5./9, 1./3)) + J), r = hi.x - lo.x;
      p = abs(p - float4(p.yzw, q4.x))*step(.5, abs(float4(0, 1, 2, 3) - g)); q4 = abs(q4 - float4(q4.yzw, m1.x))*step(.5, abs(float4(4, 5, 6, 7) - g));      /* где порог начинается заново, скачок не считаем */
      c = lerp(c, av, saturate(4 - 2*(dot(p + q4, 1) + abs(m1.x - c.x)*step(.5, abs(8 - g)))/max(r, .002))*saturate(5 - 20*r)*saturate(400*abs(c.x - o.x) - .5)); }
#endif
    lo = max(lo, av - sd*Q.y);''')]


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
    if 'fdShift' in (g/'taa.h').read_text(): raise ValueError('Already patched')
    common,mix=(g/'ao/common.hlsl').read_text(),(g/'ao/taa.hlsl').read_text(); near='#define NEAR\n'
    header=g/'ao_sh.h'; text=header.read_text(); line=re.compile(r'static const DWORD TaN\[\] = \{([^}]*)\};'); found=line.findall(text)
    if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=compile_ps(near+common+mix): raise ValueError('Leaf bytecode does not match its source')
    a=mix.index('#ifdef NEAR   /*'); b=mix.index('#endif\n',a)+7      # the search in the depth
    code=compile_ps(near+common+swap(mix[:a]+mix[b:],MIX)); done={n:swap((g/n).read_text(),p) for n,p in (('fade.h',FADE),('taa.h',TAA))}
    header.write_text(line.sub('static const DWORD TaN[] = { '+', '.join('0x%08x'%w for w in code)+' };',text))
    for n,s in done.items(): (g/n).write_text(s)
