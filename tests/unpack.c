/* Synthetic little-endian inputs, deliberately unaligned. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../next/paving/rp_unpack.h"

static SwInput src;
static unsigned char vbuf[1+3*28], abuf[1+3*4], ibuf[]={9,2,0,0,0,1,0};
static unsigned char *const v=vbuf+1, *const a=abuf+1, *const ix=ibuf+1;

static void put16(unsigned char *p,long n) {
    unsigned u=(unsigned)n;
    p[0]=(unsigned char)u;
    p[1]=(unsigned char)(u>>8);
}
static void check_layout(unsigned stride,int sign) {
    int split=stride==24;
    for(unsigned i=0;i<3;i++) {
        unsigned char *s=v+stride*i;
        put16(s,i==0?-32768:i==1?14336:-7168);
        put16(s+2,i==2?-512:512);
        put16(s+4,-13); put16(s+6,32*sign);
        put16(s+16,-32767); put16(s+18,i==0?32767:576);
        unsigned char n[]={127,127,0,(unsigned char)(115+i),254,127,127,(unsigned char)(210-i)};
        unsigned char rgba[]={11,70,99,235}, bgra[]={99,70,11,235};
        memcpy(s+8,n,8);
        memcpy(s+20,split?bgra:rgba,4);
        unsigned char *light=split?a+4*i:s+24;
        light[split?2:0]=(unsigned char)(163+i);
        light[split?0:2]=120; light[1]=210; light[3]=255;
    }
    assert(rpUnpack(&src,v,stride*3,stride,split?a:NULL,split?12:0,ix,6,3,1));
    assert(src.count==3 && src.faces==1 && src.ix[0]==2 && !src.ix[1] && src.ix[2]==1);
    for(int i=0;i<3;i++) {
        const SwVertex *q=src.v+i;
        assert(q->p[0]==(i==0?-32768.f:i==1?14336.f:-7168.f)*(32*3.81481368e-6f));
        assert(q->p[1]==(i==2?-512.f:512.f)*(32*3.81481368e-6f));
        assert(q->p[2]==-13*(32*3.81481368e-6f) && q->p[3]==sign);
        assert(q->uv[0]==-1.f && q->uv[1]==(i==0?1.f:576/32767.f));
        assert(!memcmp(q->normal,v+stride*i+8,4) && !memcmp(q->tangent,v+stride*i+12,4));
        assert(q->light==(163+i)/255.f);
        assert(q->color[0]==11 && q->color[1]==70 && q->color[2]==99 && q->color[3]==235);
        assert(!q->delta[0] && !q->delta[1] && !q->delta[2]);
    }
}
#define BAD(...) do { assert(!rpUnpack(&src,__VA_ARGS__)); assert(!src.count && !src.faces); } while(0)
int main(void) {
    (void)swDist2; (void)swFace; (void)rpRoadSmooth; (void)rpRoadPlan; (void)rpRoadFace;
    check_layout(24,1); check_layout(28,-1);
    BAD(v,72,24,NULL,12,ix,6,3,1);
    BAD(v,72,24,a,11,ix,6,3,1);
    BAD(v,84,28,a,0,ix,6,3,1);
    BAD(v,84,28,NULL,1,ix,6,3,1);
    BAD(v,75,25,NULL,0,ix,6,3,1);
    BAD(v,83,28,NULL,0,ix,6,3,1);
    BAD(v,85,28,NULL,0,ix,6,3,1);
    BAD(v,84,28,NULL,0,ix,5,3,1);
    BAD(v,84,28,NULL,0,ix,8,3,1);
    BAD(v,84,28,NULL,0,ix,6,~0u,1);
    BAD(v,84,28,NULL,0,ix,6,3,~0u);
    BAD(NULL,84,28,NULL,0,ix,6,3,1);
    BAD(v,84,28,NULL,0,NULL,6,3,1);
    ix[5]=1; BAD(v,84,28,NULL,0,ix,6,3,1); ix[5]=0;
    ix[4]=3; BAD(v,84,28,NULL,0,ix,6,3,1); ix[4]=1;
    put16(v+6,0); BAD(v,84,28,NULL,0,ix,6,3,1);
    put16(v+6,32767); BAD(v,84,28,NULL,0,ix,6,3,1);
    put16(v+6,32); put16(v+28*2+16,-32768); BAD(v,84,28,NULL,0,ix,6,3,1);
    puts("PASS native road decoding, complete ranges and signed endpoints");
    return 0;
}
