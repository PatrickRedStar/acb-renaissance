#!/usr/bin/env python3
"""Replay shader generation with the owner's local files, without D3D.
Only hashes and counts leave memory. No shader payloads are exported."""
from pathlib import Path
import subprocess as sp
import tempfile
import sys

DRIVER=r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned DWORD,UINT;
typedef unsigned char BYTE;
typedef int HRESULT,Dev,IDirect3DPixelShader9;
static float sq(float x) { return __builtin_sqrtf(x); } /* for plaster.h */
#include "sun_ps.h"
static DWORD raw[1145],middle[12288],final[16384];
static UINT used;
#define IDirect3DPixelShader9_GetFunction(p,a,z) (memcpy((a),raw,sizeof raw),*(z)=sizeof raw,0)
#define IDirect3DDevice9_CreatePixelShader(d,code,dst) (assert(m<=12288), memcpy(middle,(code),m*4),used=m,*(dst)=ps,0)
#define Log(...) ((void)0)
"""
MAIN=r"""
int main(void){
    int ps=1;
    assert(fread(raw,4,1145,stdin)==1145 && fgetc(stdin)==EOF);
    int in[16],pos;
    UINT first,temps;
    DWORD mask[16];
    int lay=wallScan(raw,1145,&first,&temps,in,mask,&pos);
    assert(lay==1);
    /* Same sunlight marker as wallOf(). */
    int sun=0;
    for(UINT i=1;i<1145 && raw[i]!=0xffff;){
        DWORD op=raw[i]&0xffff;
        if(op==0xfffe){i+=1+((raw[i]>>16)&0x7fff); continue;}
        if(op==8 && i+3<1145 && (raw[i+3]&0x700018ff)==0x20000034) sun=1;
        i+=1+((raw[i]>>24)&15);
    }
    assert(sun && wallPS(NULL,&ps,1,lay,sun)==&ps);
    UINT n=sunCut(middle,used,final,16384);
    assert(used==2627 && n==4177);
    assert(fwrite(middle,4,used,stdout)==used && fwrite(final,4,n,stdout)==n);
}
"""

def fnv(data):
    h=2166136261
    for b in data:h=((h^b)*16777619)&0xffffffff
    return '%08x'%h

def check(gfx,shaders):
    if not __debug__:raise ValueError('Run without -O')
    def defines(src,*prefix):
        return '\n'.join(line.strip() for line in src.splitlines() if line.strip().startswith(prefix))+'\n'
    walls=(gfx/'walls.h').read_text()
    sun=(gfx/'sun.h').read_text()
    blades=(gfx/'blades.c').read_text()
    lit=(gfx/'lit.h').read_text()
    begin=sun.index('static UINT sunCut(')
    code=DRIVER+defines(sun,'#define SUN_T(','#define SUN_K(')+sun[begin:sun.index('\n}',begin)+2]+'\n'
    code+=defines(blades,'#define SW(','enum { XYZW =','#define OP2(','#define OP3(','#define OP4(')
    code+=defines(lit,'#define LITA ')+lit[lit.index('static int litFind('):]+'\n'
    code+=defines(walls,'#define W')
    code+=walls[walls.index('static int wallSlots('):walls.index('static Wsh *wallOf(')]+MAIN
    raw=(shaders/'90aab900.ps').read_bytes()
    if len(raw)!=1145*4 or fnv(raw)!='90aab900':raise ValueError('Unknown source program')
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/'lineage'
        sp.run(['clang','-O1','-std=c11','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                '-I',gfx,'-x','c','-','-o',exe,'-lm'],input=code.encode(),check=True,timeout=20)
        data=sp.check_output([exe],input=raw,timeout=10)
        values=[]
        for key,part in [('4eb31da4',data[:2627*4]),('a46c447d',data[2627*4:])]:
            path=shaders/(key+'.ps')
            if fnv(part)!=key:raise ValueError('Generated program differs from expected '+key+' (got '+fnv(part)+')')
            if path.exists():
                if path.read_bytes()!=part:raise ValueError('Local program differs from replay '+key)
                values.append(key+' exact')
            else: values.append(key+' hash')
        print('Replayed 90aab900 (lay=1, have=1) -> '+' -> '.join(values))

if __name__=='__main__':check(Path(sys.argv[1]),Path(sys.argv[2]))
