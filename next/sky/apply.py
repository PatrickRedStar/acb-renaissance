"""No hatching on soft cloud edges, standing or after a turn. Repairs the history of sky.h, recompiles SkMx.

The ray start came from interleaved gradient noise on the quarter grid: stripes 3 to 5 screen pixels wide, which
skyup.hlsl cannot average away and which start at full strength wherever a turn uncovers the sky. The start is now
the same along a row and half a step apart between rows: with the four quarters of f*.25 every wave falls where the
four samples of skyup.hlsl cancel it, once all four are drawn. In a turn and just after it, and where there is no
history, two rows are averaged.
The share of the new could not go below .34, the drift of the clouds smeared a longer history. The history now moves
with the wind and is read with Catmull-Rom, so on a standing camera the share falls to .1 and edges stay sharp."""
from pathlib import Path
import re, shutil, struct, subprocess
HERE=Path(__file__).resolve().parent
MIX=[('Kh.x — доля нового */','Kh.x — доля нового, Kh.y — насколько смешать соседние строки */'),
     ('float4 old = tex2Dlod(H, float4(u, 0, 0)), nw = tex2Dlod(Q, float4(uv - (Ph.xy - .5)/Ph.zw, 0, 0)); float ok =',
      '''float2 x = u*Ph.zw - .5, f = frac(x), e = 1/Ph.zw, w0 = f*(-.5 + f*(1 - .5*f)), w2 = f*(.5 + f*(2 - 1.5*f)), w3 = f*f*(-.5 + .5*f), wc = 1 - w0 - w3, p = (floor(x) + .5)*e, pc = p + e*w2/wc, p0 = p - e, p3 = p + 2*e;
    float4 g = float4(w0, w3)*wc.yxyx, old = tex2Dlod(H, float4(pc, 0, 0)); float gc = wc.x*wc.y;      /* w is a share: no overshoot, so it stays bilinear */
    old.xyz = (old.xyz*gc + tex2Dlod(H, float4(p0.x, pc.y, 0, 0)).xyz*g.x + tex2Dlod(H, float4(pc.x, p0.y, 0, 0)).xyz*g.y + tex2Dlod(H, float4(p3.x, pc.y, 0, 0)).xyz*g.z + tex2Dlod(H, float4(pc.x, p3.y, 0, 0)).xyz*g.w)/(gc + dot(g, 1));
    float ok ='''),
     ('float2 m =','float2 c = uv - (Ph.xy - .5)/Ph.zw, d = float2(0, lerp(1, Kh.y, ok)/Ph.w); float4 nw = (tex2Dlod(Q, float4(c + d, 0, 0)) + tex2Dlod(Q, float4(c - d, 0, 0)))*.5; float2 m =')]
SKY=[('static HRESULT skVol(','#include "sky_state.h"\nstatic HRESULT skVol('),
     # px of sky.hlsl: nothing across, down the rows 52.9829189*.00583715*2*.808357 = half a turn
     ('g[10][2] = skW[0]/2; g[10][3] = skH[0]/2; g[14][0] = 1; k[14][0] = SKKQ;','g[10][2] = 0; g[10][3] = skH[0]*.808357f; g[14][0] = 1; skHist(k, skM[0], skH[0]);'),
     ('skM[q][i][j] = k[i][j]; } }\n','skM[q][i][j] = k[i][j]; if (!q) { skWd[0] = k[10][0]; skWd[1] = k[10][1]; if (!part) skMv = frameNo; } } }\n')]


def swap(s,pairs):
    for a,b in pairs:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    return s


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=15,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def apply(g):
    if (g/'sky_state.h').exists(): raise ValueError('Already patched')
    common,mix=(g/'ao/common.hlsl').read_text(),(g/'ao/skmix.hlsl').read_text()
    header=g/'ao_sh.h'; text=header.read_text(); line=re.compile(r'static const DWORD SkMx\[\] = \{([^}]*)\};'); found=line.findall(text)
    if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=compile_ps(common+mix): raise ValueError('Sky bytecode does not match its source')
    sky=swap((g/'sky.h').read_text(),SKY); code=compile_ps(common+swap(mix,MIX))
    header.write_text(line.sub('static const DWORD SkMx[] = { '+', '.join('0x%08x'%w for w in code)+' };',text))
    (g/'sky.h').write_text(sky); shutil.copyfile(HERE/'sky_state.h',g/'sky_state.h')
