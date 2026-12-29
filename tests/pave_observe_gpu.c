/* Real D3D9 state, synthetic buffer bindings. This tests the observation
   contract only. No drawing or buffer reads, especially for bad spans. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef IDirect3DDevice9 Dev;
static FILE *out;
static int frameNo,records;
static char line[1100];
#define REQUIRE(x) do { if(!(x)) { fprintf(out,"FAIL line=%d frame=%d\n",__LINE__,frameNo); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(FAILED(hr_)) { \
    fprintf(out,"FAIL line=%d frame=%d hr=%08lx\n",__LINE__,frameNo,(DWORD)hr_); exit(3); } } while(0)

static void Log(const char *fmt,...) {
    va_list ap;
    va_start(ap,fmt);
    int n=wvsprintfA(line,fmt,ap);
    va_end(ap);
    REQUIRE(n>0 && n<1024 && (size_t)n==strlen(line));
    REQUIRE(fwrite(line,1,(size_t)n,out)==(size_t)n && fputc('\n',out)!=EOF);
    records++;
}

/* Preserve the production restriction on calling the bounded copy macro
   for a zero-capacity query. The observer uses the COM method directly. */
#undef IDirect3DVertexShader9_GetFunction
#define IDirect3DVertexShader9_GetFunction(p,a,z) OBSERVER_MUST_USE_COM()
#include "rp_observe.h"

typedef struct {
    IDirect3DVertexShader9 *vs;
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DVertexBuffer9 *vb[2];
    IDirect3DIndexBuffer9 *ib;
    UINT off[2],stride[2],freq[2];
    BOOL deform;
    float uv[4],mix[12];
    ULONG refs[6];
} Snapshot;

/* The fixture retains ownership. Release the extra reference returned by
   each Get, and compare the resulting counts before/after observation.
   There are no concurrent submissions or changes of device state. */
static void snapshot(Dev *d,Snapshot *p) {
    memset(p,0,sizeof(*p));
    OK(IDirect3DDevice9_GetVertexShader(d,&p->vs));
    if(p->vs) p->refs[0]=IDirect3DVertexShader9_Release(p->vs);
    OK(IDirect3DDevice9_GetVertexDeclaration(d,&p->decl));
    REQUIRE(p->decl);
    p->refs[1]=IDirect3DVertexDeclaration9_Release(p->decl);
    for(int i=0;i<2;i++) {
        OK(IDirect3DDevice9_GetStreamSource(d,i,&p->vb[i],&p->off[i],&p->stride[i]));
        if(p->vb[i]) p->refs[2+i]=IDirect3DVertexBuffer9_Release(p->vb[i]);
        OK(IDirect3DDevice9_GetStreamSourceFreq(d,i,&p->freq[i]));
    }
    OK(IDirect3DDevice9_GetIndices(d,&p->ib));
    REQUIRE(p->ib);
    p->refs[4]=IDirect3DIndexBuffer9_Release(p->ib);
    OK(IDirect3DDevice9_GetVertexShaderConstantB(d,15,&p->deform,1));
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,100,p->uv,1));
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,128,p->mix,3));
    IDirect3DDevice9_AddRef(d);
    p->refs[5]=IDirect3DDevice9_Release(d);
}

static void probe(Dev *d,int family,UINT mi,UINT nv,UINT s,UINT faces,UINT fail) {
    Snapshot before,after;
    ++frameNo;
    snapshot(d,&before);
    rpObserve(d,family,0,mi,nv,s,faces);
    snapshot(d,&after);
    REQUIRE(!memcmp(&before,&after,sizeof(before)));
    REQUIRE(records==frameNo && !strncmp(line,"PAVEMESH family=",16) && strstr(line,"\nPAVEBUF family="));
    const char *tag=strstr(line," fail=");
    REQUIRE(tag);
    char *end=NULL;
    unsigned long flags=strtoul(tag+6,&end,16);
    REQUIRE(end!=tag+6 && *end==' ' && flags==fail);
}

static IDirect3DVertexShader9 *source(Dev *d) {
    DWORD code[458],hash=2166136261u;
    FILE *f=fopen("eccbb5a1.vs","rb");
    REQUIRE(f && fread(code,1,sizeof(code),f)==sizeof(code) && fgetc(f)==EOF && !ferror(f));
    REQUIRE(!fclose(f));
    for(UINT i=0;i<sizeof(code);i++) hash=(hash^((BYTE *)code)[i])*16777619u;
    REQUIRE(hash==0xeccbb5a1u && code[0]==0xfffe0300u && code[457]==0xffffu);
    IDirect3DVertexShader9 *vs=NULL;
    OK(IDirect3DDevice9_CreateVertexShader(d,code,&vs));
    return vs;
}

