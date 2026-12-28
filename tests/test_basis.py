#!/usr/bin/env python3
"""Check both actual SM3 vertex declarations without starting D3D.
Requires the owner's original local vertex programs in the lab directory.
The transformed bytecode is never stored in the repository."""
import math
import re
import struct
from pathlib import Path
import subprocess as sp
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
DRIVER=r"""
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
typedef unsigned DWORD;
#include "stone_vs.h"
int main(int argc,char **argv) {
    assert(argc==3);
    int color=atoi(argv[1]), tilt=atoi(argv[2]);
    DWORD src[458], dst[SW_PROGRAM_WORDS];
    unsigned n=fread(src,4,458,stdin);
    int layered=n==455u+3u*color;
    assert((layered || n==417u+3u*color) && fgetc(stdin)==EOF);
    assert(!layered || !swVertexProgram(dst,SW_PROGRAM_WORDS,src,n,color,1));
    assert(!swVertexProgram(dst,SW_PROGRAM_WORDS,src,n,!color,tilt));
    assert(!swVertexProgram(dst,n-1,src,n,color,tilt));
    assert(!swVertexProgram(dst,n,src,n,color,1));
    unsigned k=(layered?191:172)+3*color+11;
    src[k]^=1;
    assert(!swVertexProgram(dst,SW_PROGRAM_WORDS,src,n,color,tilt));
    src[k]^=1;
    unsigned words=swVertexProgram(dst,SW_PROGRAM_WORDS,src,n,color,tilt);
    assert(words==(tilt?n+60u:n));
    assert(fwrite(dst,4,words,stdout)==words);
}
"""

def simulate(code,inputs):
    # Only the position unpack and slope instructions before the sign test.
    regs=dict(inputs)
    def arg(s):
        name,_,sel=s.lstrip('-').partition('.')
        sign=-1 if s.startswith('-') else 1
        sel=(sel*4)[:4] or 'xyzw'
        return [sign*regs[name]['xyzw'.index(c)] for c in sel]
    for line in code:
        op,body=line.split(' ',1)
        dst,*src=body.split(', ')
        key,_,mask=dst.partition('.')
        a,*rest=[arg(s) for s in src]
        r=regs.setdefault(key,[0]*4)
        for tag in mask:
            i='xyzw'.index(tag)
            if op=='rsq': r[i]=1/math.sqrt(abs(a[i]))
            elif op=='add':r[i]=a[i]+rest[0][i]
            elif op=='mul':r[i]=a[i]*rest[0][i]
            elif op=='mad':r[i]=a[i]*rest[0][i]+rest[1][i]
            else:raise ValueError(line)
    return [regs['r'+str(i)][:3] for i in range(4)]

def cross(a,b):
    return [a[i-2]*b[i-1]-a[i-1]*b[i-2] for i in range(3)]

def exercise(asm,color,tilt,layered=False):
    start=next(i for i,s in enumerate(asm) if s.startswith('mad r0.xyz, v'))
    end=next(i for i,s in enumerate(asm) if s.startswith('slt r1.w,'))
    assert f'dcl_texcoord6 v{5+color}' in asm and (('dcl_color v5' if layered else 'dcl_color v3') in asm)==bool(color)
    assert asm[end]=='slt r1.w, -v0.w, v0.w'
    code=asm[start:end]
    # Constants and input slots differ between the two families.
    unpack='c5' if layered and color else 'c4'
    basis=2 if layered else 3+color
    if layered: assert any(s.startswith('mad r5.xzw, v2.w,') for s in asm) and 'mov r5.y, v3.w' in asm
    assert len(code)==(21 if tilt else 7)
    count=0
    for axis in range(3):
        for sign in (-1,1):
            n=[int(axis==j)*sign for j in range(3)]
            t=[int((axis+1)%3==j) for j in range(3)]
            b=cross(n,t)
            for x,y in [(0,0),(-127,127),(127,0),(0,127),(-15,-92),(34,21)]:
                for fade in (0.,.125,.5,1.):
                    p=x*fade*.20/127*tilt
                    q=y*fade*.20/127*tilt
                    args={unpack:[0,-127,1/127,1],'c255':[fade,fade*.2/127,0,0],
                          'v0':[1,2,3,sign],f'v{5+color}':[.01,-.02,.03,1],
                          f'v{basis}':[127+v*127 for v in n]+[127+x],
                          f'v{basis+1}':[127+v*127 for v in t]+[127+y]}
                    actual=simulate(code,args)
                    normal=[(v+p*w+q*z)/math.sqrt(1+p*p+q*q) for v,w,z in zip(n,t,b)]
                    tangent=[(w-p*v)/math.sqrt(1+p*p) for v,w in zip(n,t)]
                    expected=[[1+.01*fade,2-.02*fade,3+.03*fade],normal,tangent,cross(normal,tangent)]
                    for a,e in zip(actual,expected):
                        assert max(abs(u-v) for u,v in zip(a,e))<1e-6,(a,e)
                    count+=1
    return count

def check(lab):
    if not __debug__:raise ValueError('Run without -O')
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        body=(ROOT/'tests/stone.c').read_text().split('static const DWORD slope_ps[] = {')[1].split('};')[0]
        words=[int(token,16) for token in re.findall(r'0x[0-9a-f]{8}',body)]
        probe=struct.pack('<%dI'%len(words),*words)
        sampler=sp.check_output(['vkd3d-compiler','-x','d3dbc','-b','spirv-binary','-o','-'],
                                input=probe,timeout=10)
        sp.run(['spirv-val','-'],input=sampler,check=True,timeout=10)
        exe=Path(tmp)/'basis'
        sp.run(['clang','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                '-Wall','-Werror','-std=c11','-I',ROOT/'next/surfaces','-x','c','-','-o',exe],
                input=DRIVER.encode(),check=True,timeout=20)
        total=0
        for color,name in enumerate(('3ca97557.vs','4d76bef0.vs')):
            local=(lab/name).read_bytes()
            for tilt in (0,1):
                data=sp.check_output([exe,str(color),str(tilt)],input=local,timeout=5)
                cmd=['vkd3d-compiler','-x','d3dbc','-b']
                asm=sp.check_output(cmd+['d3d-asm','-o','-'],input=data,timeout=10).decode().splitlines()
                binary=sp.check_output(cmd+['spirv-binary','-o','-'],input=data,timeout=10)
                sp.run(['spirv-val','-'],input=binary,check=True,timeout=10)
                total+=exercise(asm,color,tilt)
        for color,name in enumerate(('f46bd9c9.vs','eccbb5a1.vs')):
            if not (lab/name).is_file(): continue
            data=sp.check_output([exe,str(color),'0'],input=(lab/name).read_bytes(),timeout=5)
            cmd=['vkd3d-compiler','-x','d3dbc','-b']
            asm=sp.check_output(cmd+['d3d-asm','-o','-'],input=data,timeout=10).decode().splitlines()
            binary=sp.check_output(cmd+['spirv-binary','-o','-'],input=data,timeout=10)
            sp.run(['spirv-val','-'],input=binary,check=True,timeout=10)
            total+=exercise(asm,color,0,True)
            print('Validated two-layer program',name)
        print(f'Validated slope probe, 4 local vertex programs, {total} basis and position cases, SPIR-V OK.')

if __name__=='__main__':check(Path(sys.argv[1]))
