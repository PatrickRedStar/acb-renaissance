#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../next/paving/rp_road_fade.h"

static float stable(float d) {
    RpRoadFade s={0};
    for(unsigned i=0;i<32;i++) rpRoadWeight(&s,i,d);
    return rpRoadWeight(&s,32,d);
}

int main(void) {
    RpRoadFade s={0};
    float prev=0;
    for(unsigned i=0;i<=32;i++) {
        unsigned f=UINT_MAX-16u+i;
        float t=i/32.f, v=rpRoadWeight(&s,f,4.f);
        assert(v==t*t*(3.f-2.f*t) && v>=prev && v-prev<=.05f);
        unsigned char before[sizeof s];
        memcpy(before,&s,sizeof s);
        assert(rpRoadWeight(&s,f,11.f)==v && !memcmp(before,&s,sizeof s));
        assert(rpRoadWeight(&s,f,NAN)==0 && !memcmp(before,&s,sizeof s));
        prev=v;
    }
    assert(prev==1);
    assert(stable(0)==1 && stable(4)==1 && stable(5.5f)==.84375f);
    assert(stable(7)==.5f && stable(8.5f)==.15625f && stable(10)==0 && stable(11)==0);
    for(unsigned i=1;i<=20;i++) {
        float v=rpRoadWeight(&s,15+4*i,11.f);
        assert(v>=0 && v<prev && prev-v<=.050001f);
        prev=v;
    }
    assert(prev==0 && rpRoadWeight(&s,96,0)==.05f);
    assert(rpRoadWeight(&s,101,0)==0);
    assert(rpRoadWeight(&s,105,0)==94.f/32768.f);
    assert(rpRoadWeight(&s,104,0)==0);
    const float bad[]={-1.f,NAN,INFINITY,-INFINITY,12.f,14.f};
    unsigned f=104;
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        assert(rpRoadWeight(&s,++f,2)>0);
        assert(rpRoadWeight(&s,++f,bad[i])==0);
        assert(rpRoadWeight(&s,f,1)==0);
        assert(rpRoadWeight(&s,++f,1)==0);
    }
    RpRoadFade far={0};
    for(unsigned i=0;i<33;i++) assert(!rpRoadVisibleWeight(&far,i,10.f));
    for(unsigned i=33;i<49;i++) assert(!rpRoadVisibleWeight(&far,i,13.f));
    assert(rpRoadVisibleWeight(&far,49,9.5f)==stable(9.5f));
    assert(!rpRoadVisibleWeight(&far,50,12.5f) && !far.steps);
    assert(!rpRoadVisibleWeight(&far,51,2.f));
    for(unsigned i=52;i<90;i++) assert(!rpRoadVisibleWeight(&far,i,11.f));
    assert(!rpRoadVisibleWeight(&far,95,13.f) && !far.steps);
    assert(!rpRoadVisibleWeight(&far,96,4.f));
    assert(rpRoadWeight(NULL,0,1)==0);
    puts("PASS smooth distance, 32 steps, duplicate passes, wrap, gaps and safety");
    return 0;
}
