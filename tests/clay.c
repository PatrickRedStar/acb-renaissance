/* Synthetic fit checks. Optional arguments measure the private height mip. */
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include "../next/surfaces/stone_mesh.h"

static SwU8 map[SW_SIDE*SW_SIDE],src[SW_SIDE*SW_SIDE];
static SwClay fit;

static void chart(int ridges,int seams) {
    for(int y=0;y<256;y++) for(int x=0;x<256;x++) {
        int u=((x*3+32)&255)-128;
        int v=(y-((x/32)&3)+32)&63;
        int valley=seams && abs(v-32)<4;
        src[y*256+x]=(SwU8)(valley ? 25 : 140+(ridges?96*1024/(u*u+1024):0));
    }
}
static void reject(void) {
    memcpy(map,src,sizeof src);
    assert(!swClayPrepare(map));
    assert(!memcmp(map,src,sizeof src));
}
static void synthetic(void) {
    chart(0,0); reject();
    chart(0,1); reject();
    chart(1,0); reject();
    chart(1,1);
    assert(swClayFit(&fit,src));
    for(int k=0;k<8;k++)for(int j=0;j<3;j++)
        assert(fabs(fit.centre[k][j]-(32.+256.*j/3))<1.);
    for(int k=0;k<4;k++)for(int x=0;x<256;x++)
        assert(fabs(fit.seam[k][x])<=5.);
    memcpy(map,src,sizeof src);
    assert(swClayPrepare(map));
    for(int k=0;k<4;k++){
        SwU8 *row=map+256*(k*64+16);
        assert(row[32]>row[11]+50 && row[32]>row[54]+50);
        assert(row[32]>row[32+24*256]+40 && row[32]>map[k*64*256+32]+150);
    }
    assert(swClayPrepare(src) && !memcmp(map,src,sizeof src));
    SwPlan p={0};
    p.courses=SW_CLAY_PROFILE;
    assert(swShape(&p,.42f,.18f)==.42f);
    p.courses=1;
    assert(swShape(&p,.42f,.18f)==swCourse(.42f,.18f));
}
int main(int argc,char **argv){
    synthetic();
    if(argc==1) return 0;
    assert(argc==4);
    FILE *f=fopen(argv[1],"rb");
    assert(f && !fseek(f,0,SEEK_END) && ftell(f)==1398121);
    assert(!fseek(f,1310740,SEEK_SET) && fread(src,1,sizeof src,f)==sizeof src && !fclose(f));
    assert(swClayFit(&fit,src));
    f=fopen(argv[2],"wbx");
    assert(f && fwrite(&fit,sizeof fit,1,f)==1 && !fclose(f));
    struct timespec a,b;
    for(int k=0;k<32;k++){
        memcpy(map,src,sizeof map);
        assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&a));
        assert(swClayPrepare(map));
        assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&b));
        printf("%.6f\n",(b.tv_sec-a.tv_sec)*1.e3+(b.tv_nsec-a.tv_nsec)*1.e-6);
    }
    f=fopen(argv[3],"wbx");
    assert(f && fwrite(map,1,sizeof map,f)==sizeof map && !fclose(f));
    return 0;
}
