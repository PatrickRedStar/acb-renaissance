/* Private D3D9 test device. Include first, open out before filmOpen().
   The caller owns the returned textures and shaders, and the log. */
#ifndef FILM_DEVICE_H
#define FILM_DEVICE_H
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { FW=320, FH=180 };
typedef IDirect3DDevice9 Dev;
static FILE *out;
static Dev *d;
static IDirect3D9 *filmApi;
static HWND filmWindow;
static IDirect3DSurface9 *filmTarget,*filmReadback;

#define REQUIRE(cond) do { if(!(cond)){ \
    fprintf(out?out:stderr,"FAIL line=%d %s\n",__LINE__,#cond); exit(2); \
} } while(0)
#define OK(expr) do { HRESULT filmHr_=(expr); if(FAILED(filmHr_)){ \
    fprintf(out?out:stderr,"FAIL line=%d hr=%08lx %s\n",__LINE__,(DWORD)filmHr_,#expr); exit(3); \
} } while(0)

static void filmOpen(void){
    REQUIRE(out && !d && !filmWindow);
    filmWindow=CreateWindowExA(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,"STATIC","Film D3D9",
        WS_POPUP,0,0,FW,FH,NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(filmWindow && !IsWindowVisible(filmWindow));
    filmApi=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(filmApi);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=FW; pp.BackBufferHeight=FH;
    pp.BackBufferFormat=D3DFMT_UNKNOWN; pp.BackBufferCount=1;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=filmWindow;
    pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(filmApi,D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,filmWindow,
        D3DCREATE_HARDWARE_VERTEXPROCESSING|D3DCREATE_FPU_PRESERVE,&pp,&d));
    OK(IDirect3DDevice9_CreateRenderTarget(d,FW,FH,D3DFMT_A8R8G8B8,
        D3DMULTISAMPLE_NONE,0,FALSE,&filmTarget,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,FW,FH,D3DFMT_A8R8G8B8,
        D3DPOOL_SYSTEMMEM,&filmReadback,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,filmTarget));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    D3DVIEWPORT9 vp={0,0,FW,FH,0.f,1.f};
    OK(IDirect3DDevice9_SetViewport(d,&vp));
    static const D3DRENDERSTATETYPE disabled[]={
        D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_STENCILENABLE,D3DRS_ALPHATESTENABLE,
        D3DRS_ALPHABLENDENABLE,D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_DITHERENABLE,
        D3DRS_FOGENABLE,D3DRS_LIGHTING,D3DRS_SCISSORTESTENABLE,D3DRS_SRGBWRITEENABLE,
        D3DRS_MULTISAMPLEANTIALIAS,D3DRS_CLIPPLANEENABLE
    };
    for(size_t i=0;i<sizeof disabled/sizeof disabled[0];++i)
        OK(IDirect3DDevice9_SetRenderState(d,disabled[i],FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE,0xf));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0,1.f,0));
}

/* Call after EndScene. DWORD values are 0xAARRGGBB, top row first. */
static void filmGrab(DWORD *dst){
    REQUIRE(dst && d && filmTarget && filmReadback);
    OK(IDirect3DDevice9_GetRenderTargetData(d,filmTarget,filmReadback));
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(filmReadback,&lock,NULL,D3DLOCK_READONLY));
    REQUIRE(lock.pBits && lock.Pitch>=(INT)(FW*sizeof(DWORD)));
    for(UINT y=0;y<FH;++y)
        memcpy(dst+y*FW,(const BYTE*)lock.pBits+y*lock.Pitch,FW*sizeof(DWORD));
    OK(IDirect3DSurface9_UnlockRect(filmReadback));
}

static IDirect3DTexture9 *filmMap(const char *file,UINT side){
    REQUIRE(d && file && side && side<=16384 && !(side&(side-1)));
    FILE *f=fopen(file,"rb");
    DWORD h[5];
    REQUIRE(f && fread(h,sizeof h,1,f)==1);
    REQUIRE(h[0]==0x31304448u && h[1]==side && h[2]==side && h[3]==D3DFMT_DXT1);
    UINT levels=0;
    long length=sizeof h;
    for(UINT s=side;s;s>>=1){
        UINT blocks=(s+3)/4;
        length+=(long)(blocks*blocks*8);
        ++levels;
    }
    REQUIRE(h[4]==levels && !fseek(f,0,SEEK_END) && ftell(f)==length);
    REQUIRE(!fseek(f,sizeof h,SEEK_SET));
    IDirect3DTexture9 *tex=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,side,side,levels,0,D3DFMT_DXT1,
        D3DPOOL_MANAGED,&tex,NULL));
    REQUIRE(IDirect3DTexture9_GetLevelCount(tex)==levels);
    for(UINT i=0;i<levels;++i){
        UINT s=side>>i,blocks=(s+3)/4,bytes=8*blocks;
        D3DSURFACE_DESC desc;
        OK(IDirect3DTexture9_GetLevelDesc(tex,i,&desc));
        REQUIRE(desc.Width==s && desc.Height==s && desc.Format==D3DFMT_DXT1);
        D3DLOCKED_RECT lock;
        OK(IDirect3DTexture9_LockRect(tex,i,&lock,NULL,0));
        REQUIRE(lock.pBits && lock.Pitch>=(INT)bytes);
        for(UINT row=0;row<blocks;++row)
            REQUIRE(fread((BYTE*)lock.pBits+row*lock.Pitch,1,bytes,f)==bytes);
        OK(IDirect3DTexture9_UnlockRect(tex,i));
    }
    REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
    return tex;
}

static IDirect3DPixelShader9 *filmShader(const char *file){
    static DWORD code[65536/sizeof(DWORD)];
    REQUIRE(d && file);
    FILE *f=fopen(file,"rb");
    REQUIRE(f && !fseek(f,0,SEEK_END));
    long size=ftell(f);
    REQUIRE(size>=8 && size<=(long)sizeof code && !(size%4));
    REQUIRE(!fseek(f,0,SEEK_SET) && fread(code,1,(size_t)size,f)==(size_t)size);
    REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
    REQUIRE(code[0]==D3DPS_VERSION(3,0) && code[size/4-1]==D3DPS_END());
    IDirect3DPixelShader9 *ps=NULL;
    OK(IDirect3DDevice9_CreatePixelShader(d,code,&ps));
    return ps;
}

static void filmClose(void){
    if(filmReadback){IDirect3DSurface9_Release(filmReadback);filmReadback=NULL;}
    if(filmTarget){IDirect3DSurface9_Release(filmTarget);filmTarget=NULL;}
    if(d){IDirect3DDevice9_Release(d);d=NULL;}
    if(filmApi){IDirect3D9_Release(filmApi);filmApi=NULL;}
    if(filmWindow){REQUIRE(DestroyWindow(filmWindow));filmWindow=NULL;}
}
#endif
