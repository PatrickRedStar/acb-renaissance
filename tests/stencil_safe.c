/* Exhaustive: the rule must agree with a simulated pixel for any overdraw. */
#include <assert.h>
#include <stdio.h>
typedef unsigned DWORD;
enum { D3DCMP_ALWAYS=8 };
enum { D3DSTENCILOP_KEEP=1,D3DSTENCILOP_ZERO,D3DSTENCILOP_REPLACE };
#include "../next/surfaces/stone_stencil.h"
static unsigned op(unsigned o,unsigned v,unsigned ref) {
    switch(o){case 1:return v;case 2:return 0;case 3:return ref;case 4:return v<255?v+1:255;
        case 5:return v?v-1:0;case 6:return ~v&255;case 7:return (v+1)&255;default:return (v-1)&255;}
}
int main(void) {
    int pairs=0;
    for(unsigned a=0;a<20;a++) for(unsigned b=0;b<20;b++) for(unsigned op=0;op<6;op++) pairs+=swBlendSafe(a,b,op);
    assert(pairs==3 && swBlendSafe(2,1,1) && swBlendSafe(5,6,1) && swBlendSafe(14,15,1));      /* never additive or multiplied */
    const DWORD keep[9]={0,8,1,1,3,8,1,1,1};
    assert(swStencilPack(keep)==((1u<<6|1u<<9|3u<<12|1u<<18|1u<<21|1u<<24)));
    int accepted=0;
    for(DWORD func=1;func<=8;func++) for(DWORD fail=1;fail<=8;fail++)
    for(DWORD z=1;z<=8;z++) for(DWORD pass=1;pass<=8;pass++) {
        DWORD s[9]={0,func,fail,z,pass,1,8,8,8};
        int ok=swStencilSafe(s);
        assert(ok==(func==8 && z==1 && pass<=3));
        s[0]=1; assert(!swStencilSafe(s));               /* unsafe back face counts */
        for(int i=1;i<5;i++) s[i+4]=s[i];
        assert(swStencilSafe(s)==ok);
        if(!ok) continue;
        accepted++;
        for(unsigned v=0;v<256;v+=5) {
            unsigned once=op(pass,v,37),many=v;
            for(int n=0;n<5;n++) { many=op(z,many,37); many=op(pass,many,37); }
            assert(once==many);
        }
    }
    assert(accepted==24);
    puts("stencil: 4096 states, 24 accepted, overdraw invariant");
}
