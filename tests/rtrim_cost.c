/* Native, offline cost of the new one-time per-slot filter. Excludes
   D3D9, file access, and copying the old map into working storage. */
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include "profile_grid.h"
enum { WARM=16, SAMPLES=257 };
static SwU8 src[SW_SIDE*SW_SIDE], reference[SW_SIDE*SW_SIDE];
static unsigned long long dt[SAMPLES];

static unsigned long long ns(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) abort();
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
static int order(const void *a,const void *b) {
    unsigned long long x=*(const unsigned long long *)a,y=*(const unsigned long long *)b;
    return (x>y)-(x<y);
}
int main(int argc,char **argv) {
    if(argc!=2) return 64;
    raw_map(argv[1],0xc28cbda0u);
    memcpy(src,map,sizeof map);
    for(int y=0;y<SW_SIDE;y++) for(int x=0;x<SW_SIDE;x++){
        int n=0;
        for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++)
            n+=(i?1:2)*(j?1:2)*src[((y+i+SW_SIDE)%SW_SIDE)*SW_SIDE+(x+j+SW_SIDE)%SW_SIDE];
        reference[y*SW_SIDE+x]=(SwU8)((n+8)/16);
    }
    if(!memcmp(src,reference,sizeof src)) return 1;
    for(int i=-WARM;i<SAMPLES;i++) {
        memcpy(map,src,sizeof map);
        unsigned long long start=ns();
        swPrepareMap(0xc28cbda0u,map);
        unsigned long long stop=ns();
        if(stop<=start || memcmp(reference,map,sizeof map)) return 1;
        if(i>=0) dt[i]=stop-start;
    }
    qsort(dt,SAMPLES,sizeof *dt,order);
    printf("{\"samples\":%d,\"matched_texels\":%d,\"median_us\":%.3f,\"p95_us\":%.3f,\"max_us\":%.3f}\n",
           SAMPLES,SW_SIDE*SW_SIDE,dt[SAMPLES/2]/1000.,dt[(SAMPLES*95+99)/100-1]/1000.,
           dt[SAMPLES-1]/1000.);
    return 0;
}
