/* CPU fixture, no D3D runtime. Exercise the same source selection and mesh
   generation as the plugin, including the draw budget and failure path. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef unsigned DWORD;
typedef int HRESULT;
typedef void Dev, IDirect3DSurface9, IDirect3DBaseTexture9;
typedef void IDirect3DVertexShader9, IDirect3DPixelShader9;
typedef struct { void *r[16]; } AoR;
typedef struct { float x,y,z,r; } Hal;
typedef struct { float p[4],c[4],amb; } Lmp;
enum { lPt=10,aZ=0,aVS=7,D3DRS_ALPHABLENDENABLE=1,D3DRS_BLENDOP,
       D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRCBLEND,D3DRS_DESTBLEND,
       D3DRS_COLORWRITEENABLE,D3DBLENDOP_ADD,D3DBLEND_INVDESTCOLOR,
       D3DBLEND_ONE,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DTEXF_POINT,
       D3DPT_TRIANGLELIST,TRUE=1,FALSE=0 };
static AoR aoObj,ltObj,*aoR=&aoObj,*ltR=&ltObj;
static int frameNo=1,cmF=1,aoF=1,aoZf=1,hsF=1,lsF=1,nhs,nls;
static Hal Hs[40];
static Lmp Ls[32];
static float aoT[]={.8f,.45f},cmW[]={1.25f,0,0,0, 0,0,1/.45f,0, 0,1,0,0};
static int aoW=2560,aoH=1440;
static float lum3(const float *v){ return .3f*v[0]+.59f*v[1]+.11f*v[2]; }
static unsigned clock_ms;
static unsigned GetTickCount(void){return clock_ms;}
static int fake, draws, tris, error, blend, mask;
static void *bound_vs,*bound_tex;
static float covered,max_covered,curr[8];
static int state(int k,unsigned v){
    if(k==D3DRS_ALPHABLENDENABLE) blend=v;
    if(k==D3DRS_COLORWRITEENABLE) mask=v;
    return 0;
}
#define IDirect3DDevice9_CreateVertexShader(d,b,s) (*(s)=&fake,0)
#define IDirect3DDevice9_CreatePixelShader(d,b,s) (*(s)=&fake,0)
#define IDirect3DDevice9_SetRenderState(d,k,v) state((k),(v))
static int IDirect3DDevice9_SetTexture(Dev *d,int k,void *v){bound_tex=v;return 0;}
#define IDirect3DDevice9_SetRenderTarget(d,k,v) 0
#define IDirect3DDevice9_SetSamplerState(d,k,s,v) 0
static int IDirect3DDevice9_SetVertexShader(Dev *d,void *v){bound_vs=v;return 0;}
#define IDirect3DDevice9_SetPixelShader(d,p) (error)
#define IDirect3DDevice9_SetPixelShaderConstantF(d,k,p,n) (memcpy(curr,p,sizeof(curr)),0)
#define FAILED(x) ((x)<0)
#define Log(...) ((void)0)
static int baseU(void *dev,int type,int n,const void *data,unsigned stride);
#include "waft.h"
static int baseU(void *dev,int type,int n,const void *data,unsigned stride){
    const WfVertex *v=data;
    assert(type==D3DPT_TRIANGLELIST && n%2==0 && stride==24);
    assert(bound_tex==aoR->r[aZ] && bound_vs==&fake && blend && mask==7);
    assert(curr[0]>0 && curr[0]<1 && curr[1]>0 && curr[1]<1);
    assert(curr[4]>0 && curr[4]<=1 && curr[4]>=curr[5] && curr[5]>curr[6]);
    ++draws; tris+=n;
    for(int j=0;j<n*3;j+=6){
        float width=(v[j+1].x-v[j].x)*.5f*aoW;
        float height=(v[j].y-v[j+2].y)*.5f*aoH;
        assert(width>0 && height>0 && width<=98 && height<=98);
        assert(v[j].power>0 && v[j].power<.38f && v[j].z>.65f);
        covered+=width*height;
    }
    return 0;
}

static int render(unsigned ms,float night){
    draws=tris=0; clock_ms=ms; covered=0;
    wfLight(NULL,NULL,night);
    assert(bound_vs==aoR->r[aVS] && !bound_tex && !blend && mask==15);
    assert(draws<=3 && tris<=222);
    assert(covered<.063f*aoW*aoH);
    if(covered>max_covered)max_covered=covered;
    return draws;
}
int main(void){
    bound_vs=aoR->r[aVS]=&aoObj;
    aoR->r[aZ]=&ltObj;
    mask=15;
    wfMake(NULL,ltR->r);
    assert(!render(0,1));
    nhs=1;
    Hs[0]=(Hal){0,0,4,.34f};
    assert(render(0,1)==1 && !render(0,0));
    aoZf=0; assert(!render(0,1)); aoZf=1;
    error=-1; assert(!render(0,1)); error=0;
    Hs[0].z=-1; assert(!render(0,1));
    Hs[0].z=22; assert(!render(0,1));
    Hs[0].z=4; Hs[0].x=5; assert(!render(0,1));
    Hs[0].x=0;
    nls=1;
    Ls[0]=(Lmp){{0,4,0,24},{1,.67f,.36f,.25f},.1f};
    assert(render(0,1)==1);
    nhs=0; assert(render(0,1)==1);
    Ls[0].c[2]=1.2f; assert(!render(0,1)); nls=0;
    nhs=40;
    for(int j=0;j<nhs;j++) Hs[j]=(Hal){(j%8-3.5f)*.38f,(j/8-2)*.24f,3.8f+j*.52f,.73f};
    for(unsigned t=0;t<262144;t+=17) assert(render(t,1)>0);
    printf("CPU draw budget, daytime, occlusion guards, overlap, stale depth and restoration OK. Max quad area %.2f%%\n",100*max_covered/(aoW*aoH));
}
