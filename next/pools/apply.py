"""Apply a bounded reflection variant to an isolated build of the mod."""
import hashlib
from pathlib import Path
import re
import shutil
import struct
import subprocess

ROOT=Path(__file__).resolve().parent
BASE='08622b24d74b565eaf0a37996588808b07af5c4d77c008048b1b1e4dde7178c5'
FILM='479124ad1ac43181cfa0c4f283fdc3475fac8a0427e2a4a2d081bfc34e83c5d3'


def change(source,anchor,replacement):
    if source.count(anchor)!=1:
        raise ValueError('Unexpected puddle integration point '+anchor[:48])
    return source.replace(anchor,replacement)


def code(header,name):
    matches=re.findall(r'static const DWORD '+name+r'\[\]\s*=\s*\{([^}]+)\};',header)
    if len(matches)!=1:
        raise ValueError('Unexpected shader table')
    return b''.join(struct.pack('<I',int(k,16)) for k in matches[0].strip().rstrip(',').split(','))


def variant(g):
    """Keep the original WetP for water and all other draws."""
    baseline=code((g/'ao_sh.h').read_text(),'WetP')
    if hashlib.sha256(baseline).hexdigest()!=BASE:
        raise ValueError('Unknown base shader')
    source=''.join((g/'ao'/name).read_text() for name in ('common.hlsl','wet.hlsl'))
    rows=[row for row in source.splitlines() if row.strip().startswith('float2 rp =')]
    if len(rows)!=1:
        raise ValueError('Missing ripple stage')
    source=change(source,rows[0],(ROOT/'film.hlsl').read_text())
    source=change(source,'(.1 + .008*j)','(.1 + .008*lerp(j,.5,foreshorten*.8))')
    source=change(source,'tex2Dlod(Cl, float4(saturate(u), 0, 0)).xyz','sceneLight')
    # A ray that dives behind something and finds nothing took the bright sky: light lines along every outline.
    source=change(source,', c = s.z > .1',', at = s.z > .1')
    source=change(source,' && d > .01 + .002*s.z && d < .35 + (t - o)*1.6 ? o +',' && d > .01 + .002*s.z ? o +')
    source=change(source,'tb = min(tb, c);','tb = min(tb, d < .35 + (t - o)*1.6 ? at : 1e6); behind = min(behind, at);')
    source=change(source,'tb = 1e6;','tb = 1e6, behind = 1e6;')
    source=change(source,'float hit = tb < 1e5 ? 1 : 0;',(ROOT/'film_behind.hlsl').read_text()+'    float hit = tb < 1e5 ? 1 : 0;')
    start='float far = dep(saturate(u))'
    source=change(source,start,(ROOT/'film_light.hlsl').read_text()+'\n    '+start)
    binary=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
                          input=source.encode(),stdout=subprocess.PIPE,timeout=20,check=True).stdout
    if hashlib.sha256(binary).hexdigest()!=FILM:
        raise ValueError('Unverified reflection shader '+hashlib.sha256(binary).hexdigest())
    words=struct.unpack('<%dI'%(len(binary)//4),binary)
    lines=['static const DWORD FilmP[] = {']
    for begin in range(0,len(words),8):
        lines.append('    '+','.join('0x%08x'%w for w in words[begin:begin+8])+',')
    return '\n'.join(lines+['};',''])


def patch(text):
    wet='static void wet(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {'
    own='int own1 = samples(ps) >> 1 & 1;'
    kind='int kind = wetOf(key, samples(ps)); if (!kind) return;'
    ripple='k[5][0] = kind == 2 ? .035f : LV(29, .1f);'
    submit=('IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 7); '
            'IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 7); '
            'IDirect3DDevice9_SetPixelShader(d, wtPS[c->pos]); '
            '{ int q = kind == 2 && wpCur, a = q ? wpCur->a : 0, z = q ? wpCur->z : 0; '
            'base(d, t, b, mi, nv, s + 3*a, n - a - z); } '
            'IDirect3DDevice9_SetPixelShader(d, ps); '
            'IDirect3DDevice9_SetPixelShaderConstantF(d, 190, old[0], 7);')
    # Never submit with an unbound shader or restore uninitialised constants.
    checked='''IDirect3DPixelShader9 *regular = wtPS[c->pos];
    IDirect3DPixelShader9 *chosen = filmSelect(d,regular,poolAdjusted,c->pos);
    int q = kind == 2 && wpCur;
    UINT a = q ? (UINT)wpCur->a : 0, z = q ? (UINT)wpCur->z : 0;
    UINT faces = a < n && z < n-a && a <= (0xffffffffu-s)/3u ? n-a-z : 0;
    HRESULT poolDraw = E_FAIL;
    HRESULT poolState = IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 7);
    if (SUCCEEDED(poolState)) {
        poolState = IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 7);
        if (SUCCEEDED(poolState)) {
            poolState = IDirect3DDevice9_SetPixelShader(d, chosen);
            if (FAILED(poolState) && chosen!=regular) {
                chosen=regular;
                poolState=IDirect3DDevice9_SetPixelShader(d,regular);
            }
            if (SUCCEEDED(poolState) && faces) poolDraw=base(d,t,b,mi,nv,s+3*a,faces);
            poolState |= IDirect3DDevice9_SetPixelShader(d,ps);
        }
        poolState |= IDirect3DDevice9_SetPixelShaderConstantF(d,190,old[0],7);
    }
    poolNote(poolAdjusted,faces,poolState,poolDraw);
    filmNote(chosen!=regular,c->pos,faces,poolState,poolDraw);'''
    for anchor,replacement in (
        (wet,'#include "pool_gate.h"\n#include "pools.h"\n#include "film_d9.h"\n'+wet),
        (kind,kind+' if (!poolReal(kind, samples(ps), key) && !poolEverywhere()) return;'),
        (own,'DWORD poolUsed = samples(ps); int own1 = poolUsed >> 1 & 1;'),
        (ripple,ripple+'\n    int poolAdjusted = poolAdjust(k,kind,wpCur!=0,poolUsed,key);'),
        (submit,checked)):
        text=change(text,anchor,replacement)
    return text


def apply(g):
    wet=g/'wet.h'
    if (ROOT.parents[1]/'upstream') in wet.resolve().parents:
        raise ValueError('Use a build copy')
    if any((g/name).exists() for name in ('pool_gate.h','pools.h','film_d9.h','film_code.h')):
        raise ValueError('Already patched')
    text=patch(wet.read_text())
    blades=g/'blades.c'
    anchor='    if (d->lpVtbl->DrawIndexedPrimitive == Draw) return;'
    c=change(blades.read_text(),anchor,anchor+'\n    filmRelease();')
    header=variant(g)
    for name in ('pool_gate.h','pools.h','film_d9.h'):
        shutil.copyfile(ROOT/name,g/name)
    (g/'film_code.h').write_text(header)
    blades.write_text(c)
    wet.write_text(text)
