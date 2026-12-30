
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
typedef unsigned DWORD,UINT; typedef unsigned char BYTE;
static float sq(float x){return __builtin_sqrtf(x);} static float ab(float x){return __builtin_fabsf(x);}
#define PL_DEPTH .030f      /* plaster thickness, metres */
#define PL_TILE (1.f/3)     /* wall texture repeats per metre, median of the game's plastered buildings */
#define PL_NOISE 256
#define PL_REGS 7
#define PL_STONE 3          /* the third kind of layer: no plaster, only the streaks */
#define PLH_STOP 1.2f       /* a full margin outweighs every bonus */
#define PLH_GAIN .60f       /* full alpha of the hold map */
#define PLH_UNDER (.20f/PLH_GAIN)
enum { PL_TINT=206, PL_BASE=207, PL_AXIS=210, PL_EDGE=199, PL_HOLD=197 };      /* c206, c207, c210, c211, c199, c197 per draw */
static const float plDef[][5]={      /* c205 and c209 belong to the soft shadow */
    {208, 1/17.f, 1/1.9f, 16, .5f},             /* broad and detail scale, band slope, half */
    {204, -1/25.f, 60/25.f, PL_DEPTH, .2f},     /* fade 35..60 m, depth, steepest view */
    {203, 4, .50f, PL_TILE, 1},                 /* contact shade slope and floor, brick scale, one */
    {202, .32f, .32f, .18f, .004f},             /* detail (also the shear), light band, occlusion and corner bonus, thinnest edge */
    {201, -6, 4.2f, -1.6f, 1.3f},               /* no holes in floors, occlusion ramp */
    {200, 4, -14, -.30f, -.55f},               /* sun gate, shadow slope, shadow, cut edge */
    {196, .246f, .25f, .75f, PLH_STOP},             /* tiles of the hold map, its strength against holes */
    {195, .55f, .035f, 3.4f, -2.15f},          /* streaks: noise across and down, its strength, threshold */
    {194, -.36f, -.38f, -.41f, 0},              /* full streak: warm grey-brown */
    {198, .10f, .02f, -.12f, .18f}};            /* plaster tone: hue by the patches, brightness */
#define PL_NDEF (sizeof plDef/sizeof *plDef)

static float plHash(DWORD x,DWORD y,DWORD s) {
    DWORD h=x*374761393u+y*668265263u+s*2147483647u;
    h=(h^h>>13)*1274126177u;
    return (float)((h^h>>16)&0xFFFF)*(1.f/65535);
}
/* Periodic value noise, n cells over the tile. */
static float plValue(int x,int y,int n,DWORD s) {
    float u=(float)(x*n)*(1.f/PL_NOISE),v=(float)(y*n)*(1.f/PL_NOISE);
    int i=(int)u,j=(int)v,a=(i+1)%n,b=(j+1)%n;
    u-=(float)i; v-=(float)j; u*=u*(3-2*u); v*=v*(3-2*v);
    float p=plHash(i,j,s),q=plHash(a,j,s),r=plHash(i,b,s),t=plHash(a,b,s);
    return p+u*(q-p)+v*(r-p+u*(p-q-r+t));
}
/* R = broad patches with a flat histogram, so a threshold is a share of the
   wall. G = ragged detail. B = plaster brightness at 3.4 m and 1 m. out is A8R8G8B8, the whole mip chain, 87381 texels. */
#define PL_TEXELS 87381
static BYTE plBroad[64*64];      /* R of the third level, for plHoldMap */
static void plTexture(DWORD *out) {
    static unsigned short raw[PL_NOISE*PL_NOISE];
    static DWORD hist[4097];
    for(int i=0;i<4097;i++) hist[i]=0;
    for(int y=0;y<PL_NOISE;y++) for(int x=0;x<PL_NOISE;x++) {
        float b=.6f*plValue(x,y,7,1)+.3f*plValue(x,y,15,2)+.1f*plValue(x,y,31,3),d=0,w=.40f;
        for(int k=0,n=5;k<5;k++,n=2*n+1,w*=.68f) d+=w*(plValue(x,y,n,10+k)-.5f);
        int g=(int)(127.5f+255*d),t=(int)(255*(.6f*plValue(x,y,5,20)+.4f*plValue(x,y,17,21)));
        raw[y*PL_NOISE+x]=(unsigned short)(b*4095);
        hist[raw[y*PL_NOISE+x]+1]++;
        out[y*PL_NOISE+x]=(DWORD)(g<0?0:g>255?255:g)<<8|(DWORD)t|0xFF000000u;
    }
    for(int i=1;i<4097;i++) hist[i]+=hist[i-1];
    for(int i=0;i<PL_NOISE*PL_NOISE;i++) out[i]|=(hist[raw[i]]*255/(PL_NOISE*PL_NOISE))<<16;
    DWORD *a=out;
    for(int n=PL_NOISE;n>1;n/=2) {
        DWORD *b=a+n*n;
        for(int y=0;y<n/2;y++) for(int x=0;x<n/2;x++) {
            const DWORD *q=a+2*y*n+2*x;
            DWORD v=0xFF000000u;
            for(int s=0;s<24;s+=8) v|=((q[0]>>s&255)+(q[1]>>s&255)+(q[n]>>s&255)+(q[n+1]>>s&255)+2)/4<<s;
            b[y*(n/2)+x]=v;
        }
        a=b;
        if(n==128) for(int i=0;i<64*64;i++) plBroad[i]=(BYTE)(b[i]>>16);
    }
}
/* The broad patches at a point of the wall, as the program samples them. */
static float plBroadAt(float x,float z) {
    x*=plDef[0][1]; z=z*plDef[0][1]+x*plDef[3][1];
    int i=(int)(x*64+65536),j=(int)(z*64+65536);
    return plBroad[(j&63)*64+(i&63)]*(1.f/255);
}
/* Share of the wall that falls off, below zero on a clean house, and where the
   mask starts along both axes. A building keeps its look between LODs and visits. */
