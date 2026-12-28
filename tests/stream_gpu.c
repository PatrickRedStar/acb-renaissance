/* Standalone x86 D3D9 probe. No DLL exports except Direct3DCreate9.
   The test program never opens HD01 files or creates replacement textures. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=320,H=240,MAX_FRAMES=240 };
typedef struct {
    DWORD key;
    D3DFORMAT fmt;
    UINT edge,large;
    DWORD fill,rgb[4];
} Probe;
/* Source compressed endpoints use 565. All destination colors use RGB8. */
static const Probe tests[]={
    {0x7300a001,D3DFMT_DXT1,128,512,0xf800,{0x0000ff,0xffff00,0x00ffff,0xff00ff}},
    {0x7300a002,D3DFMT_DXT5,64,512,0xf81f,{0xffff00,0x00ffff,0xff0000,0x00ff00}},
    {0x7300a003,D3DFMT_A8R8G8B8,64,256,0xff134975,{0x146db3,0x742a61,0x9a3142,0x18b562}},
    {0,D3DFMT_A8R8G8B8,64,0,0xff7c2053,{0}}
};
/* Deliberately submit two different contents of a single object before
   Present can drain the first ticket. Never bind a stale replacement. */
static const Probe burst[]={
    {0x7300b001,D3DFMT_A8R8G8B8,64,128,0xff950102,{0xb23224,0xb23224,0xb23224,0xb23224}},
    {0x7300b002,D3DFMT_A8R8G8B8,64,128,0xff029503,{0x33bb51,0x33bb51,0x33bb51,0x33bb51}},
    {0x7300b003,D3DFMT_A8R8G8B8,64,128,0xff030495,{0x4455cc,0x4455cc,0x4455cc,0x4455cc}},
    {0x7300b004,D3DFMT_A8R8G8B8,64,128,0xff130405,{0}},
    {0x7300b005,D3DFMT_A8R8G8B8,64,128,0xff140406,{0}},
    {0x7300b006,D3DFMT_A8R8G8B8,64,128,0xff150407,{0x3399cc,0x3399cc,0x3399cc,0x3399cc}},
};
static FILE *out;
static IDirect3DDevice9 *d;
static IDirect3DSurface9 *copy;
static unsigned sent,request[3],uploaded[3];
#define CHECK(c) do { if(!(c)) { fprintf(out,"FAIL sent=%u line=%d %s\n",sent,__LINE__,#c); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(hr_!=D3D_OK) { \
    fprintf(out,"FAIL sent=%u line=%d hr=%08lx %s\n",sent,__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)
_Static_assert(sizeof(void*)==4 && sizeof(DWORD)==4,"Use x86");

