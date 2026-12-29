/* Private x86 D3D9 timing fixture. The local proxy selects gfx_roma01.dll
   through gfx_auto.txt at Present 30. Use the normal COM calls throughout. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH=320, HEIGHT=240, FRAMES=260, DRAWS=80, FIRST=100, MIDDLE=190, NEXT=57 };
enum { HEADER=1024, FRAME_WORDS=64, FRAME_ROWS=4096, DRAW_WORDS=8 };
typedef struct { float x,y,z,rhw; DWORD color; } Vertex;
_Static_assert(sizeof(void*)==4 && sizeof(Vertex)==20 && sizeof(DWORD)==4,"x86 fixture");
static FILE *out;
static unsigned frame,ordinal;

static void report(const char *format,...) {
    va_list args;
    va_start(args,format);
    vfprintf(out,format,args);
    va_end(args);
    fflush(out);
    va_start(args,format);
    vprintf(format,args);
    va_end(args);
    fflush(stdout);
}
#define CHECK(c) do { if(!(c)) { report("FAIL frame=%u draw=%u line=%d %s\n", \
    frame,ordinal,__LINE__,#c); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(hr_!=D3D_OK) { \
    report("FAIL frame=%u draw=%u line=%d hr=%08lx %s\n", \
           frame,ordinal,__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)

static void local_module(const WCHAR *name) {
    WCHAR path[MAX_PATH],actual[MAX_PATH];
    HMODULE mod=GetModuleHandleW(name);
    CHECK(mod!=NULL);
    DWORD n=GetFullPathNameW(name,MAX_PATH,path,NULL);
    CHECK(n>0 && n<MAX_PATH);
    n=GetModuleFileNameW(mod,actual,MAX_PATH);
    CHECK(n>0 && n<MAX_PATH && lstrcmpiW(path,actual)==0);
}

static IDirect3DVertexBuffer9 *triangles(IDirect3DDevice9 *d) {
    const DWORD fvf=D3DFVF_XYZRHW|D3DFVF_DIFFUSE;
    IDirect3DVertexBuffer9 *vb=NULL;
    OK(IDirect3DDevice9_CreateVertexBuffer(d,DRAWS*3*sizeof(Vertex),D3DUSAGE_WRITEONLY,
                                          fvf,D3DPOOL_MANAGED,&vb,NULL));
    Vertex *v=NULL;
    OK(IDirect3DVertexBuffer9_Lock(vb,0,0,(void**)&v,0));
    CHECK(v!=NULL);
    for(unsigned i=0;i<DRAWS;i++) {
        float x=(float)(32*(i%10)),y=(float)(30*(i/10));
        DWORD c=(i+i/10)%2 ? 0xff5ebba9u : 0xffe6a759u;
        v[3*i+0]=(Vertex){x+3,y+26,.5f,1,c};
        v[3*i+1]=(Vertex){x+16,y+3,.5f,1,c};
        v[3*i+2]=(Vertex){x+29,y+26,.5f,1,c};
    }
    OK(IDirect3DVertexBuffer9_Unlock(vb));
    OK(IDirect3DDevice9_SetFVF(d,fvf));
    OK(IDirect3DDevice9_SetStreamSource(d,0,vb,0,sizeof(Vertex)));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_LIGHTING,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_COLORARG1,D3DTA_DIFFUSE));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE));
    return vb;
}

/* This one synchronous readback occurs after the final EndScene. It cannot
   contribute to either of the two measured draw intervals. */
