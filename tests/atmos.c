/* Isolated SM3 readback fixture. The real light pass sees an INTZ texture
   filled with known camera depths, without the game's MSAA resolve or TAA. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>

enum { W=640, H=360, SPLIT=150, aZ=0, aVS=7, lPt=10 };
typedef IDirect3DDevice9 Dev;
typedef struct { void *r[16]; } AoR;
typedef struct { float x,y,z,r; } Hal;
typedef struct { float p[4],c[4],amb; } Lmp;
static AoR aoObj,ltObj,*aoR=&aoObj,*ltR=&ltObj;
static int frameNo=1,cmF=1,aoF=1,aoZf=1,hsF=1,lsF=1,nhs=1,nls;
static Hal Hs[40]={{0,0,4,.34f}};
static Lmp Ls[32];
static UINT aoW=W,aoH=H;
static float aoT[]={.8f,.45f,1.f/W,1.f/H};
static float cmW[]={1.25f,0,0,0, 0,0,1/.45f,0, 0,1,0,0};
static float cmE[3];
static float lum3(const float *v){ return .3f*v[0]+.59f*v[1]+.11f*v[2]; }
static Dev *d;
static IDirect3DSurface9 *target,*copy,*depth;
static FILE *out;
static const char *phase="init";
static unsigned draws;
#define REQUIRE(c) do { if(!(c)) { fprintf(out,"FAIL %s line=%d %s\n",phase,__LINE__,#c); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(FAILED(hr_)) { \
    fprintf(out,"FAIL %s line=%d hr=%08lx %s\n",phase,__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)
static HRESULT baseU(Dev *device,D3DPRIMITIVETYPE t,UINT count,const void *v,UINT stride) {
    REQUIRE(t==D3DPT_TRIANGLELIST && count>0 && count<=74 && stride==24);
    OK(IDirect3DDevice9_DrawPrimitiveUP(device,t,count,v,stride));
    ++draws;
    return S_OK;
}
/* Use identical real quads in every comparison, including the moving dust. */
#define GetTickCount() 37000u
#define Log(...) ((void)0)
#include "../next/light/waft.h"
#undef Log
#undef GetTickCount

enum { OPEN, BLOCK_SOURCE, BLOCK_PARTICLES, HALF_SOURCE, DAY, STALE, REPEAT };
static const char *names[]={"open","blocked-source","foreground","half-source","day","stale","repeat"};
static const DWORD bg=0x79182739u;
static DWORD reference[H][W];
static unsigned openEnergy;
static float project(float meters) { return 1.f-.1f/meters; }

static void check_scene(int mode) {
    /* Emitter at 4 m. Its four probes are ~9 px from (320,180).
       The top mask intersects the visible plume but misses every probe. */
    const D3DRECT source={W/2-13,H/2-13,W/2+13,H/2+13}, top={0,0,W,SPLIT};
    phase=names[mode];
    draws=0;
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,depth));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,bg,project(9),0));
    if(mode==BLOCK_SOURCE || mode==HALF_SOURCE) {
        /* visible = saturate((Z - 4 + .09) * 8). At 3.9725 m it is .5. */
        float z=mode==HALF_SOURCE ? 3.9725f:2.f;
        OK(IDirect3DDevice9_Clear(d,1,&source,D3DCLEAR_ZBUFFER,0,project(z),0));
    } else if(mode==BLOCK_PARTICLES) {
        OK(IDirect3DDevice9_Clear(d,1,&top,D3DCLEAR_ZBUFFER,0,project(2),0));
    }
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    aoZf=mode==STALE ? 0:frameNo;
    OK(IDirect3DDevice9_BeginScene(d));
    REQUIRE(wfLight(d,target,wfNight(1.f,0,mode==DAY ? .50f:0.f))==0);
    OK(IDirect3DDevice9_EndScene(d));
    REQUIRE(draws==(mode==DAY || mode==STALE ? 0u:1u));
    DWORD state;
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ALPHABLENDENABLE,&state));
    REQUIRE(!state);
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_COLORWRITEENABLE,&state));
    REQUIRE(state==15);
    IDirect3DBaseTexture9 *sampler;
    OK(IDirect3DDevice9_GetTexture(d,0,&sampler));
    REQUIRE(!sampler);
    IDirect3DVertexShader9 *vs;
    OK(IDirect3DDevice9_GetVertexShader(d,&vs));
    REQUIRE(!vs);

    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    unsigned upper=0,lower=0,red=0,green=0,blue=0;
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        DWORD p=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x];
        REQUIRE((p>>24)==(bg>>24)); /* preserved destination alpha */
        if(mode==OPEN) reference[y][x]=p;
        if(mode==BLOCK_SOURCE || mode==STALE || mode==DAY) REQUIRE(p==bg);
        if(mode==BLOCK_PARTICLES) REQUIRE(p==(y<SPLIT ? bg:reference[y][x]));
        if(mode==REPEAT) REQUIRE(p==reference[y][x]);
        if(p==bg) continue;
        REQUIRE(x>W/4 && x<3*W/4 && y>0 && y<3*H/4);
        int r=(int)((p>>16)&255)-(int)((bg>>16)&255);
        int g=(int)((p>>8)&255)-(int)((bg>>8)&255);
        int b=(int)(p&255)-(int)(bg&255);
        REQUIRE(r>=0 && g>=0 && b>=0);
        red+=r; green+=g; blue+=b;
        if(y<SPLIT) upper++; else lower++;
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    fprintf(out,"%s draws=%u upper=%u lower=%u rgb_delta=%u,%u,%u\n",
            phase,draws,upper,lower,red,green,blue);
    if(mode==OPEN) {
        REQUIRE(upper>40 && lower>40 && red>green && green>blue && blue>0);
        openEnergy=red;
    }
    /* Allow quantization in the low-power tails and near the emitter itself. */
    if(mode==HALF_SOURCE) REQUIRE(red*10>openEnergy*3 && red*10<openEnergy*7);
}

int main(void) {
    out=fopen("atmos-test.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    HWND h=CreateWindowExA(0,"STATIC","Atmos D3D9",WS_POPUP|WS_VISIBLE,0,0,W,H,NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=W; pp.BackBufferHeight=H; pp.BackBufferFormat=D3DFMT_A8R8G8B8;
    pp.BackBufferCount=1; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h;
    pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&target));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    IDirect3DTexture9 *z;
    OK(IDirect3DDevice9_CreateTexture(d,W,H,1,D3DUSAGE_DEPTHSTENCIL,
        (D3DFORMAT)MAKEFOURCC('I','N','T','Z'),D3DPOOL_DEFAULT,&z,NULL));
    OK(IDirect3DTexture9_GetSurfaceLevel(z,0,&depth));
    aoR->r[aZ]=z;
    wfMake(d,ltR->r);
    REQUIRE(ltR->r[wfVS] && ltR->r[wfPS]);
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(IDirect3DDevice9_SetFVF(d,D3DFVF_XYZW|D3DFVF_TEX1));
    const float projection[]={1,-.1f,0,0};
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,projection,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,1,aoT,1));
    for(int mode=OPEN;mode<=REPEAT;mode++) check_scene(mode);
    OK(IDirect3DDevice9_SetPixelShader(d,NULL));
    IDirect3DPixelShader9_Release((IDirect3DPixelShader9*)ltR->r[wfPS]);
    IDirect3DVertexShader9_Release((IDirect3DVertexShader9*)ltR->r[wfVS]);
    IDirect3DSurface9_Release(depth);
    IDirect3DTexture9_Release(z);
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(target);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    DestroyWindow(h);
    fprintf(out,"PASS\n");
    return fclose(out)!=0;
}
