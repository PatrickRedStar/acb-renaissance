#!/usr/bin/env python3
"""The relief of a wall must not stand in front of what the game hangs on that wall.
A made-up vertex program with the landmarks swVertexProgram looks for goes through it, the result is executed.
In the street the lead was 8.7 mm for a carved panel and 17 mm for a window, under a relief of 22 mm."""
import math,struct,subprocess as sp,sys,tempfile
from pathlib import Path
from test_basis import simulate
ROOT=Path(__file__).resolve().parents[1]; NEAR=.125; EDGE=math.cos(math.radians(80))
DRIVER=r"""
#include <stdio.h>
#include <assert.h>
typedef unsigned DWORD;
#include "stone_vs.h"
#ifndef SW_DEPTH      /* before the fix */
#define SW_DEPTH 1.f
#define SW_GRAZE 0.f
static float swNear(const float *z,const float *w) { (void)z; (void)w; return 0; }
#endif
static void put(DWORD *d,int at,int n,const DWORD *w) { for(int i=0;i<n;i++) d[at+i]=w[i]; }
int main(void) {
    static const DWORD def[]={0x05000051,0xa00f0004,0x36800000,0xc2fe0000,0x3c010204,0x3f800000},      /* def c4, 2^-18, -127, 1/127, 1 */
        dcl[]={0x0200001f,0x80000000,0x900f0000,0x0200001f,0x80000003,0x900f0003,0x0200001f,0x80000006,0x900f0004,0x0200001f,0x80000000,0xe00f0000},
        unpack[]={0x03000005,0x80010000,0xa0000004,0x90ff0000,0x03000005,0x80070000,0x8b000000,0x90e40000,
                  0x03000002,0x80070001,0xa0550004,0x90e40003,0x03000005,0x80070001,0x80e40001,0xa0aa0004,
                  0x03000002,0x80070002,0xa0550004,0x90e40004,0x03000005,0x80070002,0x80e40002,0xa0aa0004,
                  0x03000005,0x80070003,0x80d20001,0x80c90002,0x04000004,0x80070003,0x80c90001,0x80d20002,0x81e40003,
                  0x0300000c,0x80080001,0x91ff0000,0x90ff0000},
        clip[]={0x02000001,0x80080000,0xa0ff0004,0x03000009,0xe0010000,0x80e40000,0xa0e40000,0x03000009,0xe0020000,0x80e40000,0xa0e40001,
                0x03000009,0x80040004,0x80e40000,0xa0e40002,0x03000009,0x80080004,0x80e40000,0xa0e40003},
        sun[]={0x03000009,0x80010005,0x80e40000,0xa0e40008},out[]={0x02000001,0xe00c0000,0x80e40004};
    DWORD src[417]={0xfffe0300},dst[SW_PROGRAM_WORDS]; int pos=172; src[416]=0xffff;
    put(src,1,6,def); put(src,7,12,dcl); put(src,pos,37,unpack); put(src,pos+60,19,clip); put(src,pos+138,4,sun); put(src,pos+142,3,out);
    unsigned n=swVertexProgram(dst,SW_PROGRAM_WORDS,src,417,0,0); assert(n>=420);
    const float w[4]={.6f,0,.8f,3},z[4]={.6f,0,.8f,3-.125f},odd[4]={0,1,0,0};
    fwrite((float[]){SW_DEPTH,SW_GRAZE,swNear(z,w),swNear(odd,w)},4,4,stdout); fwrite(dst,4,n,stdout); return 0;
}
"""
dot=lambda a,b:sum(x*y for x,y in zip(a,b))
def main(headers=ROOT/'next/surfaces'):
    with tempfile.TemporaryDirectory() as t:
        exe=Path(t)/'d'; sp.run(['clang','-std=c11','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Werror','-I',headers,'-x','c','-','-o',exe],input=DRIVER.encode(),check=True)
        data=sp.check_output([exe])
    keep,graze,near,odd=struct.unpack('<4f',data[:16])
    asm=[s.strip() for s in sp.check_output(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm','-o','-'],input=data[16:]).decode().splitlines()]
    code=[s for s in asm if not s.startswith(('vs_','def','dcl','nop','slt'))]
    def depth(eye,flat,rise,normal,amp,lip=(0,0,0)):
        """The camera looks from eye at the vertex. Returns place on screen, z/w and the way back along its view ray to the wall plane."""
        f=[a-b for a,b in zip(flat,eye)]; l=math.hypot(*f); f=[a/l for a in f]; r=[f[1],-f[0],0]; l=math.hypot(*r); r=[a/l for a in r]; u=[r[1]*f[2]-r[2]*f[1],r[2]*f[0]-r[0]*f[2],r[0]*f[1]-r[1]*f[0]]
        rows=[[*a,-dot(a,eye)] for a in (r,u,f)]; W=rows[2]; Z=[*W[:3],W[3]-NEAR]
        regs=simulate(code,{'c4':[2**-18,-127,1/127,1],'c0':rows[0],'c1':rows[1],'c2':Z,'c3':W,'c8':[1,0,0,0],'c12':[*eye,1],'v0':[*flat,1],'v3':[127+a for a in normal]+[127],'v4':[127]*4,'v5':[rise*a/math.hypot(*normal)+b for a,b in zip(normal,lip)]+[1],'c255':[1,0,near*(1-keep),graze*amp]})
        o=regs['o0']; return o[0]/o[3],o[1]/o[3],o[2]/o[3],o[3]
    count=0
    for amp in (.004,.022,.045):
        for angle in (0,30,60,75,80):
            for tilt in (0,.3):
                for dist in (1.5,4,12):
                    a=math.radians(angle); raw=[round(127*math.cos(tilt)),0,round(127*math.sin(tilt))]; n=[p/math.hypot(*raw) for p in raw]; s=[0,1,0]; flat=[5,-7,2]; eye=[p+dist*(math.cos(a)*x+math.sin(a)*y) for p,x,y in zip(flat,n,s)]
                    for lip in (0,-amp,amp):      # the edge of a roof or cornice also reaches along the wall
                      last=None
                      for rise in (0,.25*amp,amp):
                        out=[lip*rise/amp*p for p in s]; x,y,z,w=depth(eye,flat,rise,raw,amp,out); top=[p+rise*q+r for p,q,r in zip(flat,n,out)]; ray=[p-q for p,q in zip(top,eye)]
                        fwd=[p-q for p,q in zip(flat,eye)]; l=math.hypot(*fwd); real=dot(ray,fwd)/l; assert abs(w-real)<1e-9      # the place on the screen is that of the relief
                        # what hangs lead metres in front of the wall, seen through the same pixel
                        for lead in (.1*amp,.4*amp,.9*amp):
                            m=(lead-dot([p-q for p,q in zip(eye,flat)],n))/dot(ray,n); panel=1-NEAR/(real*m)
                            assert z>panel+1e-9 or rise==0 and z>panel,('the relief covers what hangs on the wall',amp,angle,dist,rise,lead,z,panel); count+=1
                        wall=1-NEAR/(real*dot([p-q for p,q in zip(flat,eye)],n)/dot(ray,n)); assert z<wall+1e-9 and (not rise or z<wall),('behind the flat wall',z,wall)
                        order=wall-z; assert last is None or order>last,'a higher stone must stay in front of a lower one'; last=order
    # an eye almost in the wall plane, or in the relief: still a finite depth, before the far end
    for eye in ([5.001,-3,2],[5.02,-7.13,2],[4.9,-3,2]):
        x,y,z,w=depth(eye,[5,-7,2],.022,[127,0,0],.022); assert z<1
    assert abs(near-NEAR)<1e-6 and odd==0
    print('relief depth OK,',count,'views of things on a wall')
if __name__=='__main__': main(*sys.argv[1:])      # another folder: the check of an older stone_vs.h
