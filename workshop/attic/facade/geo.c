/* geo all.in ID SKIN OUT: details of one mesh with uv and colour; prints windows. */
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static float ab(float x){return fabsf(x);} static float sq(float x){return sqrtf(x);}
#include "next/surfaces/stone_mesh.h"
#include "next/houses/window.h"
static HwMesh in;static HwGlass g[HW_CELLS];static HwWindow w[HW_WINDOWS],d[HW_WINDOWS];static HwVertex buf[4*8192];
int main(int c,char**v){FILE*f=fopen(v[1],"rb"),*o=fopen(v[4],"wb");int h[6];unsigned id=strtoul(v[2],0,16);
while(fread(h,4,6,f)==6){memset(&in,0,sizeof in);in.count=h[1];in.faces=h[2];in.first=h[3];in.n=h[4];in.skin=h[5];fread(in.v,40,h[1],f);fread(in.ix,6,h[2],f);if((unsigned)h[0]!=id||h[5]!=atoi(v[3]))continue;
HwWhy y={0};float up[3]={0,0,1};unsigned k=hwCollect(&in,1,up,g,&y),q=hwWindows(&in,1,up,g,k,w,&y),nd=0;for(unsigned j=0;j<q;j++)if(hwFit(&in,1,w+j,g,k,d,nd,w[j].o,&y)){d[nd++]=w[j];printf("%u o %.2f %.2f %.2f n %.2f %.2f %.2fx%.2f leaf %.2f box %d hung %d\n",nd-1,w[j].o[0],w[j].o[1],w[j].o[2],w[j].n[0],w[j].n[1],w[j].w,w[j].h,w[j].leaf[0],w[j].seed!=0,0);}
HwOut e={0};e.v=buf;e.limit=8192;hwRange(d,nd,1,&e);for(unsigned j=0;j<nd;j++)hwEmit(&e,d+j,1,1);int s=e.quads;for(unsigned j=0;j<nd;j++)hwPlant(&e,d+j,1);int z[2]={s,(int)e.quads};fwrite(z,4,2,o);
for(unsigned i=0;i<e.quads*4;i++){float r[8];for(int k=0;k<3;k++)r[k]=buf[i].p[k]*e.step;r[3]=buf[i].uv[0]/32767.f*16;r[4]=buf[i].uv[1]/32767.f*16;for(int k=0;k<3;k++)r[5+k]=(int)i<4*s?buf[i].light[0]/255.f/.6f:buf[i].color[2-k]/255.f;fwrite(r,4,8,o);}}}
