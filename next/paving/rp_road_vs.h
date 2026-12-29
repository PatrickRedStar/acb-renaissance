/* In-memory adapter for the verified paving VS. Include after paving_shader.h.
   The extra stream supplies flat position, normal and tangent as three
   FLOAT3 elements in the original encoded units (TEXCOORD5, 6, 7).
   c255.x is the flat weight: 0 = full relief, 1 = flat. */
#ifndef ROME_RP_ROAD_VS_H
#define ROME_RP_ROAD_VS_H
#include <string.h>

#define RP_ROAD_VS_WORDS 503u

static unsigned rpRoadProgram(DWORD *dst,unsigned capacity,const DWORD *src,unsigned count) {
    enum { inputs=164, code=194, extra=3*3+3*(3+4+5) };
    const unsigned raised[3]={0,2,3};
    const unsigned decode[3]={198,202,210};
    if(!dst || !src || capacity<RP_ROAD_VS_WORDS || count!=458u ||
       src[0]!=0xfffe0300u || src[count-1]!=0x0000ffffu ||
       rpHash(src,count)!=0xeccbb5a1u) return 0;
    if(src[inputs]!=0x0200001fu || src[inputs+2]!=0xe00f0000u ||
       src[code]!=0x03000005u || src[code+3]!=0x90ff0000u) return 0;
    /* Only these three instructions read unmodified XYZ with an XYZ
       destination mask. All scalar W reads must keep the original input. */
    for(unsigned i=0;i<3;i++) {
        unsigned op=decode[i];
        if(src[op]!=(i ? 0x03000002u : 0x03000005u) ||
           src[op+1]!=0x80070000u+i || src[op+3]!=0x90e40000u+raised[i]) return 0;
    }

    /* All checks precede any writes. Also allow expansion in place. */
    if(dst!=src) memmove(dst,src,count*sizeof(*dst));
    memmove(dst+code+extra,dst+code,(count-code)*sizeof(*dst));
    memmove(dst+inputs+9,dst+inputs,(code-inputs)*sizeof(*dst));
    unsigned n=inputs;
    for(unsigned i=0;i<3;i++) {
        dst[n++]=0x0200001fu;                     /* dcl_texcoord(5+i) */
        dst[n++]=0x80000005u|((5u+i)<<16);
        dst[n++]=0x900f0006u+i;                   /* v6..8 */
    }
    n=code+9;
    for(unsigned i=0;i<3;i++) {
        DWORD d=0x80070006u+i,r=0x80e40006u+i,v=0x90e40000u+raised[i];
        /* Read only one input register per instruction. r6..8 are free.
           t.xyz = (flat.xyz - raised.xyz) * c255.x + raised.xyz */
        dst[n++]=0x02000001u; dst[n++]=d; dst[n++]=0x90e40006u+i;
        dst[n++]=0x03000002u; dst[n++]=d; dst[n++]=r; dst[n++]=v|0x01000000u;
        dst[n++]=0x04000004u; dst[n++]=d; dst[n++]=r; dst[n++]=0xa00000ffu; dst[n++]=v;
        dst[decode[i]+3+extra]=r;
    }
    return count+extra;
}
#endif
