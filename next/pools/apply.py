"""Reduce ripple amplitude for one puddle material in a private y6 copy."""
from pathlib import Path
import shutil

ROOT=Path(__file__).resolve().parent

def patch(text):
    wet='static void wet(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {'
    own='int own1 = samples(ps) >> 1 & 1;'
    ripple='k[5][0] = kind == 2 ? .035f : LV(29, .1f);'
    submit=('IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 7); '
            'IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 7); '
            'IDirect3DDevice9_SetPixelShader(d, wtPS[c->pos]); '
            '{ int q = kind == 2 && wpCur, a = q ? wpCur->a : 0, z = q ? wpCur->z : 0; '
            'base(d, t, b, mi, nv, s + 3*a, n - a - z); } '
            'IDirect3DDevice9_SetPixelShader(d, ps); '
            'IDirect3DDevice9_SetPixelShaderConstantF(d, 190, old[0], 7);')
    # Keep the original calls, order and pad trimming. Only record a draw
    # after both shader and constants were bound and restored successfully.
    checked='''HRESULT poolState = IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 7);
    poolState |= IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 7);
    poolState |= IDirect3DDevice9_SetPixelShader(d, wtPS[c->pos]);
    int q = kind == 2 && wpCur, a = q ? wpCur->a : 0, z = q ? wpCur->z : 0;
    HRESULT poolDraw = base(d, t, b, mi, nv, s + 3*a, n - a - z);
    poolState |= IDirect3DDevice9_SetPixelShader(d, ps);
    poolState |= IDirect3DDevice9_SetPixelShaderConstantF(d, 190, old[0], 7);
    poolNote(poolAdjusted, n - a - z, poolState, poolDraw);'''
    for anchor,replacement in (
        (wet,'#include "pools.h"\n'+wet),
        (own,'DWORD poolUsed = samples(ps); int own1 = poolUsed >> 1 & 1;'),
        (ripple,ripple+'\n    int poolAdjusted = poolAdjust(k,kind,wpCur!=0,poolUsed,key);'),
        (submit,checked)):
        if text.count(anchor)!=1:
            raise ValueError('Unexpected puddle integration point '+anchor[:48])
        text=text.replace(anchor,replacement)
    return text

def apply(g):
    wet=g/'wet.h'
    if wet.resolve()==ROOT.parents[1]/'upstream/gfx/wet.h':
        raise ValueError('Use a build copy')
    if (g/'pools.h').exists():
        raise ValueError('Already patched')
    text=patch(wet.read_text())
    shutil.copyfile(ROOT/'pools.h',g/'pools.h')
    wet.write_text(text)
