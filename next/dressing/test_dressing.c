/* CPU-only fixture. cc -std=c11 -O2 test_dressing.c -lm -o test_dressing */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define CHECK(v) do { if (!(v)) {fprintf(stderr,"line %d: %s\n",__LINE__,#v);exit(1);} } while (0)
typedef uint32_t DWORD;
typedef struct { float p[3]; DWORD n,t,c,uv,ao; } V;
static float sinf_(float t) { return sinf(t); }
static int nbn,probes;
static int covered(const float *w,float x,float y,float z,float h) {
    CHECK(w && x>=-4 && y>=-8 && z>=-1 && h>0 && h<.35f);
    probes++;
    return 1;
}
#define ND_TEST
#include "dressing.h"
enum { GRASS=5000, START=GRASS*5, END=27000, SLOTS=ND_LIMIT*ND_FLOWER };
static V original[END], data[END], copy[END];
static float world[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static void roots(int kind) {
    /* Seed each bin with one eligible blade. Negative coordinates, a sloping
       plane and duplicate candidates exercise the real root selection. */
    memset(original,0xbd,sizeof original);
    for (int i=0;i<ND_SAMPLES;i++) {
        V *p=original+i*5;
        int k=i%16,flower=kind<0 ? (k&1):kind;
        int found=0;
        for(int step=0;step<220;step++) {
            float x=-4+(k%4)+.065f+.00390625f*step;
            float y=-8+(k/4)+.65f;
            float z=.03125f*x-.0625f*y;
            for(int j=0;j<5;j++) {
                p[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                    (z+(j==4?.212f:-.015f))*262136.f},0xb1fe7f7f,0x337f7ffe,
                    0xffe6d3bc,0x663344ab,0x93950000};
            }
            NdRoot r;
            if(ndRoot(&r,p,-1,-2)==k && r.blossom==flower){found=1;break;}
        }
        CHECK(found);
    }
}
static int generate(int capacity) {
    memcpy(data,original,sizeof data);
    int n=ndBuild(data,capacity,GRASS,-1,-2,world);
    CHECK(n>=0 && n<=SLOTS && (capacity<START ? n==0:START+5*n<=capacity));
    CHECK(!memcmp(data,original,START*sizeof *data));
    CHECK(!memcmp(data+START+5*n,original+START+5*n,(END-START-5*n)*sizeof *data));
    return n;
}
static void geometry(int n) {
    static const int indices[]={0,1,2,1,3,2,2,3,4};
    int offset=0;
    for(int k=0;k<ND_LIMIT;k++) {
        NdRoot r;
        CHECK(ndRoot(&r,original+k*5,-1,-2)==k);
        int size=r.blossom ? ND_FLOWER:ND_PEBBLE;
        CHECK(offset+size<=n);
        for(int row=0;row<size;row++) {
            V *p=data+START+5*(offset+row);
            for (int j=0;j<5;j++) {
                V q=p[j];
                CHECK((q.c>>24)==255 && q.t==r.sample.t && q.uv==r.sample.uv);
                CHECK((q.ao&0xffff00ff)==0x93950000 && (q.n>>24)==0xb1);
                float x=q.p[0]/262136.f-r.x, y=q.p[1]/262136.f-r.y, z=q.p[2]/262136.f-r.z;
                CHECK(isfinite(x+y+z) && fabsf(x)<.14f && fabsf(y)<.14f && z>=-.021f && z<.33f);
                CHECK(z-((q.ao>>8)&255)*(.415f/255.f)<-.03f);
                float l=0;
                for(int s=0;s<3;s++) { float a=((int)(q.n>>(8*s)&255)-127)/127.f; l+=a*a; }
                CHECK(l>.965f && l<1.035f);
            }
            for(int j=0;j<9;j+=3) {
                float a[3],b[3],area2=0;
                for(int s=0;s<3;s++) {
                    a[s]=p[indices[j+1]].p[s]-p[indices[j]].p[s];
                    b[s]=p[indices[j+2]].p[s]-p[indices[j]].p[s];
                }
                for(int s=0;s<3;s++) {
                    int t=(s+1)%3;
                    float c=a[s]*b[t]-a[t]*b[s];
                    area2+=c*c;
                }
                CHECK(area2>1);
            }
        }
        offset+=size;
    }
    CHECK(offset==n);
}
static double cpu(void) {
    struct timespec t;
    CHECK(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
    return t.tv_sec*1e6+t.tv_nsec/1000.;
}
static void variants(void) {
    const unsigned xy[][3]={{728,12,0x096eb110u},{468,7,0x7ff6080eu},{968,20,0xeb4bf304u}};
    for(int kind=0;kind<3;kind++){
        float x=(xy[kind][0]+.25f)/256.f,y=(xy[kind][1]+.25f)/256.f;
        for(int j=0;j<5;j++) {
            data[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                         (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                         0xffe6d3bc,0x663344ab,0x93950000};
        }
        NdRoot root;
        CHECK(ndRoot(&root,data,0,0)>=0 && root.hash==xy[kind][2]);
        CHECK(ndIsHerb(&root)==(kind==2) && root.blossom==(kind!=1));
        int rows=ndBuild(data,END,1,0,0,world);
        CHECK(rows==(kind==1?ND_PEBBLE:ND_FLOWER));
        float peak[3]={-1,-1,-1};
        for(int i=0;i<rows*5;i++){
            V *v=data+5+i;
            for(int j=0;j<3;j++){
                float h=v->p[2]/262136.f-ndFade(3.f+5.5f*j,1)*((v->ao>>8)&255)*(.415f/255.f);
                if(h>peak[j]) peak[j]=h;
            }
        }
        CHECK(peak[0]>peak[1] && peak[1]>0 && peak[2]<0);
        printf("dressing %d peak mm %.2f / %.2f / %.2f\n",kind,peak[0]*1000,peak[1]*1000,peak[2]*1000);
    }
}
int main(void) {
    variants();
    for(int kind=-1;kind<=1;kind++) {
        roots(kind);
        int n=generate(END);
        CHECK(n==(kind==1?224:kind==0?80:152));
        geometry(n);
        memcpy(copy,data,sizeof data);
        CHECK(generate(END)==n && !memcmp(data,copy,sizeof data));
        CHECK(generate(START)==0 && generate(START-1)==0);
        for(int cap=START;cap<START+SLOTS*5+5;cap+=13) (void)generate(cap);
        nbn=1; probes=0;
        CHECK(generate(END)==0 && probes>0);
        nbn=0;
        world[10]=.5f; CHECK(generate(END)==0); world[10]=1;
        CHECK(ndBuild(data,END,GRASS+1,-1,-2,world)==0);
        CHECK(ndBuild(data,END,0,-1,-2,world)==0);
        CHECK(ndBuild(NULL,END,GRASS,-1,-2,world)==0);
        CHECK(ndBuild(data,END,GRASS,-1,-2,NULL)==0);
        CHECK(ndBuild(data,END,GRASS,0,0,world)==0);
        for(int i=0;i<ND_SAMPLES;i++) original[i*5].n=0x9b807f7f;
        CHECK(generate(END)==0);
        for(int i=0;i<ND_SAMPLES;i++) {
            original[i*5].n=0x9bfe7f7f;
            original[i*5].p[i%3]=NAN;
        }
        CHECK(generate(END)==0);
    }
    CHECK(ndFade(5,1)==0 && ndFade(8.5f,1)==.5f && ndFade(12,1)==1);
    CHECK(ndFade(4,.5f)==1 && ndFade(NAN,.75f)==1 && ndFade(0,NAN)==1);
    float prev=0;
    for (int i=0;i<=150;i++) {
        float a=ndFade(.1f*i,1);
        CHECK(a>=prev && a<=1);
        prev=a;
    }
    roots(1);
    CHECK(generate(END)==224);
    volatile int sum=0;
    double start=cpu();
    for(int i=0;i<250;i++) sum+=ndBuild(data,END,GRASS,-1,-2,world);
    double elapsed=cpu()-start;
    CHECK(sum==224*250);
    printf("PASS. Flowers, herbs, pebbles and mixed cells. Peak 1120 vertices, 672 triangles. CPU %.1f us/full cell.\n",elapsed/250);
    return 0;
}
