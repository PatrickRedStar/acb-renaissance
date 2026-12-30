/* emit IN OUT SKIN: window details of next/houses on whole meshes. Build with -I<clone>. Written after the facade agent's harness. */
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static float ab(float x){return fabsf(x);} static float sq(float x){return sqrtf(x);}
#include "next/surfaces/stone_mesh.h"
#include "next/houses/window.h"
static HwMesh in; static HwGlass g[HW_CELLS]; static HwWindow w[HW_WINDOWS],d[HW_WINDOWS]; static HwVertex buf[4*8192];
int main(int c,char**v){
    FILE*f=fopen(v[1],"rb"),*o=fopen(v[2],"wb"); int h[6]; (void)c;
    while(fread(h,4,6,f)==6){            /* id, vertices, faces, first and count of the glass range, skin */
        memset(&in,0,sizeof in); in.count=h[1]; in.faces=h[2]; in.first=h[3]; in.n=h[4]; in.skin=h[5];
        if((unsigned)h[1]>sizeof in.v/sizeof*in.v||(unsigned)h[2]*3>sizeof in.ix/sizeof*in.ix){fseek(f,h[1]*40L+h[2]*6L,SEEK_CUR);int z[3]={h[0],-1,0};fwrite(z,4,3,o);continue;}
        if(fread(in.v,40,h[1],f)!=(size_t)h[1]||fread(in.ix,6,h[2],f)!=(size_t)h[2])return 2;
        HwWhy y={0}; float up[3]={0,0,1}; unsigned k=hwCollect(&in,1,up,g,&y),q=hwWindows(&in,1,up,g,k,w,&y),nd=0;
        for(unsigned j=0;j<q;j++) if(hwFit(&in,1,w+j,g,k,d,nd,w[j].o,&y)) d[nd++]=w[j];
        HwOut e={0}; e.v=buf; e.limit=8192;
        if(nd){ hwRange(d,nd,1,&e); for(unsigned j=0;j<nd;j++) hwEmit(&e,d+j,1,0); }
        int solid=e.quads; for(unsigned j=0;j<nd;j++) hwPlant(&e,d+j,1);
        int z[3]={h[0],(int)e.quads,solid}; fwrite(z,4,3,o);
        for(unsigned i=0;i<e.quads*4;i++){float p[3];for(int k=0;k<3;k++)p[k]=buf[i].p[k]*e.step;fwrite(p,4,3,o);}
    }
    return fclose(o);
}
