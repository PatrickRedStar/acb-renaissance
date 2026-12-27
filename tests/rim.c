/* Position-only seam rejection. No graphics API or external assets. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_rim.h"

static SwInput src;
static SwPlan plan;
static SwU8 guarded[SW_MAXF+2];
static SwU8 *const bits=guarded+1;

static void reset(void) {
    memset(&src,0,sizeof(src));
}
static void check(void) {
    memset(guarded,0xa5,sizeof guarded);
    swRimBoundaries(&src,bits);
    assert(guarded[0]==0xa5 && guarded[SW_MAXF+1]==0xa5);
    for(unsigned i=0;i<SW_MAXF;i++) assert(bits[i]<=(i<src.faces?7:0));
}
static unsigned vertex(float x,float y,float z,float u,float v) {
    assert(src.count<SW_LIMIT);
    SwVertex *p=src.v+src.count;
    p->p[0]=x; p->p[1]=y; p->p[2]=z; p->p[3]=1;
    p->normal[0]=p->normal[1]=127; p->normal[2]=254;
    p->tangent[0]=254; p->tangent[1]=p->tangent[2]=127;
    p->uv[0]=u; p->uv[1]=v; p->light=.8f;
    return src.count++;
}
/* Edge under test is opposite corner 2. Each face has private indices. */
static void side(float x,float y,float z,float ex,float ey,float ez,float height) {
    assert(src.faces<SW_MAXF);
    SwU16 *t=src.ix+3*src.faces++;
    t[0]=(SwU16)vertex(x,y,z,.2f,.1f);
    t[1]=(SwU16)vertex(ex,ey,ez,.8f,.3f);
    t[2]=(SwU16)vertex(x+1,y+1,z+height,.5f,.5f);
}
static void seam(int expected) {
    assert(swPlan(&src,&plan));
    check();
    for(unsigned i=0;i<src.faces;i++) {
        assert(plan.border[i]==7);
        assert((bits[i]&4)==(expected?0:4));
    }
}
static void joints(void) {
    for(int reverse=0;reverse<2;reverse++) {
        reset();
        side(0,0,0,4,0,0,0);
        side(reverse?4:0,0,0,reverse?0:4,0,0,1);
        for(unsigned j=3;j<6;j++) {
            SwVertex *v=src.v+j;
            v->uv[0]=-.75f; v->uv[1]=-.125f; v->p[3]=-1;
            v->normal[1]=254; v->normal[2]=127;
        }
        src.v[5].p[1]=0; /* 90-degree return at a hard, split seam */
        seam(1);
        assert(bits[0]==3 && bits[1]==3);
    }
    reset(); side(0,0,0,4,0,0,0); side(0,0,0,4,0,0,0);
    seam(1); assert(!bits[0] && !bits[1]);
    reset(); side(0,0,0,4,0,0,0); side(0,0,0,2,0,0,1); side(4,0,0,2,0,0,-1);
    seam(1); /* one long side, two half edges */
    reset(); side(2,0,0,1,0,0,1); side(0,0,0,4,0,0,0);
    seam(1); /* entirely inside, neither endpoint matches */
    reset(); side(1,2,-3,3,4,5,0); side(4,5,9,2,3,1,1);
    seam(1); /* oblique, opposite orientation, only partly covered */
    reset(); side(0,0,0,0,0,6,0); side(.0001f,0,4,.0001f,0,2,1);
    seam(1); /* near a quantized vertical seam */
    reset(); side(0,0,0,4,0,0,0); side(4,0,0,5,0,0,1);
    seam(0); /* contact at a single point */
    reset(); side(0,0,0,4,0,0,0); side(0,0,.002f,4,0,.002f,1);
    seam(0); /* nearby but distinct roofs */
    reset(); side(-1,-1,0,1,1,0,1); side(1,-1,0,-1,1,0,-1);
    seam(0); /* a crossing in the middle is not an edge seam */
}
static void grid(int nx,int ny,int split) {
    reset();
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++)
        vertex(3.5f*x/nx,1.5f*y/ny,0,x/(16.f*nx),y*.4375f/(16.f*ny));
    for(int y=0;y<ny;y++) for(int x=0;x<nx;x++) {
        unsigned a=(unsigned)(y*(nx+1)+x),b=a+nx+1;
        unsigned quad[6]={a,a+1,b,b,a+1,b+1};
        for(int i=0;i<6;i++) {
            unsigned k=quad[i];
            if(split) {
                assert(src.count<SW_LIMIT);
                src.v[src.count]=src.v[k];
                if(i>=3) src.v[src.count].uv[0]=-.25f;
                k=src.count++;
            }
            src.ix[src.faces*3+i]=(SwU16)k;
        }
        src.faces+=2;
    }
    assert(swPlan(&src,&plan));
    check();
    int open=0,rims=0;
    plan.courses=1;
    for(unsigned i=0;i<src.faces;i++) {
        if(!split) assert(bits[i]==plan.border[i]);
        for(int q=0;q<3;q++) if(bits[i]&(1u<<q)) ++open;
        int q=swLipEdge(&src,&plan,(int)i,.035f);
        if(q>=0 && (bits[i]&(1u<<q))) ++rims;
    }
    assert(open==2*(nx+ny));
    if(nx==12 && ny==9) assert(rims==12);
    printf("%u triangles, split=%d, open=%d, roof candidates=%d\n",src.faces,split,open,rims);
}
static void bounds(void) {
    /* Too many collocated boxes. Never mistake a budget exit for an open edge. */
    reset();
    for(unsigned i=0;i<SW_MAXF;i++) {
        float a=(i+1)*.001f;
        unsigned p=vertex(-1,-a,-.25f,0,0),q=vertex(1,a,.25f,0,0);
        if(!i) vertex(0,1,0,0,0);
        src.ix[3*i]=(SwU16)p; src.ix[3*i+1]=(SwU16)q; src.ix[3*i+2]=2;
        src.faces++;
    }
    assert(swPlan(&src,&plan));
    check();
    for(unsigned i=0;i<SW_MAXF;i++) assert(!bits[i]);
    reset(); side(0,0,0,4,0,0,0); check(); assert(bits[0]==7);
    src.ix[0]=SW_LIMIT; check(); assert(!bits[0]);
    src.faces=SW_MAXF+1; check();
    for(unsigned i=0;i<SW_MAXF;i++) assert(!bits[i]);
    swRimBoundaries(NULL,bits);
    swRimBoundaries(&src,NULL);
}
int main(void) {
    (void)swFace; (void)swDist2;
    joints();
    grid(12,9,0);
    SwU8 ref[SW_MAXF];
    memcpy(ref,bits,sizeof ref);
    grid(12,9,1);
    assert(!memcmp(ref,bits,sizeof ref));
    grid(24,16,0);
    clock_t start=clock();
    for(int i=0;i<20;i++) swRimBoundaries(&src,bits);
    double us=1.e6*(clock()-start)/(20.*CLOCKS_PER_SEC);
    assert(bits[0] && bits[SW_MAXF-1]);
    bounds();
    printf("PASS spatial seams, scratch=%zu bytes, 768-triangle grid %.1f us\n",
           sizeof(SwRimScratch),us);
}
