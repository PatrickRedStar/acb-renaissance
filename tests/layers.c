/* Two-layer cover, sparse-wall filter and shared edges, without D3D. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "../next/surfaces/stone_mesh.h"
static SwInput mesh;
static SwPlan plan;
static SwVertex out[SW_NV];
static SwU16 idx[SW_NI];
static SwU8 map[SW_SIDE*SW_SIDE],copy[SW_SIDE*SW_SIDE];
/* A 4 x 4 wall, W rises from 0 at the left edge to 255 at the right. */
static void wall(float uv) {
    memset(&mesh,0,sizeof mesh);
    for(int y=0;y<=4;y++) for(int x=0;x<=4;x++) mesh.v[mesh.count++]=(SwVertex){
        {(float)x,(float)y,0,1},{uv*x/4,uv*y/4},1,{127,127,254,(SwU8)(x*255/4)},{254,127,127,9},{0},{255,255,255,255}};
    for(int y=0;y<4;y++) for(int x=0;x<4;x++) {
        SwU16 a=(SwU16)(y*5+x),b=(SwU16)(a+5),t[]={a,(SwU16)(a+1),b,b,(SwU16)(a+1),(SwU16)(b+1)};
        memcpy(mesh.ix+3*mesh.faces,t,sizeof t);
        mesh.faces+=2;
    }
    assert(swPlan(&mesh,&plan));
    assert(!plan.layered && swCover(&plan,255)==1);
}
static void build(void) {
    for(unsigned f=0;f<mesh.faces;f++) swFace(&mesh,&plan,map,(int)f,.020f,out+f*plan.vpf,idx+f*plan.ipf);
}
/* The underside bevel of a low wall in the game: 2.2 cm by 2 m, pinned all
   round. It must not stand up as a fin, and a wide face keeps its height. */
static void bevel(void) {
    memset(map,255,sizeof map);
    float top[2]={0};
    for(int wide=0;wide<2;wide++) {
        float h=wide ? 3 : .022f;
        memset(&mesh,0,sizeof mesh);
        for(int i=0;i<4;i++) mesh.v[mesh.count++]=(SwVertex){
            {i&1 ? 2.f : 0,i&2 ? h : 0,0,1},{(i&1)*.04f,(i>>1)*h*.02f},1,{127,127,254,0},{254,127,127,9},{0},{255,255,255,255}};
        SwU16 t[]={0,1,2,2,1,3};
        memcpy(mesh.ix,t,sizeof t); mesh.faces=2;
        assert(swPlan(&mesh,&plan));
        build();
        for(int i=0;i<plan.vertices;i++) {
            float up=out[i].delta[2],y=out[i].p[1],edge=y<h-y ? y : h-y;
            assert(up<=1.6f*edge+1e-6f);
            if(up>top[wide]) top[wide]=up;
        }
    }
    assert(top[0]<.002f && top[1]>.0199f);
}
int main(void) {
    bevel();
    wall(1/16.f);
    memset(map,255,sizeof map);
    plan.layered=1;
    float gain=5,bias=0; /* a mix recorded in the game */
    plan.mix[0]=1+gain; plan.mix[1]=gain*bias-.5f*gain;
    /* Equal alphas split at W=.5 with a ramp 1/(1+gain) wide. */
    assert(swCover(&plan,0)==1 && swCover(&plan,255)==0 && fabsf(swCover(&plan,127.5f)-.5f)<1e-5f);
    build();
    int high=0,hidden=0;
    for(int i=0;i<plan.vertices;i++) {
        const SwVertex *v=out+i;
        assert(v->tangent[3]==9);
        assert(abs((int)v->normal[3]-(int)(v->p[0]*255/4))<=1); /* weight kept, no slope written */
        if(v->p[0]>2.5f) { assert(v->delta[2]==0); hidden++; }
        if(v->delta[2]>.0195f) { assert(v->p[0]<1.8f); high++; }
        /* A shared edge gets one height from either side. */
        for(int j=0;j<i;j+=7) if(!memcmp(v->p,out[j].p,sizeof v->p)) assert(!memcmp(v->delta,out[j].delta,12));
    }
    assert(high>1000 && hidden>1000);
    /* The first-layer scale moves the samples, and mirrored scales are valid. */
    for(int y=0;y<SW_SIDE;y++) for(int x=0;x<SW_SIDE;x++) map[y*SW_SIDE+x]=x<128 ? 255 : 0;
    plan.mix[0]=plan.mix[1]=0; plan.scale[0]=-2; plan.scale[1]=2;
    build();
    int raised[2]={0};
    for(int i=0;i<plan.vertices;i++) {
        float u=-2*out[i].uv[0]*16; u-=floorf(u);
        if(fabsf(u-.5f)>.02f && u>.02f && u<.98f) { raised[u<.5f]+=out[i].delta[2]>0; }
    }
    assert(raised[1] && !raised[0]);
    /* Dense charts stay as authored. A tile repeated over a big wall is
       filtered to its vertex spacing, with the mean and the wrap intact. */
    wall(1/16.f);
    assert(swSoftRadius(&mesh,&plan)==0);
    wall(1);
    int r=swSoftRadius(&mesh,&plan);
    double texel=16.*SW_SIDE/4/plan.div*sqrt(4/3.);
    assert(r==(int)(texel/2) && r>=2);
    for(int y=0;y<SW_SIDE;y++) for(int x=0;x<SW_SIDE;x++) map[y*SW_SIDE+x]=(x+y)&1 ? 255 : 0;
    swSoften(map,r);
    for(int i=0;i<SW_SIDE*SW_SIDE;i++) assert(abs(map[i]-127)<=26);
    memset(map,0,sizeof map); memset(copy,0,sizeof copy);
    map[0]=copy[5*SW_SIDE+9]=255;
    swSoften(map,1); swSoften(copy,1);
    for(int y=0;y<SW_SIDE;y++) for(int x=0;x<SW_SIDE;x++)
        assert(map[y*SW_SIDE+x]==copy[((y+5)&255)*SW_SIDE+((x+9)&255)]);
    assert(map[SW_SIDE*SW_SIDE-1]==28 && map[0]==28);
    float up[3]={0,0,2},side[3]={2,0,0};
    assert(swUpward(&mesh,up,2)==1 && swUpward(&mesh,side,2)==0);
    printf("PASS two layers: cover, weights, shared edges, UV scale, filter radius %d, floor test\n",r);
}
