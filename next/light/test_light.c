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
static float cmE[3];
static float lum3(const float *v){ return .3f*v[0]+.59f*v[1]+.11f*v[2]; }
static unsigned clock_ms;
static unsigned GetTickCount(void){return clock_ms;}
static int fake, draws, tris, error, blend, mask;
static void *bound_vs,*bound_tex;
static float covered,max_covered,curr[8];
static int embers,stretched;
static int sample_fixture;
static int state(int k,unsigned v){
    if(k==D3DRS_ALPHABLENDENABLE) blend=v;
    if(k==D3DRS_COLORWRITEENABLE) mask=v;
    return error==12 && k==D3DRS_ALPHABLENDENABLE && !v ? -1:0;
}
#define IDirect3DDevice9_CreateVertexShader(d,b,s) (*(s)=&fake,0)
#define IDirect3DDevice9_CreatePixelShader(d,b,s) (*(s)=&fake,0)
#define IDirect3DDevice9_SetRenderState(d,k,v) state((k),(v))
static int IDirect3DDevice9_SetTexture(Dev *d,int k,void *v){bound_tex=v;return 0;}
#define IDirect3DDevice9_SetRenderTarget(d,k,v) 0
#define IDirect3DDevice9_SetSamplerState(d,k,s,v) 0
static int IDirect3DDevice9_SetVertexShader(Dev *d,void *v){bound_vs=v;return 0;}
#define IDirect3DDevice9_SetPixelShader(d,p) (error==9 ? -1:0)
#define IDirect3DDevice9_SetPixelShaderConstantF(d,k,p,n) (memcpy(curr,p,sizeof(curr)),error==10 ? -1:0)
#define FAILED(x) ((x)<0)
#define Log(...) ((void)0)
static int baseU(void *dev,int type,int n,const void *data,unsigned stride);
#include "waft.h"
/* Scalar estimate for the open view in tests/atmos.c. The SM3 bytecode is
   tested separately. Approximate 8-bit blending cannot replace readback. */
static void check_fixture(const WfVertex *v,int n){
    enum { W=640,H=360 };
    static unsigned char red[2][H][W];
    int total[2]={0},above=0,below=0,hot=0;
    for(int j=0;j<n*3;j+=6) {
        float cx=(2+v[j+1].x+v[j+2].x)*(.25f*W);
        float cy=(2-v[j+1].y-v[j+2].y)*(.25f*H);
        float a=(v[j+1].x-v[j].x)*(.25f*W),b=(v[j].x-v[j+2].x)*(.25f*W);
        float c=(v[j+1].y-v[j].y)*(.25f*H),d=(v[j].y-v[j+2].y)*(.25f*H);
        float det=a*d-b*c;
        assert(det>0 && v[j].z<8.8f);
        int w=(int)(a+wfAbs(b))+2,h=(int)(d+wfAbs(c))+2;
        for(int y=(int)cy-h;y<=(int)cy+h;y++) for(int x=(int)cx-w;x<=(int)cx+w;x++){
            float u=(d*(x-cx)-b*(cy-y))/det, t=(a*(cy-y)-c*(x-cx))/det;
            float r=1-u*u-t*t;
            if(r<=0) continue;
            assert(x>W/4 && x<W*3/4 && y>0 && y<H*3/4);
            float scatter=curr[4]*r*r*(.5f+.5f*r)*wfAbs(v[j].power);
            for(int i=0;i<2;i++) {
                int step=(int)((231-red[i][y][x])*scatter*(i?.5f:1)+.5f);
                red[i][y][x]+=step;
                total[i]+=step;
                if(!i && v[j].power<0) hot+=step;
            }
        }
    }
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) if(red[0][y][x]) {
        if(y<150) above++; else below++;
    }
    printf("Scalar 640x360 estimate: upper=%d lower=%d red=%d half=%d ember red=%d\n",
           above,below,total[0],total[1],hot);
    assert(above>40 && below>40 && hot>0 && total[1]*10>total[0]*3 && total[1]*10<total[0]*7);
}
static int baseU(void *dev,int type,int n,const void *data,unsigned stride){
    const WfVertex *v=data;
    assert(type==D3DPT_TRIANGLELIST && n%2==0 && stride==24);
    assert(bound_tex==aoR->r[aZ] && bound_vs==&fake && blend && mask==7);
    assert(curr[0]>0 && curr[0]<1 && curr[1]>0 && curr[1]<1);
    assert(curr[4]>0 && curr[4]<=1 && curr[4]>=curr[5] && curr[5]>curr[6]);
    if(error==11) return -1;
    ++draws; tris+=n;
    if(sample_fixture) check_fixture(v,n);
    for(int j=0;j<n*3;j+=6){
        float width=(v[j+1].x-v[j].x)*.5f*aoW;
        float height=(v[j].y-v[j+2].y)*.5f*aoH;
        assert(width>0 && height>0 && width<=98 && height<=98);
        float xy=(v[j+1].y-v[j].y)*.5f*aoH;
        float yx=(v[j].x-v[j+2].x)*.5f*aoW;
        float area=width*height-xy*yx;
        assert(fabsf(xy-yx)<.002f && area>0);
        assert(fabsf(v[j].power)>0 && fabsf(v[j].power)<.44f && v[j].z>.65f);
        if(v[j].power<0){
            embers++;
            /* Width plus height is the trace of the stretch in pixels.
               (1+r)^2/r is at most 5.16 for 1<=r<=2.8. */
            float ratio=(width+height)*(width+height)/area;
            assert(ratio<=5.17f && ratio>=3.999f);
            if(ratio>4.1f) stretched++;
        } else assert(xy==0 && yx==0);
        covered+=area;
    }
    return 0;
}