static void local_module(const WCHAR *name) {
    WCHAR path[MAX_PATH],actual[MAX_PATH];
    HMODULE mod=GetModuleHandleW(name);
    CHECK(mod!=NULL);
    DWORD n=GetFullPathNameW(name,MAX_PATH,path,NULL);
    CHECK(n>0 && n<MAX_PATH);
    n=GetModuleFileNameW(mod,actual,MAX_PATH);
    CHECK(n>0 && n<MAX_PATH && lstrcmpiW(path,actual)==0);
}
static void present(void) {
    MSG msg;
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) {
        CHECK(msg.message!=WM_QUIT);
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    CHECK(sent<MAX_FRAMES);
    OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL));
    if(++sent==30) local_module(L"gfx_roma01.dll");
}
static void fill(IDirect3DTexture9 *t,const Probe *p) {
    D3DLOCKED_RECT r;
    OK(IDirect3DTexture9_LockRect(t,0,&r,NULL,0));
    CHECK(r.pBits && r.Pitch==256); /* TexUnlock computes CRC over contiguous mip 0. */
    int argb=p->fmt==D3DFMT_A8R8G8B8;
    UINT units=argb?p->edge:p->edge/4;
    DWORD block[4]={0};
    if(p->fmt==D3DFMT_DXT5) { block[0]=255; block[2]=p->fill; }
    else block[0]=p->fill;
    unsigned bytes=256/units;
    for(unsigned j=0;j<units*units;j++)
        memcpy((BYTE*)r.pBits+j*bytes,block,bytes);
    OK(IDirect3DTexture9_UnlockRect(t,0));
}
static IDirect3DTexture9 *source(const Probe *p) {
    IDirect3DTexture9 *t=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,p->edge,p->edge,1,0,p->fmt,D3DPOOL_MANAGED,&t,NULL));
    fill(t,p);
    return t;
}
static unsigned levels(UINT side) {
    unsigned n=0;
    while(side) { n++; side>>=1; }
    return n;
}
static DWORD file_bytes(const Probe *p) {
    DWORD size=20;
    for(UINT w=p->large;w;w>>=1) {
        UINT blocks=(w+3)/4;
        size+=p->fmt==D3DFMT_A8R8G8B8?w*w*4:blocks*blocks*(p->fmt==D3DFMT_DXT1?8:16);
    }
    return size;
}
static DWORD original(const Probe *p) {
    if(p->fmt==D3DFMT_DXT1) return 0xff0000;
    if(p->fmt==D3DFMT_DXT5) {
        /* Our synthetic endpoints use fully saturated RGB565 channels. */
        return (p->fill&0xf800?0xff0000:0)|(p->fill&0x07e0?0xff00:0)|(p->fill&31?255:0);
    }
    return p->fill&0xffffff;
}
static void pixels(const Probe *p,int hd) {
    IDirect3DSurface9 *rt=NULL;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    IDirect3DSurface9_Release(rt);
    D3DLOCKED_RECT r;
    OK(IDirect3DSurface9_LockRect(copy,&r,NULL,D3DLOCK_READONLY));
    CHECK(r.pBits && r.Pitch>=4*W);
    for(int y=0;y<H;y++) {
        const DWORD *row=(DWORD*)((BYTE*)r.pBits+y*r.Pitch);
        for(int x=0;x<W;x++) {
            DWORD want=hd?p->rgb[2*(y>=H/2)+(x>=W/2)]:original(p);
            if((row[x]&0xffffff)!=want) {
                fprintf(out,"FAIL sent=%u key=%08lx HD=%d at=%d,%d expected=%06lx got=%08lx\n",
                        sent,p->key,hd,x,y,want,row[x]);
                exit(4);
            }
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
}
static void draw_quad(const Probe *p,int hd,int explicit_lod) {
    typedef struct { float x,y,z,rhw,u,v; } V;
    static const V quad[]={{-.5f,-.5f,.5f,1,0,0},{W-.5f,-.5f,.5f,1,1,0},
                           {-.5f,H-.5f,.5f,1,0,1},{W-.5f,H-.5f,.5f,1,1,1}};
    OK(IDirect3DDevice9_SetFVF(d,D3DFVF_XYZRHW|D3DFVF_TEX1));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_LIGHTING,FALSE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MINFILTER,D3DTEXF_POINT));
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MAGFILTER,D3DTEXF_POINT));
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPFILTER,explicit_lod?D3DTEXF_POINT:D3DTEXF_NONE));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_COLORARG1,D3DTA_TEXTURE));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1));
    OK(IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0xff10232au,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,quad,sizeof(V)));
    OK(IDirect3DDevice9_EndScene(d));
    pixels(p,hd);
}

/* Bind the original object every time. GetTexture must return the actual
   resource selected by the proxy. Its size, mip count and pixels must agree. */
