"""Calmer sunlit surfaces, sun parted from shade and light far haze. Recompiles GrPs, GrMb and ClPs.

The colour pass replaces the game's own colour table draw, before the interface, and is already
skipped in eagle vision. No new pass or target; eight more reads per pixel in ClPs. Tunnels get no tint
and no added haze, only a neutral lift."""
from pathlib import Path
import re, shutil, struct, subprocess
HERE=Path(__file__).resolve().parent

# v is sqrt(linear Y). GrPs, all of it only under open sky (I.y below): slightly cool shade and
# warm sun, calmer orange and green (low blue against green, so red cloth is left alone), most in
# bright places, shade a little deeper but lifted in dark frames, and a light haze past 150 m.
# Under a roof by day a neutral lift (GD_ROOF) keeps dark corners readable.
# At night (Nt.z) moonlit surfaces go down, a little deeper in their shade and cooler; what fire and
# lamps light rises. Fire light is told by its hue (red over green over blue) in the mean of a disc 40
# pixels wide, taken from the quarter frame (s4), which is empty beyond 400 m: there the pixel itself
# decides. Pixel by pixel up close every brown brick was a torch. Each point of the disc has to have that hue
# itself: red cloth and green grass have it on average, and the cape stood in a warm ring. Leaves light each other green, so under
# the moon alone a part of their green goes, as it does for the eye. The sky stays, it is nearly black. The
# night has its own depth (s5): s3 is empty whenever the volumetric clouds are drawn, that is always.
# GrMb: y of the 1x1 tint was always 1, now it is "open sky": the share of sky on screen (full
# at a fifth, next to nothing for a tunnel mouth) raises it within a second, without any it fades
# in about 20 s, so turning the camera changes nothing.
# ClPs: a shoulder for glaring sunlit surfaces, taken from the local mean, so relief and edges keep
# their contrast. Under a roof it also holds down and greys the game's pale glowing haze; the
# saturated light of a torch is left as it is. Haze needs distance: nothing within 10 m, all of it from 20 m.
# A street seen without sky counts as a roof too, and a horse's sunlit rump turned grey there.
SHADERS={'GrPs':('grade',[(' r *= y/max(dot(r, LW), 1e-10);',''' float4 I4 = tex2Dlod(Im, float4(.5, .5, 0, 0)); float v = sqrt(y), a = saturate(z*.001 - 1.5), o = G.w*saturate(I4.y), e = o*(1 - a);
    r *= lerp(1, lerp(float3(.95, 1, 1.05), float3(1.04, 1, .9), smoothstep(.3, .6, v)), e*Pz.z); r += (y - r)*(e*(.35 + .3*smoothstep(.45, .7, v))*saturate(1.8 - 3*r.z/max(r.y, 1e-5))); r *= y/max(dot(r, LW), 1e-10);
    v += ((e*.34 + (G.w - o)*.68*Pz.w)*saturate(8 - 7*I4.w)*saturate(1.7 - 1.7*v) + e*Pz.z*.7*min(v - .4, 0)*(1 - v))*v*saturate(2 - 2*max(r.x, max(r.y, r.z))); v = v*v/max(y, 1e-10); r *= v; x *= v; y *= v;
    v = G.w*saturate(I4.y)*.2*saturate(z/1200 - .125); r = lerp(r, float3(.61, .48, .36), v); y = lerp(y, .5, v);
    [branch] if (Nt.z > 0) { z = Pz.y/min(tex2Dlod(Dn, float4(uv, 0, 0)).x - Pz.x, -1e-6); v = Nt.z*(1 - saturate(z*.001 - 1.5)); float3 b = tex2Dlod(Qr, float4(uv, 0, 0)).xyz, q; float w = min(b.x - b.y, 1.4*(b.y - b.z)); [unroll] for (int i = 0; i < 12; i++) { float2 cs; sincos(i*2.39996, cs.y, cs.x); b += q = tex2Dlod(Qr, float4(uv + cs*float2(.0156, .0278)*sqrt((i + .5)/12), 0, 0)).xyz; w += min(q.x - q.y, 1.4*(q.y - q.z)); } w = z > 390 ? 1 : w/max(min(b.x - b.y, 1.4*(b.y - b.z)), 1e-5);
        b = z > 390 ? c : sqrt(max(b/13, 0)); b = lin(lerp(b, tex3Dlod(L, float4(b*k0.xyz + k1.xyz, 0)).xyz, G.x*(1 - smoothstep(.55, .95, dot(b, LW))))); float h = max(dot(b, LW), 1e-4), f = smoothstep(.12, .45, min(b.x - b.y, 1.4*(b.y - b.z))/h)*smoothstep(.008, .05, h)*smoothstep(.35, .75, w), m; f = max(f, saturate(6*min(c.x, c.y) - 4.5)*saturate(5*(c.y - c.z) - .6)); m = v*(1 - f);
        h = (1 - .48*m*lerp(.35, 1, smoothstep(0, .4, sqrt(y))))*(1 + .22*v*f*(1 - y)); r += (y - r)*(.45*m*saturate(2 - 2*max(r.x, r.z)/max(r.y, 1e-5))); r *= float3(1 - .1*m, 1, 1 + .18*m); r *= y*h/max(dot(r, LW), 1e-10); y *= h; }'''),
        ('float4 Pz : register(c201);','float4 Pz : register(c201); float4 Nt : register(c202); sampler2D Qr : register(s4); sampler2D Dn : register(s5);')]),
    'GrMb':('grmb',[('float4 Rt : register(c202);','float4 Rt : register(c202); sampler2D Dp : register(s3); float4 Pz : register(c201);'),
        ('return float4(lerp(o.xyz, m, r), max(o.w, step(.99, r)));','''float sky = 0; [unroll] for (int k = 0; k < 12; k++) [unroll] for (int n = 0; n < 8; n++) sky += step(1500, Pz.y/min(tex2Dlod(Dp, float4((k + .5)/12, (n + .5)/8, 0, 0)).x - Pz.x, -1e-6))/96;
    float up = smoothstep(.02, .2, sky); return float4(lerp(o.x, m.x, r), up > o.y ? lerp(o.y, up, .02) : max(o.y - .0008, up), lerp(o.z, m.z, r), lerp(o.w, 1 + s.w, r)*max(step(.5, o.w), step(.99, r)));''')]),
    'ClPs':('clar',[('float4 G : register(c4);','float4 G : register(c4); float4 Z : register(c5); sampler2D Im : register(s3);'),
        ('float hi = max(t - .72, 0);','''float2 wide = float2(a, w)*.25; [unroll] for (int p = 0; p < 8; p++) { float2 cs; sincos(p*.7854 + .4, cs.y, cs.x); float4 q = tex2Dlod(Q, float4(uv + cs*T.zw*(p & 1 ? 75 : 125), 0, 0)); float k = saturate(1.4 - abs(q.w - z)*h*.4); wide += float2(sqrt(max(lm(q.xyz), 0)), 1)*k; }
    float lo = lerp(n, wide.x/wide.y, saturate(wide.y)), g = max(lo - .42, 0); float u = Z.x*(1 - saturate(tex2Dlod(Im, float4(.5, .5, 0, 0)).y))*saturate(z*.1 - 1)*saturate(2.6 - c.x/max(c.z, .01)), e = max(lo - .25, 0); t *= 1 - (Z.x*g*g/(g + .12) + u*e*e/(e + .15))/max(lo, .01); u = G.w*(1 - u*smoothstep(.2, .5, lo)); float hi = max(t - .72, 0);'''),('r = lerp(lm(r).xxx, r, G.w);','r = lerp(lm(r).xxx, r, u);')])}
