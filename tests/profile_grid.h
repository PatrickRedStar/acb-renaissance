/* Native, read-only integration of real mip 2 data and the exact synthetic
   charts used in stone.c. Check relief and lighting before running D3D9. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
static SwInput mesh;
static SwPlan plan;
static SwGrad gradient[SW_LIMIT];
static SwVertex vertices[SW_NV];
static SwU16 indices[SW_NI];
static SwU8 map[SW_SIDE*SW_SIDE];
static const struct { unsigned key; int x,y; float cut; } charts[]={
    {0xfc1f7b74,12,9,10},{0x0ee03349,7,2,10},{0x8cf6cf8c,7,17,6},
    {0x4ca101b6,3,9,3},{0xa9ad9535,59,2,7},{0xf1349b86,11,1,9},
    {0x9f798707,19,2,10},{0x8e294ee9,10,8,8},{0x0567e7f1,12,14,8},
    {0xb1ac1478,11,4,6},{0x3d35fdda,7,3,12},{0x56fe7441,7,6,9},{0x8737c7d1,8,7,8.5f},
    {0x99ec77c0,15,9,3},{0x0c66edee,8,4,2},{0x5df42f6c,20,14,1},
    {0xc28cbda0,19,4,1},{0x2b8ea71f,8,4,10},{0x97e85d8b,8,4,10}
};
_Static_assert(SW_KINDS==sizeof(charts)/sizeof(charts[0]),"Check each material");
static void chart(int nx,int ny) {
    const float unit=32*3.81481368e-6f;
    mesh.count=mesh.faces=0;
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        SwVertex v={{((28672*x+nx/2)/nx-14336)*unit,(6144-(12288*y+ny/2)/ny)*unit,16384*unit,1},
                    {((2048*x+nx/2)/nx)/32767.f,((896*y+ny/2)/ny)/32767.f},1,
                    {127,127,0,255},{254,127,127,255},{0},{255,255,255,255}};
        assert(mesh.count<SW_LIMIT);
        mesh.v[mesh.count++]=v;
    }
    for(int y=0;y<ny;y++) for(int x=0;x<nx;x++){
        int a=y*(nx+1)+x, b=a+nx+1;
        SwU16 t[]={a,a+1,b,b,a+1,b+1};
        assert(mesh.faces+2<=SW_MAXF);
        memcpy(mesh.ix+3*mesh.faces,t,sizeof t);
        mesh.faces+=2;
    }
    assert(swPlan(&mesh,&plan));
}
static void raw_map(const char *dir,unsigned key) {
    char name[4096];
    int n=snprintf(name,sizeof(name),"%s/w_%08x.tex",dir,key);
    assert(n>0 && n<(int)sizeof(name));
    FILE *f=fopen(name,"rb");
    uint32_t header[5];
    assert(f && fread(header,sizeof(header),1,f)==1 && !memcmp(header,"HD01",4));
    assert(header[1]==1024 && header[2]==1024 && header[3]==50 && header[4]==11);
    assert(!fseek(f,1024*1024+512*512,SEEK_CUR));
    assert(fread(map,1,sizeof map,f)==sizeof map);
    assert(!fclose(f));
}
static void load(const char *dir,unsigned key) {
    raw_map(dir,key);
    swPrepareMap(key,map);
}
