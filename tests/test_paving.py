#!/usr/bin/env python3
"""Exercise the actual SM3 fragments on CPU. Optional positional WIDE file stays local."""
import math
from pathlib import Path
import shutil
import struct
import subprocess as sp
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / 'upstream/gfx'
HEADER = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned DWORD,UINT;
typedef unsigned char BYTE;
#include "paving_shader.h"
#include "sun_ps.h"
'''
DRIVER = r'''
int main(int argc, char **argv) {
    DWORD in[RP_IN], out[RP_MAX], soft[8192];
    DWORD k[]={0x672b6a85,0xec862f5e,0x55b92664,0x329d5179};
    assert(rpFamily(k)==1);
    for(int i=0;i<4;i++){ k[i]^=1; assert(!rpFamily(k)); k[i]^=1; }
    k[1]=0xa4ab8819; assert(!rpFamily(k));
    k[3]=0x25beef0d; assert(rpFamily(k)==2);
    k[1]=0x58cfcca4; k[3]=0xa81d52d0; assert(rpFamily(k)==3);
    k[1]=0xbfd9f6bb; k[3]=0x019539dd; assert(!rpFamily(k));
    unsigned delta=0;
    for(int p=0;p<3;p++){
        DWORD f[128];
        unsigned count=rpInsert(f,p);
        assert(count<=128 && fwrite(f,4,count,stdout)==count);
        delta+=count;
    }
    assert(delta+RP_IN<=RP_MAX);
    if(argc==1) return 0;
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(in,4,RP_IN,f)==RP_IN && fgetc(f)==EOF);
    fclose(f);
    unsigned n=sunCut(in,RP_IN,soft,8192);
    assert(n==3098 && rpHash(soft,n)==0x1076b2cd);
    assert(!rpPatch(in,RP_IN-1,out,RP_MAX));
    assert(!rpPatch(in,RP_IN,out,RP_MAX-1));
    in[700]^=1; assert(!rpPatch(in,RP_IN,out,RP_MAX)); in[700]^=1;
    n=rpPatch(in,RP_IN,out,RP_MAX);
    assert(n==RP_IN+delta && out[n-1]==0xffff);
    f=fopen("wide.ps","wb"); assert(f && fwrite(out,4,n,f)==n); fclose(f);
    unsigned m=sunCut(out,n,soft,8192);
    assert(m==3098+delta && soft[m-1]==0xffff);
    fprintf(stderr,"WIDE %u words, soft %u words, soft id %08x\n",n,m,rpHash(soft,m));
    f=fopen("soft.ps","wb"); assert(f && fwrite(soft,4,m,f)==m); fclose(f);
    return 0;
}
'''

def compile_fragments(temp, source):
    sun = (GFX/'sun.h').read_text()
    start = sun.index('static UINT sunCut(')
    defs = '\n'.join(x for x in sun.splitlines() if x.startswith(('#define SUN_T(', '#define SUN_K(')))
    (temp/'test.c').write_text(HEADER+defs+'\n'+sun[start:sun.index('\n}',start)+2]+DRIVER)
    sp.run(['clang','-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',
            '-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',GFX,
            '-I',ROOT/'next/paving','test.c','-o','test'],cwd=temp,check=True)
    data = sp.check_output(['./test', *source],cwd=temp)
    # Standalone fixture avoids the unsupported legacy v9 signature.
    pre=[0xffff0300]
    for j in (0,4,5,6,7):
        pre.extend([0x0200001f,0x80000005+(j<<16),0x900f0000+j])
    for j in (0,2):
        pre.extend([0x0200001f,0x90000000,0xa00f0800+j])
    init=[0x02000001,0x800f000d,0x90e40004]
    for r,j in ((1,0),(4,2)):
        init.extend([0x03000042,0x800f0000+r,0x90e40000,0xa0e40800+j])
    # Diffuse red and alpha, normal alpha in green.
    post=[0x02000001,0x80020004,0x80ff0001,0x02000001,0x800f0800,0x80e40004,0xffff]
    pack=lambda w:struct.pack('<%dI'%len(w),*w)
    # Phase 0 has one 3-word declaration and two 6-word definitions.
    assert struct.unpack_from('<I',data,60)[0]==0x03000008
    (temp/'test.ps').write_bytes(pack(pre)+data[:60]+pack(init)+data[60:]+pack(post))
    vs=[0xfffe0300]
    semantics=[0x80000000]+[0x80000005+(j<<16) for j in (0,4,5,6,7)]
    for base in (0x900f0000,0xe00f0000):
        for j,semantic in enumerate(semantics):
            vs.extend([0x0200001f,semantic,base+j])
    for j in range(len(semantics)):
        vs.extend([0x02000001,0xe00f0000+j,0x90e40000+j])
    (temp/'test.vs').write_bytes(pack(vs+[0xffff]))
    if shutil.which('vkd3d-compiler'):
        if source:
            for name in ['wide.ps','soft.ps']:
                asm=sp.check_output(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm',name],cwd=temp)
                assert asm.count(b'texldd ')>=3 and b'dcl_2d s7' in asm and b'lrp r1.xyzw, r16.w' in asm
            print('Decoded WIDE and soft in D3D assembly')
        if shutil.which('spirv-val'):
            for name in ['test.ps','test.vs']:
                sp.run(['vkd3d-compiler','-x','d3dbc','-b','spirv-binary',name,'-o','test.spv'],
                       cwd=temp,check=True)
                sp.run(['spirv-val','test.spv'],cwd=temp,check=True)
            print('Standalone fragments validated in SPIR-V')
    return struct.unpack('<%dI'%(len(data)//4),data)

R,V,C,S = 0,0x10000000,0x20000000,0x20000800
def key(q):
    return q & 0x70001fff

def execute(code, eye, height):
    uv = [.45,.47,.12,.13]
    regs = {V:uv, V+5:[1,0,0,0], V+6:[0,1,0,0], V+7:[0,0,1,0],
            13:[*eye,0],1:[.6,.5,.4,.32],4:[.12,.34,.56,.67]}
    dx,dy = [.001,0]*2,[0,.002]*2
    taps = []
    def read(q):
        raw = regs[key(q)]
        mod = (q>>24)&15
        f = {0:float,1:lambda x:-x,11:abs}[mod]
        return [f(raw[(q>>(16+2*j))&3]) for j in range(4)]
    i=0
    while i<len(code):
        op,n=code[i]&65535, (code[i]>>24)&15
        dest,*args=code[i+1:i+1+n]
        i+=1+n
        if op==31:
            assert key(args[0])==S+7
            continue
        if op==81:
            result=struct.unpack('<4f',struct.pack('<4I',*args))
        elif op in (66,93):
            coords = read(args[0])[:2]
            slot = key(args[1])-S
            if op==93:
                assert read(args[2])[:2]==dx[:2] and read(args[3])[:2]==dy[:2]
            taps.append((slot,coords))
            result=[height]*4 if slot==7 else [*coords,.8,.91]
        elif op in (91,92):
            assert read(args[0])==uv[:2]*2
            result=dx if op==91 else dy
        else:
            operands=[read(q) for q in args]
            if op==8:
                result=[sum(a*b for a,b in list(zip(*operands))[:3])]*4
            else:
                func={4:lambda a,b,c:a*b+c,5:lambda a,b:a*b,6:lambda a:1/a,
                      7:lambda a:1/math.sqrt(a),11:max,18:lambda a,b,c:a*b+(1-a)*c}[op]
                result=[func(*v) for v in zip(*operands)]
        out=regs.setdefault(key(dest),[0.]*4)
        for j in range(4):
            if (dest>>(16+j))&1:
                out[j]=max(0,min(1,result[j])) if dest&0x100000 else result[j]
    assert i==len(code) and [t[0] for t in taps]==[7,7,0,2]
    assert taps[0][1]==uv[:2] and taps[1][1]==taps[2][1]==taps[3][1]
    assert regs[4][3]==.67 and regs[V]==uv and regs[13]==[*eye,0]
    dist=max(math.sqrt(.025),math.hypot(*eye))
    fade=min(1,max(0,1.35-.1*dist))
    assert abs(regs[1][3]-(.32*(1-fade)+.91*fade))<1e-6
    amount=(height*.012-.0072)*fade/max(abs(eye[2]),.6*dist+.025)
    xy=[uv[0]+eye[0]*amount,uv[1]-eye[1]*amount]
    assert math.dist(taps[1][1],xy)<1e-7 and math.dist(taps[1][1],uv[:2])<.01201
    for reg,base,shade in [(1,[.6,.5,.4],1),(4,[.12,.34,.56],height*.27+.849)]:
        expected=[a*(1-fade)+b*shade*fade for a,b in zip(base,[*xy,.8])]
        assert math.dist(regs[reg][:3],expected)<1e-6

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as work:
        code=compile_fragments(Path(work),[str(Path(x).resolve()) for x in sys.argv[1:]])
        for eye in ((1,1,2),(0,0,0),(0,0,-1),(-1,1,.001),(8.5,0,0),(13.5,0,0),(30,10,5)):
            for h in (0,.37,.6,1):
                execute(code,eye,h)
        print('Paving: 28 SM3 numeric cases OK, %d added words'%len(code))
