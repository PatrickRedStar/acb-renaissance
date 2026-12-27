#!/usr/bin/env python3
"""Install the optional local atmosphere pass in a clean y6 source COPY."""
import argparse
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


def apply(g):
    g=Path(g).resolve(strict=True)
    if not (g/'blades.c').is_file() or (g/'light.h').is_symlink():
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
    wfLight(d,dst,wfSkyNight(dy<=0 ? 0 : nt));
#endif
''')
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
    files={name:(ROOT/name).read_bytes() for name in ('waft.h','waft_math.h','waft_code.h')}
    if not all(name in generated for name in ['WfPixelCode','WfVertexCode']):
        raise ValueError('Missing precompiled shaders')
    if any((g/name).exists() or (g/name).is_symlink() for name in files):
        raise ValueError('Conflicting waft files')
    for name,data in files.items():
        (g/name).write_bytes(data)
    (g/'light.h').write_text(light,encoding='utf-8')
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