static int render(unsigned ms,float night){
    draws=tris=0; clock_ms=ms; covered=0;
    int status=wfLight(NULL,NULL,night);
    assert(status==error && (!status || !wfCount));
    assert(bound_vs==aoR->r[aVS] && !bound_tex && !blend && mask==15);
    assert(draws<=3 && tris<=222);
    assert(covered<.063f*aoW*aoH);
    if(covered>max_covered)max_covered=covered;
    return draws;
}
static void stable_sources(void) {
    assert(wfNight(1,0,.50f)==0 && wfNight(1,0,0)==1 && wfNight(.8f,37,.5f)==.8f);
    assert(wfNight(1,10,.5f)>0 && wfNight(1,10,.5f)<wfNight(1,20,.5f));
    WfView view={{1,0,0,0,0,1,0,1,0},.8f,.45f,1.f/2560,1.f/1440};
    WfSource a={{-.3f,.6f,4},{1,.5f,.2f},1,1,0,0,1,{0},0};
    wfWorld(&a,&view,cmE);
    float phase=a.phase;
    float moved[3]={1,1,0};
    a.xyz[0]-=1; a.xyz[2]-=1;
    wfWorld(&a,&view,moved);
    assert(fabsf(a.phase-phase)<1e-5f);
    WfSource b=a; b.xyz[0]+=.5f; wfWorld(&b,&view,moved);
    assert(fabsf(b.phase-a.phase)>.05f);
    WfVertex m[wfQuads*6],n[wfQuads*6];
    float constants[8];
    int count=wfBuild(&view,&a,0,0,m,constants);
    assert(count>0 && count==wfBuild(&view,&a,0,131072u,n,constants));
    assert(!memcmp(m,n,count*sizeof(WfVertex)));
    /* The fourth equally bright emitter must not extinguish the group.
       Swapping the order of the four draws cannot change the selection. */
    nhs=4;
    for(int i=0;i<4;i++) Hs[i]=(Hal){i&1?.6f:-.6f,i&2?.3f:-.3f,4,.34f};
    assert(render(1200,1)==3);
    WfSource first[3];
    memcpy(first,wfLast,sizeof first);
    for(int i=0;i<2;i++){ Hal tmp=Hs[i]; Hs[i]=Hs[3-i]; Hs[3-i]=tmp; }
    assert(render(1200,1)==3);
    for(int j=0;j<3;j++) assert(!memcmp(first[j].world,wfLast[j].world,12));
    float radiance=curr[4];
    frameNo=cmF=aoF=aoZf=hsF=lsF=2;
    assert(render(1216,1)==3 && curr[4]==radiance);
    assert(wfLast[0].priority>wfLast[0].score);
    frameNo=cmF=aoF=aoZf=hsF=lsF=3;
    Hs[0].r+=.002f;
    assert(render(1232,1)==3);
    for(int j=0;j<3;j++) assert(!memcmp(first[j].world,wfLast[j].world,12));
    nhs=0;
}
static void advance(int frames) {
    frameNo+=frames; cmF=aoF=aoZf=hsF=lsF=frameNo;
}
static void contest(int hz) {
    const unsigned start=~0u-35u; /* Cross the 32-bit clock wrap during the rise. */
    const float weak=.47f+.53f*1.7f*.2f;
    nhs=4; nls=0;
    for(int i=0;i<4;i++) Hs[i]=(Hal){i&1?.9f:-.9f,i&2?-.55f:.55f,4.2f,.7f};
    Hs[2].r=.2f; Hs[3].r=.18f;
    advance(2); assert(render(start-70,1)==3);
    Hs[3].r=(weak*1.1198f-.47f)/(.53f*1.7f);
    advance(1); assert(render(start-35,1)==3 && wfLast[2].world[0]<0 && curr[4]<.01f);
    Hs[3].r=(weak*1.1202f-.47f)/(.53f*1.7f);
    float full=weak*1.1202f*(.42f+.58f*wfSmooth(.1202f*4)),last=0;
    int ms=0;
    for(int i=0;ms<100;i++) {
        ms=(i*1000+hz/2)/hz;
        Hal tmp=Hs[0]; Hs[0]=Hs[3]; Hs[3]=tmp;
        advance(1); assert(render(start+ms,1)==3 && wfLast[2].world[0]>.89f);
        float relative=curr[4]/full;
        assert(relative>=last && relative-last<1.01f*10/hz+.011f && relative<=1.00001f);
        if(!ms) assert(relative<.02f);
        last=relative;
    }
    assert(ms<=105 && last>.99999f);
    /* A disappeared source is not retained. Removing competition preserves
       the exact ordinary gain, even during a new transition. */
    for(int i=0;i<4;i++) Hs[i]=(Hal){i&1?.9f:-.9f,i&2?-.55f:.55f,4.2f,.2f};
    wfAge[0]=wfAge[1]=wfAge[2]=0;
    advance(1); assert(render(start+ms+16,1)==3 && fabsf(curr[4]-.42f*weak)<.00001f);
    for(nhs=3;nhs>0;nhs--) {
        wfAge[0]=wfAge[1]=wfAge[2]=0;
        advance(1); assert(render(start+ms+(5-nhs)*16,1)==nhs && fabsf(curr[4]-weak)<.00001f);
    }
    advance(1); assert(!render(start+ms+80,1) && !wfCount);
}
static void forget_sources(void) {
    nhs=1; Hs[0]=(Hal){0,0,4,.34f};
    advance(1); assert(render(300,1)==1);
    advance(1); assert(render(310,1)==1 && wfLast[0].priority>wfLast[0].score);
    advance(2); assert(render(320,1)==1 && wfLast[0].priority==wfLast[0].score);
    advance(1); assert(render(500,1)==1 && wfLast[0].priority==wfLast[0].score);
    cmE[0]=2.1f; Hs[0].x=-2.1f; /* Same world position after a camera cut. */
    advance(1); assert(render(510,1)==1 && wfLast[0].priority==wfLast[0].score);
    advance(1); aoZf--; assert(!render(520,1) && !wfCount); aoZf=frameNo;
    cmE[0]=Hs[0].x=0;
    WfSource p=wfLast[0],near[2]={p,p};
    near[0].world[0]+=.21f; near[1].world[0]+=.05f;
    assert(wfMatch(&p,near,2,0)==1 && wfMatch(&p,near,2,2)==0);
    near[0].fire=near[1].fire=0;
    assert(wfMatch(&p,near,2,0)<0);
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
    for(error=9;error<=12;error++) assert(render(0,1)==(error==12));
    error=0;
    Hs[0].z=-1; assert(!render(0,1));
    Hs[0].z=22; assert(!render(0,1));
    Hs[0].z=4; Hs[0].x=5; assert(!render(0,1));
    Hs[0].x=0;
    nls=1;
    Ls[0]=(Lmp){{0,4,0,24},{1,.67f,.36f,.25f},.1f};
    assert(render(0,1)==1);
    Hs[0].r=3; assert(render(0,1)==1 && !wfLast[0].fire);
    nhs=0; assert(render(0,1)==1);
    Ls[0].c[2]=1.2f; assert(!render(0,1)); nls=0;
    stable_sources();
    nhs=40;
    for(int j=0;j<nhs;j++) Hs[j]=(Hal){(j%8-3.5f)*.38f,(j/8-2)*.24f,3.8f+j*.52f,.73f};
    for(unsigned t=0;t<262144;t+=17) assert(render(t,1)>0);
    assert(embers>0 && stretched>500);
    printf("Embers: %d generated, %d elongated. Ties, world phase, daylight and clock wrap OK.\n",embers,stretched);
    printf("CPU draw budget, daytime, occlusion guards, overlap, stale depth and restoration OK. Max quad area %.2f%%\n",100*max_covered/(aoW*aoH));
    contest(30); contest(60); contest(144); forget_sources();
    sample_fixture=1; aoW=640; aoH=360;
    nhs=1; Hs[0]=(Hal){0,0,4,.34f};
    assert(render(37000,1)==1);
}