static int show(IDirect3DTexture9 *t,const Probe *p) {
    IDirect3DBaseTexture9 *b=NULL;
    OK(IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)t));
    OK(IDirect3DDevice9_GetTexture(d,0,&b));
    CHECK(b && IDirect3DBaseTexture9_GetType(b)==D3DRTYPE_TEXTURE);
    int hd=b!=(IDirect3DBaseTexture9*)t;
    D3DSURFACE_DESC desc;
    OK(IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9*)b,0,&desc));
    UINT side=hd?p->large:p->edge;
    CHECK(side && desc.Width==side && desc.Height==side && desc.Format==p->fmt);
    CHECK(IDirect3DBaseTexture9_GetLevelCount(b)==(hd?levels(side):1u));
    CHECK(desc.Pool==(hd?D3DPOOL_DEFAULT:D3DPOOL_MANAGED));
    IDirect3DBaseTexture9_Release(b);
    OK(IDirect3DTexture9_GetLevelDesc(t,0,&desc));
    CHECK(desc.Width==p->edge && desc.Height==p->edge && desc.Pool==D3DPOOL_MANAGED);
    draw_quad(p,hd,0);
    OK(IDirect3DDevice9_SetTexture(d,0,NULL));
    return hd;
}
static void verify_trace(void) {
    DWORD bytes=(1024+(sent+1)*64)*4;
    HANDLE f=CreateFileW(L"acbw.bin",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                         NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(f!=INVALID_HANDLE_VALUE);
    HANDLE mapping=CreateFileMappingW(f,NULL,PAGE_READONLY,0,0,NULL);
    CHECK(mapping!=NULL);
    const DWORD *h=(const DWORD*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,bytes);
    CHECK(h && h[0]==0x39574241u && h[1]==1 && h[3] && h[11]==GetCurrentProcessId() && h[4]==sent);
    unsigned next=0;
    for(unsigned frame=1;frame<=sent;frame++) {
        const DWORD *r=h+1024+64*frame;
        CHECK(r[0]==frame && r[63]==frame && r[27]==D3D_OK);
        if(frame>30) CHECK(!memcmp(r+40,"gfx_roma01.dll",sizeof("gfx_roma01.dll")));
        if(!r[18]) continue;
        CHECK(next<3 && uploaded[next]==frame && request[next]<=frame);
        CHECK(r[62]==tests[next].key && r[18]==file_bytes(tests+next));
        fprintf(out,"STREAM key=%08lx request=%u upload=%u visible=%u bytes=%lu ticks=%lu\n",
                r[62],request[next],frame,frame+1,r[18],r[5]);
        next++;
    }
    CHECK(next==3);
    CHECK(UnmapViewOfFile(h)); CHECK(CloseHandle(mapping)); CHECK(CloseHandle(f));
}
static void read_only(IDirect3DTexture9 *t,const Probe *p) {
    D3DLOCKED_RECT r;
    OK(IDirect3DTexture9_LockRect(t,0,&r,NULL,D3DLOCK_READONLY));
    CHECK(r.pBits && *(DWORD *)r.pBits==p->fill);
    OK(IDirect3DTexture9_UnlockRect(t,0));
}
static void partial(IDirect3DTexture9 *t,const Probe *p) {
    D3DLOCKED_RECT r;
    RECT rect={0,0,1,1};
    OK(IDirect3DTexture9_LockRect(t,0,&r,&rect,0));
    CHECK(r.pBits);
    *(DWORD*)r.pBits=p->fill;
    OK(IDirect3DTexture9_UnlockRect(t,0));
}
static void rewrite(void) {
    IDirect3DTexture9 *same=source(burst);
    fill(same,burst+1);
    IDirect3DTexture9 *patch=source(burst+2);
    partial(patch,burst+2);
    IDirect3DTexture9 *freed=source(burst+3);
    IDirect3DTexture9 *bad=source(burst+4);
    IDirect3DTexture9 *keep=source(burst+5);
    CHECK(IDirect3DTexture9_Release(freed)==0);
    read_only(keep,burst+5);
    CHECK(!show(same,burst+1));
    Sleep(30); /* exercise the three-entry ready limit, outside measured uploads */
    int a=0,b=0;
    for(int i=0;i<8 || !a || !b;i++) {
        present();
        a=show(same,burst+1);
        CHECK(!show(patch,burst+2));
        CHECK(!show(bad,burst+4));
        b=show(keep,burst+5);
    }
    read_only(same,burst+1);
    CHECK(show(same,burst+1));
    partial(same,burst+1);
    CHECK(!show(same,burst+1));
    fill(bad,burst+1);
    CHECK(show(bad,burst+1)); /* valid rewrite after a rejected HD file, cache hit */
    present();
    IDirect3DTexture9_Release(same);
    IDirect3DTexture9_Release(patch);
    IDirect3DTexture9_Release(bad);
    IDirect3DTexture9_Release(keep);
}
/* Queue each pair together, then give the worker a head start BEFORE
   the measured interval. The analyzer verifies both were ready at drain.
   Never wait for IO inside either of the two measured intervals. */
static void bulk(void) {
    static const DWORD colors[]={0x07e0,0x001f,0xf800,0x07ff,0xffff,0xffe0};
    for(unsigned k=0;k<6;k+=2) {
        Probe p[2];
        IDirect3DTexture9 *tex[2];
        for(unsigned j=0;j<2;j++) {
            p[j]=(Probe){0x7300c001+k+j,D3DFMT_DXT5,64,(j && k!=2)?4096:2048,
                        colors[k+j],{0x0000ff,0xffff00,0x00ffff,0xff00ff}};
            tex[j]=source(p+j);
            CHECK(!show(tex[j],p+j));
        }
        Sleep(120);
        present();
        present();
        present();
        for(unsigned j=0;j<2;j++) {
            CHECK(show(tex[j],p+j));
            IDirect3DTexture9_Release(tex[j]);
        }
        for(int i=0;i<5;i++) present();
    }
}
/* ps_3_0. Preserve interpolated UV and take an explicit LOD from c0.w.
   MAXMIPLEVEL alone does not force the highest-resolution levels when
   minifying a 4096-square resource into this small render target. */
static const DWORD series_ps[]={
    0xffff0300,
    0x0200001f,0x80000005,0x90030000,  /* dcl_texcoord0 v0.xy */
    0x0200001f,0x90000000,0xa00f0800,  /* dcl_2d s0 */
    0x02000001,0x800f0000,0xa0e40000,  /* mov r0,c0 */
    0x02000001,0x80030000,0x90e40000,  /* mov r0.xy,v0 */
    0x0300005f,0x800f0001,0x80e40000,0xa0e40800, /* texldl r1,r0,s0 */
    0x02000001,0x800f0800,0x80e40001,0x0000ffff
};

static unsigned series_read(IDirect3DTexture9 *src,unsigned id,UINT w,UINT h) {
    IDirect3DBaseTexture9 *b=NULL;
    OK(IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)src));
    OK(IDirect3DDevice9_GetTexture(d,0,&b));
    CHECK(b && b!=(IDirect3DBaseTexture9*)src && IDirect3DBaseTexture9_GetType(b)==D3DRTYPE_TEXTURE);
    unsigned count=levels(w>h?w:h);
    CHECK(IDirect3DBaseTexture9_GetLevelCount(b)==count);
    Probe expected={.key=0x7300d001u+id};
    for(unsigned m=0;m<count;m++) {
        D3DSURFACE_DESC desc;
        OK(IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9*)b,m,&desc));
        CHECK(desc.Width==w && desc.Height==h && desc.Format==D3DFMT_DXT5 && desc.Pool==D3DPOOL_DEFAULT);
        /* RGB565 endpoints chosen so bit replication and round-to-nearest
           agree. A dimension no wider than one BC3 block has only one region. */
        static const DWORD rb[]={0,41,74,115,148,189,222,255};
        static const DWORD green[]={0,28,85,113,170,182,190,255};
        for(unsigned q=0;q<4;q++) {
            DWORD r=rb[(id%6)^((w>4 && (q&1))?4:0)];
            DWORD g=green[(id/6+4*(m/7))^((h>4 && (q&2))?4:0)];
            expected.rgb[q]=(r<<16)|(g<<8)|rb[m%7];
        }
        const float lod[4]={0,0,0,(float)m};
        OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,lod,1));
        draw_quad(&expected,1,1);
        if(w>1) w>>=1;
        if(h>1) h>>=1;
    }
    OK(IDirect3DDevice9_SetTexture(d,0,NULL));
    IDirect3DBaseTexture9_Release(b);
    return count;
}