static void visible(IDirect3DDevice9 *d) {
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,WIDTH,HEIGHT,D3DFMT_A8R8G8B8,
                                                   D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    D3DLOCKED_RECT lock={0};
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    CHECK(lock.pBits && lock.Pitch>=4*WIDTH);
    for(unsigned i=0;i<DRAWS;i++) {
        const DWORD *row=(const DWORD*)((const BYTE*)lock.pBits+(30*(i/10)+18)*lock.Pitch);
        CHECK((row[32*(i%10)+16]&0xffffff)==((i+i/10)%2 ? 0x5ebba9u : 0xe6a759u));
        CHECK((row[32*(i%10)]&0xffffff)==0x10232au);
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
}

static void measured(void) {
    /* Map only the header, frame ring and populated draw rows of ACBW v1. */
    const DWORD offset=HEADER+FRAME_ROWS*FRAME_WORDS;
    const DWORD bytes=(offset+(FRAMES*DRAWS+1)*DRAW_WORDS)*sizeof(DWORD);
    HANDLE file=CreateFileW(L"acbw.bin",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);
    HANDLE mapping=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
    CHECK(mapping!=NULL);
    const DWORD *h=(const DWORD*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,bytes);
    CHECK(h!=NULL);
    CHECK(h[0]==0x39574241u && h[1]==1 && h[3] && h[11]==GetCurrentProcessId());
    CHECK(h[4]==FRAMES && h[5]==FRAMES*DRAWS);
    for(unsigned f=1;f<=FRAMES;f++) {
        const DWORD *r=h+HEADER+f*FRAME_WORDS;
        CHECK(r[0]==f && r[63]==f && r[27]==D3D_OK && !r[38]);
        CHECK(r[14]==1+(f-1)*DRAWS && r[15]==DRAWS);
        if(f>30) CHECK(!memcmp(r+40,"gfx_roma01.dll",sizeof("gfx_roma01.dll")));
        for(unsigned j=0;j<DRAWS;j++) {
            DWORD seq=r[14]+j;
            const DWORD *draw=h+offset+seq*DRAW_WORDS;
            CHECK(draw[0]==seq && draw[7]==seq && draw[1]==f && draw[6]==D3D_OK);
            CHECK(draw[4]==1 && draw[5]==(1u|(D3DPT_TRIANGLELIST<<8)));
        }
    }
    const DWORD *a=h+HEADER+FIRST*FRAME_WORDS,*b=h+HEADER+MIDDLE*FRAME_WORDS;
    double before=1000.*a[57]/h[3],gap=1000.*b[58]/h[3];
    report("GAPTEST first_frame=%d first_seq=%lu before_ms=%.3f gap_frame=%d next_draw=%lu "
           "next_seq=%lu gap_ms=%.3f module=gfx_roma01.dll\n",
           FIRST,a[14],before,MIDDLE,b[59],b[14]+b[59]-1,gap);
    CHECK(before>=50 && gap>=50 && b[59]==NEXT);
    CHECK(UnmapViewOfFile(h));
    CHECK(CloseHandle(mapping));
    CHECK(CloseHandle(file));
}

int main(void) {
    out=fopen("gap-test.txt","wb");
    if(!out) return 1;
    local_module(L"d3d9.dll");
    HWND window=CreateWindowExW(0,L"STATIC",L"Gap timing",WS_POPUP|WS_VISIBLE,
                               0,0,WIDTH,HEIGHT,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(window!=NULL);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(api!=NULL);
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE; pp.hDeviceWindow=window; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=WIDTH; pp.BackBufferHeight=HEIGHT; pp.BackBufferCount=1;
    pp.BackBufferFormat=D3DFMT_A8R8G8B8;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9 *d=NULL;
    OK(IDirect3D9_CreateDevice(api,D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                               D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    IDirect3DVertexBuffer9 *vb=triangles(d);
    unsigned presents=0,draws=0,pauses=0;
    for(frame=1;frame<=FRAMES;frame++) {
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) {
            CHECK(msg.message!=WM_QUIT);
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0xff10232au,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        for(ordinal=1;ordinal<=DRAWS;ordinal++) {
            if((frame==FIRST && ordinal==1) || (frame==MIDDLE && ordinal==NEXT)) {
                ++pauses;
                Sleep(70);
            }
            OK(IDirect3DDevice9_DrawPrimitive(d,D3DPT_TRIANGLELIST,3*(ordinal-1),1));
            ++draws;
        }
        ordinal=0;
        OK(IDirect3DDevice9_EndScene(d));
        if(frame==FRAMES) visible(d);
        OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL));
        ++presents;
        if(frame==30) local_module(L"gfx_roma01.dll");
    }
    CHECK(presents==FRAMES && draws==FRAMES*DRAWS && pauses==2);
    measured();
    IDirect3DVertexBuffer9_Release(vb);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    CHECK(DestroyWindow(window));
    report("PASS presents=%u draws=%u per_frame=%d visible=%d pauses=%u sleep_ms=70\n",
           presents,draws,DRAWS,DRAWS,pauses);
    return fclose(out)!=0;
}
