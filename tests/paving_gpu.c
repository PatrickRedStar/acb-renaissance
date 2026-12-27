/* D3D9 fixture. Full private variants are checked at CreatePixelShader;
   only the three isolated fragments are exercised by the pixel tests. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIDE=32 };
typedef IDirect3DDevice9 Dev;
static FILE *out;
static Dev *d;
static IDirect3DSurface9 *target,*copy;
#define REQUIRE(c) do { if(!(c)) { fprintf(out,"FAIL line=%d %s\n",__LINE__,#c); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(FAILED(hr_)) { \
    fprintf(out,"FAIL line=%d hr=%08lx %s\n",__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)

static const DWORD *load(const char *name,int vertex) {
    static DWORD code[8192];
    FILE *f=fopen(name,"rb");
    REQUIRE(f!=NULL);
    size_t n=fread(code,4,8192,f);
    REQUIRE(n>=4 && feof(f) && ftell(f)==(long)(n*4));
    REQUIRE(code[0]==(vertex?0xfffe0300:0xffff0300) && code[n-1]==0xffff);
    fclose(f);
    return code;
}
static IDirect3DTexture9 *field(DWORD a,DWORD b) {
    IDirect3DTexture9 *tex=NULL;
    D3DLOCKED_RECT r;
    OK(IDirect3DDevice9_CreateTexture(d,256,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,NULL));
    OK(IDirect3DTexture9_LockRect(tex,0,&r,NULL,0));
    for(int i=0;i<256;i++) ((DWORD*)r.pBits)[i]=i<128?a:b;
    OK(IDirect3DTexture9_UnlockRect(tex,0));
    return tex;
}
static void bindField(DWORD slot,IDirect3DTexture9 *tex) {
    OK(IDirect3DDevice9_SetTexture(d,slot,(IDirect3DBaseTexture9*)tex));
    OK(IDirect3DDevice9_SetSamplerState(d,slot,D3DSAMP_MINFILTER,D3DTEXF_POINT));
    OK(IDirect3DDevice9_SetSamplerState(d,slot,D3DSAMP_MAGFILTER,D3DTEXF_POINT));
    OK(IDirect3DDevice9_SetSamplerState(d,slot,D3DSAMP_MIPFILTER,D3DTEXF_NONE));
}
typedef struct { float pos[4],uv[4],eye[4],t[4],b[4],n[4]; } Vertex;

static DWORD check(const char *name,float u,float eye,IDirect3DTexture9 *height,
                   int wantR,int wantG,int wantA) {
    Vertex vertices[4];
    for(int i=0;i<4;i++) {
        Vertex v={{(i&1)?1:-1,(i&2)?-1:1,.5f,1},{u,.5f,0,0},{eye,0,1,0},
                  {1,0,0,0},{0,1,0,0},{0,0,1,0}};
        vertices[i]=v;
    }
    bindField(7,height);
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex)));
    OK(IDirect3DDevice9_EndScene(d));
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    D3DLOCKED_RECT r;
    OK(IDirect3DSurface9_LockRect(copy,&r,NULL,D3DLOCK_READONLY));
    DWORD value=((DWORD*)((BYTE*)r.pBits+r.Pitch*(SIDE/2)))[SIDE/2];
    OK(IDirect3DSurface9_UnlockRect(copy));
    int red=(value>>16)&255,green=(value>>8)&255,alpha=value>>24;
    fprintf(out,"%s %d %d %d\n",name,red,green,alpha);
    REQUIRE(abs(red-wantR)<=1 && abs(green-wantG)<=1 && alpha==wantA);
    return value;
}
int main(void) {
    out=fopen("paving-test.txt","w");
    if(!out) return 1;
    HWND h=CreateWindowExA(0,"STATIC","Paving D3D9",WS_POPUP|WS_VISIBLE,0,0,SIDE,SIDE,
                           NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=SIDE; pp.BackBufferHeight=SIDE; pp.BackBufferFormat=D3DFMT_UNKNOWN;
    pp.hDeviceWindow=h; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.Windowed=TRUE;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    IDirect3DPixelShader9 *ps=NULL;
    const char *path[]={"wide.ps","soft.ps","test.ps"};
    for(int i=0;i<3;i++) {
        OK(IDirect3DDevice9_CreatePixelShader(d,load(path[i],0),&ps));
        if(i<2) IDirect3DPixelShader9_Release(ps);
    }
    fprintf(out,"created wide soft\n");
    IDirect3DVertexShader9 *vs=NULL;
    OK(IDirect3DDevice9_CreateVertexShader(d,load("test.vs",1),&vs));
#define ELEM(n,type,index) {0,16*(n),D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,type,index}
    const D3DVERTEXELEMENT9 fmt[]={
        ELEM(0,D3DDECLUSAGE_POSITION,0),ELEM(1,D3DDECLUSAGE_TEXCOORD,0),
        ELEM(2,D3DDECLUSAGE_TEXCOORD,4),ELEM(3,D3DDECLUSAGE_TEXCOORD,5),
        ELEM(4,D3DDECLUSAGE_TEXCOORD,6),ELEM(5,D3DDECLUSAGE_TEXCOORD,7),D3DDECL_END()};
    IDirect3DVertexDeclaration9 *decl=NULL;
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,fmt,&decl));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_CreateRenderTarget(d,SIDE,SIDE,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,SIDE,SIDE,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,target));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    IDirect3DTexture9 *norm=field(0x2a000000,0xd2000000),*diff=field(0x2f3c0000,0xc1be0000);
    IDirect3DTexture9 *low=field(0,0),*high=field(0xffffffff,0xffffffff);
    bindField(0,norm); bindField(2,diff);
    DWORD initial=check("recess",.503f,2,low,51,42,193);
    check("ridge",.497f,2,high,213,210,47);
    check("far",.503f,30,low,190,210,193);
    REQUIRE(initial==check("repeat",.503f,2,low,51,42,193));
    IDirect3DTexture9_Release(norm); IDirect3DTexture9_Release(diff);
    IDirect3DTexture9_Release(low); IDirect3DTexture9_Release(high);
    IDirect3DSurface9_Release(copy); IDirect3DSurface9_Release(target);
    IDirect3DPixelShader9_Release(ps); IDirect3DVertexShader9_Release(vs);
    IDirect3DVertexDeclaration9_Release(decl);
    IDirect3DDevice9_Release(d); IDirect3D9_Release(api);
    DestroyWindow(h);
    fprintf(out,"PASS\n"); fclose(out);
    return 0;
}