# a80dd309 is the game's own zoom blur after a hit or a cannon shot, drawn after the colour pass: it
# multiplies the frame by up to c3.w towards the edges, which burnt half of a bright sea to white.
EDITS={'blades.c':[('#include "ao.h"\n','#include "grade_state.h"\n#include "ao.h"\n'),
        ('static int blurCut(','static int gdFlash(const float *, float *);\nstatic int blurCut('),
        ('{ if (psHash(ps) != 0x111bda61) return 0;','{ if (psHash(ps) == 0xa80dd309) { IDirect3DDevice9_GetPixelShaderConstantF(d, 3, o, 1); float c[4]; if (!gdFlash(o, c)) return 0; IDirect3DDevice9_SetPixelShaderConstantF(d, 3, c, 1); return 3; } if (psHash(ps) != 0x111bda61) return 0;'),
        ('if (blk) IDirect3DDevice9_SetPixelShaderConstantF(d, 2, blc, 1);','if (blk) IDirect3DDevice9_SetPixelShaderConstantF(d, blk == 3 ? 3 : 2, blc, 1);')],
    'grade.h':[('{ .003f, .06f }','{ .003f, .06f, q4 ? gdNight() : 0 }'),('IDirect3DBaseTexture9 *o[4] = { 0 };','IDirect3DBaseTexture9 *o[6] = { 0 };'),
        ('ok; IDirect3DDevice9_GetRenderTarget(d, 0, &rt);','ok, q4 = aoR && aoR->r[aZ] && aoZf == frameNo && giR && giR->r[gQ] && !giBad; IDirect3DDevice9_GetRenderTarget(d, 0, &rt);'),
        ('DWORD q[7], m[2][9];','DWORD q[7], m[4][9];'),
        ('for (int i = 0; i < 2; i++) { IDirect3DDevice9_GetTexture(d, 2 + i, &o[2 + i]);','for (int i = 0; i < 4; i++) { IDirect3DDevice9_GetTexture(d, 2 + i, &o[2 + i]);'),
        ('for (int i = 0; i < 2; i++) { IDirect3DDevice9_SetTexture(d, 2 + i, o[2 + i]);','for (int i = 0; i < 4; i++) { IDirect3DDevice9_SetTexture(d, 2 + i, o[2 + i]);'),
        ('for (int i = 0; i < 4; i++) if (o[i])','for (int i = 0; i < 6; i++) if (o[i])'),
        ('IDirect3DDevice9_SetPixelShader(d, (void *)r[cPF]);','giTex(d, 4, q4 ? giR->r[gQ] : 0, 1); giTex(d, 5, q4 ? aoR->r[aZ] : 0, 0); IDirect3DDevice9_SetPixelShader(d, (void *)r[cPF]);'),('z ? GRSKY : 0 }, { aoP[0], aoP[1] }','z ? GRSKY : 0, gdForce() }, { aoP[0], aoP[1], GD_SPLIT, GD_ROOF }'),
        ('giTex(d, 3, 0, 0);','giTex(d, 3, z ? aoR->r[aZ] : 0, 0);')],
    # The tint texture of the last frame: the repeated definitions are the ones ao.h and grade.h make later.
    'gi.h':[('static void clar(Dev *d, IDirect3DSurface9 *dst) {','static AoR *cgR; static int cgB;\nstatic void clar(Dev *d, IDirect3DSurface9 *dst) {'),
        ('float k[4] = { LV(43, CLM), LV(44, CLF), LV(45, CLL), LV(46, CLS_) }','float k[8] = { LV(43, CLM) + GD_BAND*gdForce(), LV(44, CLF), LV(45, CLL), LV(46, CLS_), GD_SUN*gdForce() }'),
        ('IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k, 1); IDirect3DDevice9_SetRenderTarget(d, 0, dst);','IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k, 2); giTex(d, 3, cgR ? cgR->r[1 + cgB] : 0, 0); IDirect3DDevice9_SetRenderTarget(d, 0, dst);'),
        ('SetRenderState(d, D3DRS_COLORWRITEENABLE, 15); for (int i = 0; i < 3; i++)','SetRenderState(d, D3DRS_COLORWRITEENABLE, 15); for (int i = 0; i < 4; i++)')]}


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