/* wide, tall = metres of its largest front: from 4 x 4 it is never a clean one, whatever the sun does. */
static void plHouse(const float *w,float wide,float tall,float *h) {
    int tx=(int)(w[3]*4+4e5f),ty=(int)(w[7]*4+4e5f);
    float seed=plHash((DWORD)tx,(DWORD)ty,77),state=plHash((DWORD)tx,(DWORD)ty,78);
    if(state<.10f && wide>=4 && tall>=4) state=.10f+9*state;
    h[0]=state<.10f ? -.06f : .15f+.14f*(state-.10f)*(1/.90f);
    h[1]=907*seed; h[2]=787*seed;      /* long enough to reach every row of the sheared tile */
}
#include "../../../build13/module/gfx/plaster_holds.h"
#include "plaster_holds_fast.h"

static double now(void){struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1e3+t.tv_nsec*1e-6;}
int main(void){
    static DWORD tex[PL_TEXELS]; plTexture(tex);
    static PlBits bits,wall; static unsigned short out[4*PLH_N*PLH_N]; int more[4];
    static const float size[][3]={{20,6,9},{6,6,11},{3,3,4},{1,1,3},{.5f,.5f,3},{.3f,.3f,1},{.1f,.1f,.1f},{60,2,8}};
    for(unsigned s=0;s<sizeof size/sizeof *size;s++){
        PlFrame f={{0,0,0},{size[s][0],size[s][1],size[s][2]}}; float w[12]={1,0,0,37,0,1,0,91,0,0,1,0},house[3];
        memset(bits,0,sizeof bits); memset(wall,0,sizeof wall);
        /* own wall: two upright fronts, and a few ledges across them */
        float X=size[s][0],Y=size[s][1],Z=size[s][2];
        float q[4][3][3]={{{0,0,0},{X,0,0},{X,0,Z}},{{0,0,0},{X,0,Z},{0,0,Z}},{{0,0,0},{0,Y,Z},{0,Y,0}},{{0,0,0},{0,0,Z},{0,Y,Z}}};
        for(int i=0;i<4;i++){ plHold(bits,wall,&f,(const float(*)[3])q[i]); float r[3][3]; memcpy(r,q[i],36); memcpy(r[1],q[i][2],12); memcpy(r[2],q[i][1],12); plHold(bits,wall,&f,(const float(*)[3])r); }
        for(int l=1;l<4;l++){ float z=Z*l/4,t[3][3]={{0,-.1f,z},{X,-.1f,z},{X,-.1f,z+.1f}},u[3][3]={{0,-.1f,z},{X,-.1f,z+.1f},{X,-.1f,z}}; plHold(bits,0,&f,(const float(*)[3])t); plHold(bits,0,&f,(const float(*)[3])u); }
        plHouse(w,X>Y?X:Y,Z,house); if(house[0]<0) house[0]=.2f;
        static unsigned short out2[4*PLH_N*PLH_N]; int more2[4];
        /* extra clutter: random small holds, as window frames and signs give */
        { unsigned z=s*977+5; for(int c=0;c<40;c++){ z=z*1664525u+1013904223u; int t=z>>8&3,jj=z>>12&127,ii=z>>20&127; bits[t][jj][ii>>3]|=(BYTE)(1<<(ii&7)); } }
        double best=1e9,fast=1e9; for(int r=0;r<5;r++){ double a=now(); plHoldMap(bits,wall,&f,house,out,more); double b=now()-a; if(b<best) best=b;
            a=now(); plHoldMapFast(bits,wall,&f,house,out2,more2); b=now()-a; if(b<fast) fast=b; }
        printf("same=%d fast %.2f ms | ",!memcmp(out,out2,sizeof out) && !memcmp(more,more2,sizeof more),fast);
        printf("front %.1f x %.1f x %.1f m: plHoldMap %.2f ms\n",X,Y,Z,best);
    }
    return 0;
}
