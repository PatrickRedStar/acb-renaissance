/* emit IN OUT SKIN: window details of next/houses on whole meshes. Build with -I<clone>. Written after the facade agent's harness. */
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static float ab(float x){return fabsf(x);} static float sq(float x){return sqrtf(x);}
#include "next/surfaces/stone_mesh.h"
#include "next/houses/window.h"
static HwMesh in; static HwGlass g[HW_CELLS]; static HwWindow w[HW_WINDOWS],d[HW_WINDOWS]; static HwVertex buf[4*8192];
int main(int c,char**v){
    FILE*f=fopen(v[1],"rb"),*o=0; clock_t T; double worst=0; unsigned N[2]={0},L=0,B=0,H=0,X=0,M=0; int h[6]; (void)c;
    while(fread(h,4,6,f)==6){            /* id, vertices, faces, first and count of the glass range, skin */
        memset(&in,0,sizeof in); in.count=h[1]; in.faces=h[2]; in.first=h[3]; in.n=h[4]; in.skin=h[5];
        if((unsigned)h[1]>sizeof in.v/sizeof*in.v||(unsigned)h[2]*3>sizeof in.ix/sizeof*in.ix){fseek(f,h[1]*40L+h[2]*6L,SEEK_CUR);continue;}
        if(fread(in.v,40,h[1],f)!=(size_t)h[1]||fread(in.ix,6,h[2],f)!=(size_t)h[2])return 2;
        HwWhy y={0}; float up[3]={0,0,1}; unsigned k=hwCoarse(h[5],h[4],h[2])?0:hwCollect(&in,1,up,g,&y),q=hwWindows(&in,1,up,g,k,w,&y),nd=0;
        for(unsigned j=0;j<q;j++){T=clock();int r=hwFit(&in,1,w+j,g,k,d,nd,w[j].o,&y);double t=(clock()-T)*1e3/CLOCKS_PER_SEC;if(t>worst)worst=t;if(r){L+=w[j].leaf[0]>0;B+=w[j].seed!=0;H+=0;d[nd++]=w[j];if(v[2])printf("%08x skin %d o %.2f %.2f %.2f n %.1f %.1f size %.2fx%.2f leaf %.2f box %d hung %d top %.2f\n",h[0],h[5],w[j].o[0],w[j].o[1],w[j].o[2],w[j].n[0],w[j].n[1],w[j].w,w[j].h,w[j].leaf[0],w[j].seed!=0,0,w[j].top);}} N[h[5]]+=nd; X+=y.crowded; if(nd>M)M=nd;
    }
    printf("windows %u + %u, with leaves %u, boxes %u (hung %u), crowded %u, most per house %u, worst fit %.2f ms\n",N[0],N[1],L,B,H,X,M,worst);
}
