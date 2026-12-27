#!/usr/bin/env python3
"""Install the optional local atmosphere pass in a clean y6 source COPY."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess

ROOT=Path(__file__).resolve().parent


def compile_hlsl():
    source=(ROOT/'waft.hlsl').read_bytes()
    result=['/* Generated exclusively from waft.hlsl. */']
    for name,profile,define,version in [
        ('WfVertexCode','vs_3_0',b'#define WAFT_VS\n',0xfffe0300),
        ('WfPixelCode','ps_3_0',b'',0xffff0300),
    ]:
        bytecode=subprocess.run(
            ['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p',profile,'-e','main','-o','-'],
            input=define+source,stdout=subprocess.PIPE,timeout=15,check=True).stdout
        words=struct.unpack('<%dI'%(len(bytecode)//4), bytecode)
        if len(words)<8 or words[0]!=version or words[-1]!=0xffff:
            raise ValueError(f'Bad shader {profile}')
        result.append(f'static const DWORD {name}[] = {{')
        for n in range(0,len(words),8):
            result.append('    '+','.join('0x%08x'%w for w in words[n:n+8])+',')
        result.append('};')
    return '\n'.join(result)+'\n'


def post_guard(ao,light):
    decl='static void light(Dev *d, IDirect3DSurface9 *dst, D3DFORMAT f)'
    enter='static void ao(Dev *d, IDirect3DSurface9 *dst) {'
    call='light(d, dst, e.Format); taa(d, dst);'
    start='    int b0 = busy; busy = 1; IDirect3DDevice9_SetRenderTarget(d, 0, aoRT);'
    end='baseSR(d, dst, 0, (IDirect3DSurface9 *)aoR->r[aCs], 0, D3DTEXF_NONE);'
    tail=('    IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetTexture(d, 1, 0);\n'
          '    if (rt0) IDirect3DDevice9_SetRenderTarget(d, 0, rt0); '
          'IDirect3DDevice9_SetDepthStencilSurface(d, ds0); IDirect3DStateBlock9_Apply(sb);')
    if light.count(decl)!=1 or any(ao.count(x)!=1 for x in (enter,start,end,call,tail)):
        raise ValueError('Review the light and post-processing call sites')
    first,last=ao.index(start),ao.index(end)+len(end)
    # Both original versions have the same two lines. Reject edits within
    # the block as well as a changed call order.
    original='1e956ebcd6d767af92b9d32fbfdd8e523748a6d1336a6693798bb7176f978d9b'
    if not (ao.index(enter)<first<last<ao.index(call)<ao.index(tail) and
            hashlib.sha256(ao[first:last].encode()).hexdigest()==original):
        raise ValueError('Review the original depth and colour transfers')
    ao=ao[:first]+'''    int b0=busy;
    busy=1;
    int postError=wfBeginPost(d,dst);
    if (postError) goto wfAbort;
'''+ao[last:]
    ao=ao.replace(enter,'#include "post_state.h"\n'+enter)
    ao=ao.replace(call,'''light(d, dst, e.Format, &postError);
    if (postError) goto wfAbort;
    taa(d, dst);''')
    ao=ao.replace(tail,'''    goto wfUnbind;
wfAbort:
    busy=b0;
    wfPostFault(postError);
wfUnbind:
    wfRestorePost(d,rt0,ds0,sb);''')
    return ao,light.replace(decl,decl[:-1]+', int *postError)')


def apply(g):
    g=Path(g).resolve(strict=True)
    if not (g/'blades.c').is_file() or any((g/n).is_symlink() for n in ('light.h','sky.h','ao.h')):
        raise ValueError('Expected a local gfx source copy')
    light=(g/'light.h').read_text(encoding='utf-8')
    ao=(g/'ao.h').read_text(encoding='utf-8')
    if ('IUnknown *r[16]' not in ao or not re.search(r'light\(d, dst, e\.Format\);\s*taa\(d, dst\);',ao)
            or 'lGl, lLs, lPt };' not in light or 'waft.h' in light):
        raise ValueError('Review the y6 resource table and pass order')
    include='#include "lamp.h"'
    create='h |= IDirect3DDevice9_CreatePixelShader(d, LtPt, (void *)&r[lPt]);'
    draw='halos(d, dst, nt);'
    for anchor in (include,create,draw):
        if light.count(anchor)!=1:
            raise ValueError(f'Missing or ambiguous light.h anchor {anchor!r}')
    light=light.replace(include,include+'''
#ifndef ACB_WAFT
#define ACB_WAFT 1
#endif
#if ACB_WAFT
#include "waft.h"
static float wfSkyNight(float night);
#endif''')
    light=light.replace(create,create+'''
#if ACB_WAFT
    if (!FAILED(h)) wfMake(d,r);
#endif''')
    light=light.replace(draw,draw+'''
#if ACB_WAFT
    *postError=wfLight(d,dst,wfSkyNight(dy<=0 ? 0 : nt));
#endif
''')
    ao,light=post_guard(ao,light)
    sky=(g/'sky.h').read_text()
    if not all(token in sky for token in ['skTod[2]', 'skF[2]', 'e.MultiSampleType ? 0 : 1']):
        raise ValueError('Check main sky time and camera layout')
    sky+='''
#if ACB_WAFT
static float wfSkyNight(float night) {
    return wfNight(night,frameNo-skF[0],skTod[0]);
}
#endif
'''
    generated=(ROOT/'waft_code.h').read_text(encoding='utf-8')
    files={name:(ROOT/name).read_bytes() for name in ('waft.h','waft_math.h','waft_code.h','post_state.h')}
    if not all(name in generated for name in ['WfPixelCode','WfVertexCode']):
        raise ValueError('Missing precompiled shaders')
    if any((g/name).exists() or (g/name).is_symlink() for name in files):
        raise ValueError('Conflicting waft files')
    for name,data in files.items():
        (g/name).write_bytes(data)
    (g/'light.h').write_text(light,encoding='utf-8')
    (g/'ao.h').write_text(ao,encoding='utf-8')
    (g/'sky.h').write_text(sky,encoding='utf-8')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('gfxdir',type=Path)
    parser.add_argument('--verify-compiler',action='store_true',
                        help='Recompile the bundled HLSL using vkd3d-compiler and compare')
    args=parser.parse_args()
    if args.verify_compiler and compile_hlsl()!=(ROOT/'waft_code.h').read_text():
        raise SystemExit('Shader compiler output differs')
    apply(args.gfxdir)
