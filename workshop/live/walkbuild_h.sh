#!/bin/bash
# walkbuild.sh ВЫХОД : модуль из репозитория + строка «ГДЕ x y z час» в журнале раз в 20 кадров, только для ходока walk.py
S=${ACB_TMP:-/tmp/acb-lab}; L=$(dirname "$(readlink -f "$0")"); export ACB_LIVE=$L; mkdir -p $S; rm -rf $S/walk; git clone -q $L/../.. $S/walk; cp -r $L/../../next/. $S/walk/next/; cp $L/../../tools/next.py $S/walk/tools/
python3 -I - $S/walk <<'P'
import sys; p=sys.argv[1]+'/tools/next.py'; s=open(p).read(); a="    dll=plugin(g,'gfx_roma01')\n"; assert s.count(a)==1
s=s.replace(a,'''    bl=g/'blades.c'; bl.write_text('#define LAB'+chr(10)+bl.read_text())
    b=(g/'ao.h').read_text(); k='    clar(d, dst);\\n'; assert b.count(k)==1
    b=b.replace(k,k+' if (frameNo % 15 == 0) Log("ГДЕ %d %d %d %d %d %d", (int)(cmE[0]*100), (int)(cmE[1]*100), (int)(cmE[2]*100), (int)(cmW[8]*1000), (int)(cmW[9]*1000), (int)(skTod[0]*2400));'+chr(10)); (g/'ao.h').write_text(b)
    b=bl.read_text(); k='    prContact(d, wetKey(wk_)); if'; assert b.count(k)==1; bl.write_text(b.replace(k,open(__import__('os').environ['ACB_LIVE']+'/probe.inc').read()+k))      # что лежит под камерой: ключи, слой травы
    b=(g/'walls.h').read_text(); k='    HRESULT h = IDirect3DDevice9_SetPixelShaderConstantF(d, 217, c__, 7);'; assert b.count(k)==1
    b=b.replace(k,'    if (lay == 4 && have == 3 || have == 7) { static DWORD T[64]; DWORD hs = key[2]*31 + key[3]; static int nT; float v[12]; IDirect3DDevice9_GetPixelShaderConstantF(d, 128, v, 3); for (int j = 0; j < 12; j++) hs = hs*16777619u ^ ((DWORD *)v)[j]; int i = 0; while (i < nT && T[i] != hs) i++; if (i == nT && nT < 64) { T[nT++] = hs; Log("СМЕСЬ %08x %08x c128 %d %d c129 %d %d %d %d c130 %d %d %d %d глубина %d %d из %d", key[2], key[3], (int)(v[0]*1e3f), (int)(v[1]*1e3f), (int)(v[4]*1e3f), (int)(v[5]*1e3f), (int)(v[6]*1e3f), (int)(v[7]*1e3f), (int)(v[8]*1e3f), (int)(v[9]*1e3f), (int)(v[10]*1e3f), (int)(v[11]*1e3f), (int)(c[10]*1e3f), (int)(c[11]*1e3f), (int)(m*1e6f)); } }' + chr(10) + k); b=b.replace(k,open(__import__('os').environ['ACB_LIVE']+'/ray.inc').read()+k); (g/'walls.h').write_text(b)
    b=(g/'sky.h').read_text(); k='st[6][0] = hr > 12'; assert b.count(k)==1; (g/'sky.h').write_text(b.replace(k,'st[6][0] = LB(62) ? 0 : hr > 12'))      # 62: горизонт как до слоя horizon
    b=(g/'wet.h').read_text(); k='    e->fr = frameNo;'; assert b.count(k)==1
    b=b.replace(k,'    if (kind == 1) { static int wn; DWORD zw = 9; IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); if (zw && wn < 60 && frameNo % 40 == 0) { wn++; Log("ВОДА тр %d z %d см x %d y %d пишет глубину %d глаз %d", n, (int)(e->p[2]*100), (int)e->p[0], (int)e->p[1], zw, (int)(cmE[2]*100)); } } '+k); k='for (int i = 0; i < 12; i++) k[i/4][i%4] = cmP[i];'; assert b.count(k)==1
    b=b.replace(k,'if (kind == 1 && frameNo % 60 < 5) { DWORD zw = 9; IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); float t_ = 0; for (int i = 0; i < 3; i++) t_ += (cmW[8+i] - cmP[8+i])*(cmW[8+i] - cmP[8+i]); Log("РЕКА кадр %d тр %d пишет %d старая %d новая %d глубина %d итог %d проход %d поворот %d", frameNo, n, zw, cmPF - frameNo, cmF - frameNo, aoZf - frameNo, aoDone - frameNo, aoF - frameNo, (int)(sq(t_)*1e5f)); } for (int i = 0; i < 12; i++) k[i/4][i%4] = LB(63) ? cmW[i] : cmP[i];'); (g/'wet.h').write_text(b)
    import subprocess,struct,re
    src=(g/'ao/common.hlsl').read_text()+(g/'ao/wet.hlsl').read_text(); k='    float4 h = float4(P + N*.03, 1);'; assert src.count(k)==1; k0='float3 N = normalize(cross('; assert src.count(k0)==1
    src=src.replace(k0,'float3 Q0 = P; '+k0).replace(k,"""    if (A.z < .5) { float4 g = float4(Q0, 1); float3 G = float3(dot(V0, g), dot(V1, g), dot(V2, g)); float H = E.z*L*(dep(UV(G))/max(G.z, .1) - 1);
        return float4(H < .02 ? float3(0,0,0) : H < .06 ? float3(0,0,1) : H < .1 ? float3(0,1,0) : H < .14 ? float3(0,1,1) : H < .18 ? float3(1,0,0) : H < .22 ? float3(1,1,0) : H < .26 ? float3(1,0,1) : float3(1,1,1), 1); }
"""+k)
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],input=src.encode(),stdout=subprocess.PIPE,check=True).stdout; w=struct.unpack('<%dI'%(len(raw)//4),raw)
    t=(g/'ao_sh.h').read_text(); t,n=re.subn(r'static const DWORD WetP\\[\\] = \\{[^}]*\\};','static const DWORD WetP[] = { '+', '.join('0x%08x'%x for x in w)+' };',t); assert n==1; (g/'ao_sh.h').write_text(t)
'''+a); open(p,'w').write(s)
P
cd $S/walk && rm -rf "$1" && python3 tools/next.py --out "$1" > $S/walk.log 2>&1 || { grep -v warning $S/walk.log | tail -5; exit 1; }; ls -la "$1/dist/gfx_roma01.dll" | cut -c20-70