/* Six distinct source and destination objects for each layout. Keep
   them alive until the last transfer, then resample the earlier objects
   to detect a reused destination or a corrupted staging allocation. */
/* Address space of this x86 process, never addresses or allocation contents.
   Probe only outside the two affected Present intervals. These samples
   cannot show a staging allocation released inside one Present call. */
static void virtual_memory(FILE *log,unsigned group,unsigned pair,unsigned phase) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    MEMORY_BASIC_INFORMATION q;
    unsigned long long at=(ULONG_PTR)si.lpMinimumApplicationAddress;
    unsigned long long end=(unsigned long long)(ULONG_PTR)si.lpMaximumApplicationAddress+1;
    unsigned long long committed=0,reserved=0,available=0,largest=0;
    CHECK(si.dwPageSize && at<end);
    while(at<end) {
        CHECK(VirtualQuery((LPCVOID)(ULONG_PTR)at,&q,sizeof(q))==sizeof(q));
        unsigned long long base=(ULONG_PTR)q.BaseAddress, next=base+q.RegionSize;
        CHECK(base<=at && next>at);
        if(next>end) next=end;
        unsigned long long n=next-at;
        if(q.State==MEM_FREE) {
            available+=n;
            if(n>largest) largest=n;
        } else if(q.State==MEM_COMMIT) committed+=n;
        else { CHECK(q.State==MEM_RESERVE); reserved+=n; }
        at=next;
    }
    CHECK(committed+reserved+available==end-(ULONG_PTR)si.lpMinimumApplicationAddress);
    CHECK(fprintf(log,"%u %u %u %lu %llu %llu %llu %llu\n",group,pair,phase,
                  si.dwPageSize,committed,reserved,available,largest)>0);
}

