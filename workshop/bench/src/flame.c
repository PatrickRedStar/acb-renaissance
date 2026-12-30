/* Flame layer on a transparent orange DXT5 sheet. AO names the generated shader header.
   ps_3_0/vs_3_0 bytecode is the module's own FireP, FireQ and FireV. */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#pragma GCC diagnostic ignored "-Wunused-variable"
#include AO
enum { N=256 };
static FILE *out;
#define OK(c) do { HRESULT h_=(c); if(FAILED(h_)) { fprintf(out,"FAIL line=%d hr=%08lx\n",__LINE__,(DWORD)h_); exit(3); } } while(0)
#define RS(s,v) OK(IDirect3DDevice9_SetRenderState(d,D3DRS_##s,v))
static IDirect3DDevice9 *d;
static IDirect3DTexture9 *solid(D3DFORMAT f,const void *block,int size,int rows) {
    IDirect3DTexture9 *t; D3DLOCKED_RECT l;
    OK(IDirect3DDevice9_CreateTexture(d,64,64,1,0,f,D3DPOOL_MANAGED,&t,NULL));
    OK(IDirect3DTexture9_LockRect(t,0,&l,NULL,0));
    for(int y=0;y<rows;y++) for(int x=0;x<rows;x++) memcpy((BYTE*)l.pBits+y*l.Pitch+x*size,block,size);
    OK(IDirect3DTexture9_UnlockRect(t,0));
    return t;
}
int main(int argc,char **argv) {
    if(argc!=2) return 1;
    out=fopen(argv[1],"wb"); if(!out) return 1;
    setbuf(out,NULL);
    HWND w=CreateWindowExA(0,"STATIC","Flame D3D9",WS_POPUP|WS_VISIBLE,0,0,N,N,NULL,NULL,GetModuleHandleA(NULL),NULL);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION); if(!api) return 1;
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=pp.BackBufferHeight=N; pp.BackBufferFormat=D3DFMT_A8R8G8B8; pp.BackBufferCount=1;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=w; pp.Windowed=TRUE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,w,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    IDirect3DPixelShader9 *ps[2]; IDirect3DVertexShader9 *vs;
    OK(IDirect3DDevice9_CreatePixelShader(d,FireP,&ps[0]));
    OK(IDirect3DDevice9_CreatePixelShader(d,FireQ,&ps[1]));
    OK(IDirect3DDevice9_CreateVertexShader(d,FireV,&vs));
    /* DXT5: 8 alpha bytes, then RGB565 (1,.504,.066) = 0xfc02 */
    static const BYTE clear[16]={0,0,0,0,0,0,0,0,0x02,0xfc,0x02,0xfc}, full[16]={255,255,0,0,0,0,0,0,0x02,0xfc,0x02,0xfc};
    static const DWORD grey=0xff808080; static const float one=1;
    IDirect3DTexture9 *sheet[2]={solid(D3DFMT_DXT5,clear,16,16),solid(D3DFMT_DXT5,full,16,16)};
    IDirect3DTexture9 *noise=solid(D3DFMT_A8R8G8B8,&grey,4,64),*depth=solid(D3DFMT_R32F,&one,4,64);
    OK(IDirect3DDevice9_SetTexture(d,8,(void*)depth)); OK(IDirect3DDevice9_SetTexture(d,9,(void*)noise));
    static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    static const float frame[4]={1.f/N,1.f/N,0,0},ones[4]={1,1,1,1},zero[4]={0};
    /* time, columns, rows, strength; bottom at v=0, own colour, brightness 1.55; J.w=1: ONE/ONE in the game */
    static const float fire[12]={0,1,1,1, 1,.15f,1.55f,0, 0,0,0,1};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,190,identity,4));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,100,frame,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,16,zero,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,90,zero,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,91,zero,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,92,ones,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,93,zero,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,ones,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,190,fire,3));
    OK(IDirect3DDevice9_SetVertexShader(d,vs)); OK(IDirect3DDevice9_SetFVF(d,D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1));
    RS(ZENABLE,FALSE); RS(CULLMODE,D3DCULL_NONE); RS(ALPHABLENDENABLE,TRUE); RS(SRCBLEND,D3DBLEND_ONE);
    /* Quad on the central half of the target. */
    static const struct { float p[3]; DWORD c; float u,v; } quad[4]={
        {{-.5f,.5f,.5f},~0u,0,0},{{.5f,.5f,.5f},~0u,1,0},{{-.5f,-.5f,.5f},~0u,0,1},{{.5f,-.5f,.5f},~0u,1,1}};
    for(int s=0;s<2;s++) for(int p=0;p<2;p++) for(int b=0;b<2;b++) {
        IDirect3DSurface9 *rt,*copy; D3DLOCKED_RECT l;
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0xff102030,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        RS(DESTBLEND,b?D3DBLEND_INVSRCALPHA:D3DBLEND_ONE);  /* raw game blend, then the one fire.h sets */
        OK(IDirect3DDevice9_SetTexture(d,0,(void*)sheet[s])); OK(IDirect3DDevice9_SetPixelShader(d,ps[p]));
        OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,quad,sizeof *quad));
        OK(IDirect3DDevice9_EndScene(d));
        OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
        OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,N,N,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
        OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy)); OK(IDirect3DSurface9_LockRect(copy,&l,NULL,D3DLOCK_READONLY));
        int changed=0; DWORD hash=2166136261u,mid=0;
        for(int y=0;y<N;y++) for(int x=0;x<N;x++) {
            DWORD c=((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]&0xffffff;
            changed+=c!=0x102030; hash=(hash^c)*16777619u; if(x==N/2 && y==N/2) mid=c;
        }
        OK(IDirect3DSurface9_UnlockRect(copy)); IDirect3DSurface9_Release(copy); IDirect3DSurface9_Release(rt);
        fprintf(out,"alpha=%d shader=%s blend=%s changed=%d center=%06lx image=%08lx\n",s,p?"FireQ":"FireP",b?"ONE/INVSRCALPHA":"ONE/ONE",changed,mid,hash);
    }
    fprintf(out,"PASS\n");
    return 0;
}