int main(void) {
    out=fopen("pave-observe.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    HWND h=CreateWindowExA(0,"STATIC","Paving metadata",WS_POPUP,0,0,32,32,
                           NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=pp.BackBufferHeight=32;
    pp.BackBufferFormat=D3DFMT_UNKNOWN;
    pp.hDeviceWindow=h;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.Windowed=TRUE;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    Dev *d=NULL;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    IDirect3DVertexShader9 *vs=source(d);
    D3DVERTEXELEMENT9 el[]={
        {0,0, D3DDECLTYPE_SHORT4,  0,D3DDECLUSAGE_POSITION,0},
        {0,8, D3DDECLTYPE_UBYTE4,  0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,  0,D3DDECLUSAGE_TANGENT,0},
        {0,16,D3DDECLTYPE_SHORT2N, 0,D3DDECLUSAGE_TEXCOORD,0},
        {0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
        {1,0, D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()};
    IDirect3DVertexDeclaration9 *split=NULL,*packed=NULL,*incomplete=NULL;
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&split));
    el[4].Type=el[5].Type=D3DDECLTYPE_UBYTE4N;
    el[5].Stream=0;
    el[5].Offset=24;
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&packed));
    el[4]=(D3DVERTEXELEMENT9){1,0,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4};
    el[5]=el[6];
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&incomplete));

    IDirect3DVertexBuffer9 *a=NULL,*b=NULL,*one=NULL,*wo=NULL;
    IDirect3DIndexBuffer9 *i16=NULL,*i32=NULL;
    OK(IDirect3DDevice9_CreateVertexBuffer(d,96,0,0,D3DPOOL_MANAGED,&a,NULL));
    OK(IDirect3DDevice9_CreateVertexBuffer(d,16,0,0,D3DPOOL_MANAGED,&b,NULL));
    OK(IDirect3DDevice9_CreateVertexBuffer(d,112,0,0,D3DPOOL_MANAGED,&one,NULL));
    OK(IDirect3DDevice9_CreateVertexBuffer(d,96,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&wo,NULL));
    OK(IDirect3DDevice9_CreateIndexBuffer(d,12,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&i16,NULL));
    OK(IDirect3DDevice9_CreateIndexBuffer(d,24,0,D3DFMT_INDEX32,D3DPOOL_MANAGED,&i32,NULL));
    float uv[4]={1.25f,-.5f,3,7},mix[12]={2,.75f,1,2,3.125f,4,5,6,-.125f,8,9,10};
    BOOL off=FALSE,on=TRUE;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,uv,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,mix,3));
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    OK(IDirect3DDevice9_SetIndices(d,i16));
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,split));
    OK(IDirect3DDevice9_SetStreamSource(d,0,a,0,24));
    OK(IDirect3DDevice9_SetStreamSource(d,1,b,0,4));
    probe(d,1,0,4,0,2,0);
    OK(IDirect3DDevice9_SetVertexDeclaration(d,packed));
    OK(IDirect3DDevice9_SetStreamSource(d,0,one,0,28));
    OK(IDirect3DDevice9_SetStreamSource(d,1,NULL,0,0));
    probe(d,2,0,4,0,2,0);
    OK(IDirect3DDevice9_SetVertexDeclaration(d,split));
    OK(IDirect3DDevice9_SetStreamSource(d,0,a,0,24));
    OK(IDirect3DDevice9_SetStreamSource(d,1,b,0,4));
    probe(d,3,1,3,3,1,0);
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&on,1));
    probe(d,1,0,4,0,2,2);
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    OK(IDirect3DDevice9_SetVertexShader(d,NULL));
    probe(d,1,0,4,0,2,1);
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,incomplete));
    probe(d,1,0,4,0,2,4);
    OK(IDirect3DDevice9_SetVertexDeclaration(d,split));
    probe(d,1,0,5,0,2,0x30);
    probe(d,1,0,4,~0u,2,0x40);
    OK(IDirect3DDevice9_SetIndices(d,i32));
    probe(d,1,0,4,0,2,0x40);
    OK(IDirect3DDevice9_SetIndices(d,i16));
    OK(IDirect3DDevice9_SetStreamSource(d,0,wo,0,24));
    probe(d,1,0,4,0,2,0x10);
    OK(IDirect3DDevice9_SetStreamSource(d,0,a,0,24));
    uv[0]=64; mix[8]=8;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,uv,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,mix,3));
    probe(d,1,0,4,0,2,0x180);
    uv[0]=1.25f; mix[8]=-.125f;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,uv,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,mix,3));
    probe(d,1,0,4,0,2,0);
    REQUIRE(records==12);
    OK(IDirect3DDevice9_SetVertexShader(d,NULL));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,NULL));
    OK(IDirect3DDevice9_SetStreamSource(d,0,NULL,0,0));
    OK(IDirect3DDevice9_SetStreamSource(d,1,NULL,0,0));
    OK(IDirect3DDevice9_SetIndices(d,NULL));
    IDirect3DVertexShader9_Release(vs);
    IDirect3DVertexDeclaration9_Release(split);
    IDirect3DVertexDeclaration9_Release(packed);
    IDirect3DVertexDeclaration9_Release(incomplete);
    IDirect3DVertexBuffer9_Release(a);
    IDirect3DVertexBuffer9_Release(b);
    IDirect3DVertexBuffer9_Release(one);
    IDirect3DVertexBuffer9_Release(wo);
    IDirect3DIndexBuffer9_Release(i16);
    IDirect3DIndexBuffer9_Release(i32);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    DestroyWindow(h);
    REQUIRE(fputs("PASS\n",out)>=0);
    return fclose(out)!=0;
}