static void series(void) {
    FILE *vm=fopen("x86-space.txt","wb");
    CHECK(vm);
    static const UINT sizes[][2]={{2048,2048},{2048,4096},{4096,2048},{4096,4096}};
    IDirect3DPixelShader9 *shader=NULL;
    OK(IDirect3DDevice9_CreatePixelShader(d,series_ps,&shader));
    for(unsigned group=0;group<4;group++) {
        IDirect3DTexture9 *tex[6];
        unsigned first[3];
        for(unsigned pair=0;pair<3;pair++) {
            virtual_memory(vm,group,pair,0);
            for(unsigned j=0;j<2;j++) {
                unsigned k=2*pair+j,id=6*group+k;
                Probe p={0x7300d001u+id,D3DFMT_DXT5,64,0,0x4001u+id,{0}};
                tex[k]=source(&p);
                IDirect3DBaseTexture9 *b=NULL;
                OK(IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)tex[k]));
                OK(IDirect3DDevice9_GetTexture(d,0,&b));
                CHECK(b==(IDirect3DBaseTexture9*)tex[k]);
                IDirect3DBaseTexture9_Release(b);
                OK(IDirect3DDevice9_SetTexture(d,0,NULL));
            }
            Sleep(180); /* Both reads must be complete before the first drain. */
            virtual_memory(vm,group,pair,1);
            first[pair]=sent+1;
            present();
            present();
            present(); /* Close the second affected interval before readback. */
            virtual_memory(vm,group,pair,2);
        }
        OK(IDirect3DDevice9_SetPixelShader(d,shader));
        for(unsigned k=0;k<6;k++) {
            unsigned id=6*group+k,w=sizes[group][0],h=sizes[group][1];
            unsigned mips=series_read(tex[k],id,w,h);
            fprintf(out,"SERIES key=%08x first=%u width=%u height=%u mips=%u\n",
                    0x7300d001u+id,first[k/2],w,h,mips);
        }
        OK(IDirect3DDevice9_SetPixelShader(d,NULL));
        for(unsigned k=0;k<6;k++) IDirect3DTexture9_Release(tex[k]);
        for(unsigned i=0;i<8;i++) present();
    }
    IDirect3DPixelShader9_Release(shader);
    CHECK(fclose(vm)==0);
}
int main(void) {
    out=fopen("stream-test.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    local_module(L"d3d9.dll");
    HWND window=CreateWindowExW(0,L"STATIC",L"HD stream",WS_POPUP|WS_VISIBLE,
                                0,0,W,H,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(window!=NULL);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(api!=NULL);
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE; pp.hDeviceWindow=window; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=W; pp.BackBufferHeight=H; pp.BackBufferCount=1;
    pp.BackBufferFormat=D3DFMT_A8R8G8B8;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                               D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,
                                                   D3DPOOL_SYSTEMMEM,&copy,NULL));
    IDirect3DTexture9 *miss=source(tests+3);
    while(sent<28) { CHECK(!show(miss,tests+3)); present(); }
    for(unsigned i=0;i<3;i++) {
        request[i]=sent+1;
        IDirect3DTexture9 *t=source(tests+i);
        CHECK(!show(t,tests+i)); /* A worker read is not a GPU upload. */
        present();
        while(!show(t,tests+i)) { Sleep(1); present(); }
        CHECK(sent>30);
        uploaded[i]=sent;
        present();
        CHECK(show(t,tests+i)); present();
        IDirect3DTexture9_Release(t);
    }
    CHECK(!show(miss,tests+3)); present();
    IDirect3DTexture9_Release(miss);
    IDirect3DTexture9 *cached=source(tests);
    CHECK(show(cached,tests)); /* cache hit before any further Present */
    present();
    IDirect3DTexture9_Release(cached);
    verify_trace();
    rewrite();
    if(GetFileAttributesW(L"stream-bulk")!=INVALID_FILE_ATTRIBUTES) bulk();
    if(GetFileAttributesW(L"stream-series")!=INVALID_FILE_ATTRIBUTES) series();
    IDirect3DSurface9_Release(copy);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    CHECK(DestroyWindow(window));
    fprintf(out,"PASS frames=%u sequential=3 burst=6 miss=1 cache=2\n",sent);
    return fclose(out)!=0;
}
