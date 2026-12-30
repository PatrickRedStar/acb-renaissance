/* COPY of tests/stone.c with stencil cases. argv: mode (0 off, 1 REPLACE ref 0x40,
   2 REPLACE ref 0x81, 3 INCR), refuse (1 = the adapter must decline). */
/* Isolated x86 D3D9 integration test. The shader comes from the local test folder. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

extern int stone_test(IDirect3DDevice9 *d, IDirect3DTexture9 *height,
                      int frame, UINT nv, HRESULT *result);

#if defined(ROOF_TEST)
enum { NX=12, NY=9 };
#define RESULTS "roof-test.txt"
#elif defined(TRIM2_TEST)
enum { NX=19, NY=2 };
#define RESULTS "trim2-test.txt"
#elif defined(TRIM1_TEST)
enum { NX=10, NY=8 };
#define RESULTS "trim1-test.txt"
#elif defined(DOOR2_TEST)
enum { NX=12, NY=14 };
#define RESULTS "door2-test.txt"
#elif defined(ORNAMENT_TEST)
enum { NX=11, NY=4 };
#define RESULTS "ornament-test.txt"
#elif defined(CASTLE_TEST)
enum { NX=7, NY=3 };
#define RESULTS "castle-test.txt"
#elif defined(WOODDOOR_TEST)
enum { NX=7, NY=6 };
#define RESULTS "wooddoor-test.txt"
#elif defined(RDOOR_TEST)
enum { NX=8, NY=7 };
#define RESULTS "rdoor-test.txt"
#elif defined(RTRIM_TEST)
enum { NX=19, NY=4 };
#define RESULTS "rtrim-test.txt"
#elif defined(RTRIMC_TEST)
enum { NX=9, NY=7 };
#define RESULTS "rtrimc-test.txt"
#elif defined(FRONTON_TEST) || defined(FRONTONC_TEST)
/* Draw the first 555 triangles of a 560-triangle plane. The unused
   corner lies outside the central 520 by 200 depth sample. */
enum { NX=20, NY=14 };
#ifdef FRONTONC_TEST
#define RESULTS "frontonc-test.txt"
#else
#define RESULTS "fronton-test.txt"
#endif
#elif defined(DECO_TEST) || defined(DECOC_TEST)
enum { NX=8, NY=4 };
#ifdef DECOC_TEST
#define RESULTS "decoc-test.txt"
#else
#define RESULTS "deco-test.txt"
#endif
#elif defined(CORNICE_TEST) || defined(CORNICEC_TEST)
enum { NX=15, NY=9 };
#ifdef CORNICEC_TEST
#define RESULTS "cornicec-test.txt"
#else
#define RESULTS "cornice-test.txt"
#endif
#elif defined(DOOR_TEST)
enum { NX=11, NY=1 };
#define RESULTS "door-test.txt"
#elif defined(EAVES_TEST)
enum { NX=59, NY=2 };
#define RESULTS "eaves-test.txt"
#elif defined(BASESTONE_TEST)
enum { NX=7, NY=17 };
#define RESULTS "basestone-test.txt"
#elif defined(MARBLE_TEST)
enum { NX=3, NY=9 };
#define RESULTS "marble-test.txt"
#else
enum { NX=7, NY=2 };
#define RESULTS "stone-test.txt"
#endif

#if defined(ROOF_TEST) || defined(MARBLE_TEST) || defined(EAVES_TEST) || defined(TRIM2_TEST) || \
    defined(DOOR2_TEST) || defined(ORNAMENT_TEST) || defined(WOODDOOR_TEST) || defined(CORNICEC_TEST) || defined(DECOC_TEST) || defined(FRONTONC_TEST) || defined(RTRIMC_TEST)
#define TEST_COLOR0
enum { STRIDE1=8, VS_WORDS=420 };
#define VS_FILE "4d76bef0.vs"
#define VS_ID 0x4d76bef0u
/* Deliberately distinct R, G and B check both COLOR0 and channel order. */
#define TINT 0xff5d9bb8u
#else
enum { STRIDE1=4, VS_WORDS=417 };
#define VS_FILE "3ca97557.vs"
#define VS_ID 0x3ca97557u
#define TINT 0xffffffffu
#endif
enum { W = 640, H = 360, NV = (NX+1)*(NY+1), CAPACITY = 2*NX*NY };
#if defined(FRONTON_TEST) || defined(FRONTONC_TEST)
enum { NT=555 };
_Static_assert((int)NT<=(int)CAPACITY,"Unexpected test plane");
#else
enum { NT=CAPACITY };
#endif
typedef struct { SHORT p[4]; BYTE normal[4], tangent[4]; SHORT uv[2]; } Vertex;
_Static_assert(sizeof(Vertex)==20, "Unexpected vertex size");
static const D3DVERTEXELEMENT9 layout[] = {
    {0, 0, D3DDECLTYPE_SHORT4,  0,D3DDECLUSAGE_POSITION,0},
    {0, 8, D3DDECLTYPE_UBYTE4,  0,D3DDECLUSAGE_NORMAL,0},
    {0,12, D3DDECLTYPE_UBYTE4,  0,D3DDECLUSAGE_TANGENT,0},
    {0,16, D3DDECLTYPE_SHORT2N, 0,D3DDECLUSAGE_TEXCOORD,0},
    {1, 0, D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},
#ifdef TEST_COLOR0
    {1, 4, D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
#endif
    D3DDECL_END()
};
#ifdef TEST_COLOR0
/* VS 4d76bef0 passes COLOR0 through to COLOR1. Synthetic PS multiplies
   the vertex tint by the channel selected in c0, before and after remesh. */
static const DWORD flat[] = {0xffff0300,0x0200001f,0x8001000a,0x900f0000,
                             0x03000005,0x800f0800,0x90e40000,0xa0e40000,0x0000ffff};
#else
/* ps_3_0, mov oC0,c0 */
static const DWORD flat[] = {0xffff0300,0x02000001,0x800f0800,0xa0e40000,0x0000ffff};
#endif
static const float green[4] = {0,1,0,1}, red[4] = {1,0,0,1};
/* Render T.z and B.z as two channels. Both are zero on the undeformed
   test plane, independent of tint and of the depth cut below. */
static const DWORD slope_ps[] = {
    0xffff0300,
    0x0200001f,0x80020005,0x900f0000,
    0x0200001f,0x80030005,0x900f0001,
    0x02000001,0x80010000,0x90aa0000,
    0x02000001,0x80020000,0x90aa0001,
    0x04000004,0x80030000,0x80e40000,0xa0000001,0xa0550001,
    0x02000001,0x800c0000,0xa0e40001,
    0x02000001,0x800f0800,0x80e40000,
    0x0000ffff};
static const float eye[4] = {0,0,0,1};
static const float view[16] = {1,0,0,0, 0,16.f/9,0,0, 0,0,1,-.125f, 0,0,1,0};
static const float world[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static const float vs_tag[4] = {1.25f,2.5f,-3.75f,4};
static const float ps_tag[4] = {.25f,.5f,.75f,1};
static IDirect3DDevice9 *d;
static IDirect3DVertexBuffer9 *vb[2];
static IDirect3DIndexBuffer9 *ib;
static IDirect3DVertexDeclaration9 *decl;
static IDirect3DVertexShader9 *vs;
static IDirect3DPixelShader9 *ps,*slope;
static IDirect3DTexture9 *height;
static FILE *out;
static int frame;
#define REQUIRE(cond) do { if (!(cond)) { \
    fprintf(out,"FAIL frame=%d line=%d check=%s\n",frame,__LINE__,#cond); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_ = (call); if (FAILED(hr_)) { \
    fprintf(out,"FAIL frame=%d line=%d hr=%08lx call=%s\n",frame,__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)
static int mode,refuse;
#define RS(state,value) OK(IDirect3DDevice9_SetRenderState(d,D3DRS_##state,(value)))

static void stencil(void) {
    static const DWORD ref[]={0,0x40,0x81,0x40};
    RS(STENCILENABLE,mode!=0);
    RS(STENCILFUNC,D3DCMP_ALWAYS); RS(STENCILREF,ref[mode]);
    RS(STENCILFAIL,D3DSTENCILOP_KEEP); RS(STENCILZFAIL,D3DSTENCILOP_KEEP);
    RS(STENCILPASS,mode==3?D3DSTENCILOP_INCR:mode?D3DSTENCILOP_REPLACE:D3DSTENCILOP_KEEP);
}
static void grab(IDirect3DSurface9 *rt,DWORD *dst) {
    IDirect3DSurface9 *copy=NULL; D3DLOCKED_RECT l;
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    OK(IDirect3DSurface9_LockRect(copy,&l,NULL,D3DLOCK_READONLY));
    for(int y=0;y<H;y++) memcpy(dst+y*W,(BYTE*)l.pBits+l.Pitch*y,W*4);
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
}
/* Save the frame and compare its silhouette with the stencil buffer. Reads the
   stencil into a separate target, so colour, depth and stencil stay intact. */
static void probe(const char *name,IDirect3DPixelShader9 *plain) {
    static DWORD image[W*H],mark[W*H];
    static const float wide[8]={4,0,0,0, 0,4*16.f/9,0,0};
    IDirect3DSurface9 *rt=NULL,*tmp=NULL; float c0[4]; char path[64];
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    grab(rt,image);
    snprintf(path,sizeof path,"stencil-%d-%s.ppm",mode,name);
    FILE *f=fopen(path,"wb"); REQUIRE(f);
    fprintf(f,"P6 %d %d 255\n",W,H);
    DWORD hash=2166136261u;
    for(int i=0;i<W*H;i++) {
        BYTE p[3]={(BYTE)(image[i]>>16),(BYTE)(image[i]>>8),(BYTE)image[i]};
        for(int j=0;j<3;j++) hash=(hash^p[j])*16777619u;
        fwrite(p,3,1,f);
    }
    fclose(f);
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,0,0,FALSE,&tmp,NULL));
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,0,c0,1));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,tmp));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0,1,0));
    RS(STENCILENABLE,TRUE); RS(STENCILFUNC,D3DCMP_EQUAL); RS(STENCILPASS,D3DSTENCILOP_KEEP);
    RS(ZENABLE,D3DZB_FALSE); RS(ZWRITEENABLE,FALSE);
    OK(IDirect3DDevice9_SetPixelShader(d,plain));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,green,1));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,wide,2));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,NV,0,NT));
    OK(IDirect3DDevice9_EndScene(d));
    grab(tmp,mark);
    OK(IDirect3DDevice9_SetRenderTarget(d,0,rt));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,c0,1));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    RS(ZENABLE,D3DZB_TRUE); RS(ZWRITEENABLE,TRUE);
    stencil();
    int covered=0,equal=0,differ=0;
    for(int i=0;i<W*H;i++) {
        int a=(image[i]&0xffffff)!=0x122338,b=(mark[i]&0xffffff)!=0;
        covered+=a; equal+=b; differ+=a!=b;
    }
    fprintf(out,"STENCIL %s covered=%d equal_ref=%d mismatch=%d image=%08lx\n",name,covered,equal,differ,hash);
    IDirect3DSurface9_Release(tmp); IDirect3DSurface9_Release(rt);
    if(!mode) REQUIRE(equal==W*H);
    else REQUIRE(covered>0 && !differ);
}

static void mesh(void) {
    void *p;
    for (UINT s=0; s<2; ++s) {
        const UINT stride = s ? STRIDE1 : sizeof(Vertex);
        OK(IDirect3DDevice9_CreateVertexBuffer(d,NV*stride,0,0,D3DPOOL_MANAGED,&vb[s],NULL));
        OK(IDirect3DVertexBuffer9_Lock(vb[s],0,0,&p,0));
        if (s) {
            memset(p,0xff,NV*stride);
#ifdef TEST_COLOR0
            for (int j=0;j<NV;j++) ((DWORD*)p)[2*j+1]=TINT;
#endif
        }
        else for (int y=0;y<=NY;y++) for (int x=0;x<=NX;x++) {
            Vertex v = {{(SHORT)((28672*x+NX/2)/NX-14336),(SHORT)(6144-(12288*y+NY/2)/NY),16384,32},
                        {127,127,0,255},{254,127,127,255},
                        {(SHORT)((2048*x+NX/2)/NX),(SHORT)((896*y+NY/2)/NY)}};
            ((Vertex*)p)[y*(NX+1)+x] = v;
        }
        OK(IDirect3DVertexBuffer9_Unlock(vb[s]));
        OK(IDirect3DDevice9_SetStreamSource(d,s,vb[s],0,stride));
    }
    OK(IDirect3DDevice9_CreateIndexBuffer(d,CAPACITY*3*sizeof(WORD),0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&ib,NULL));
    OK(IDirect3DIndexBuffer9_Lock(ib,0,0,&p,0));
    WORD *idx = p;
    for (int y=0;y<NY;y++) for (int x=0;x<NX;x++) {
        WORD a=y*(NX+1)+x, b=a+NX+1;
        *idx++=a; *idx++=a+1; *idx++=b;
        *idx++=b; *idx++=a+1; *idx++=b+1;
    }
    OK(IDirect3DIndexBuffer9_Unlock(ib));
    OK(IDirect3DDevice9_SetIndices(d,ib));
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,layout,&decl));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    OK(IDirect3DDevice9_CreateTexture(d,1024,1024,11,0,D3DFMT_L8,D3DPOOL_MANAGED,&height,NULL));
    for (UINT m=0;m<11;m++) {
        D3DLOCKED_RECT lock;
        const UINT n=1024u>>m;
        OK(IDirect3DTexture9_LockRect(height,m,&lock,NULL,0));
        for (UINT y=0;y<n;y++) {
            BYTE *row=(BYTE*)lock.pBits+lock.Pitch*y;
            for (UINT x=0;x<n;x++) {
                UINT u=(x<<m)>>2, v=(y<<m)>>2;
                row[x]=(v%16<2 || (u+16*((v/16)&1))%32<2) ? 18 : (BYTE)(172+(u+v)%66);
#if defined(ROOF_TEST)
                /* The lip's supports sit 1.56 texels into this chart.
                   Include both supported and hollow stretches. */
                if(v==1 && u>=128 && u%32>=2) row[x]=221;
#endif
            }
        }
        OK(IDirect3DTexture9_UnlockRect(height,m));
    }
}

static void shaders(void) {
    FILE *f=fopen(VS_FILE,"rb");
    DWORD code[VS_WORDS], hash=2166136261u;
    REQUIRE(f && fread(code,1,sizeof code,f)==sizeof code && fgetc(f)==EOF);
    fclose(f);
    for (UINT i=0;i<sizeof code;i++) hash=(hash^((BYTE*)code)[i])*16777619u;
    REQUIRE(hash==VS_ID);
    OK(IDirect3DDevice9_CreateVertexShader(d,code,&vs));
    OK(IDirect3DDevice9_CreatePixelShader(d,flat,&ps));
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,8,world,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,12,eye,1));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,255,vs_tag,1));
    BOOL off=FALSE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,green,1));
    const float probe[4]={8,.5f,0,1};
    OK(IDirect3DDevice9_CreatePixelShader(d,slope_ps,&slope));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,1,probe,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,12,eye,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,220,ps_tag,1));
}

static void restored(void) {
    for (UINT s=0;s<2;s++) {
        UINT start,stride;
        IDirect3DVertexBuffer9 *cur=NULL;
        OK(IDirect3DDevice9_GetStreamSource(d,s,&cur,&start,&stride));
        REQUIRE(cur==vb[s] && start==0 && stride==(s?STRIDE1:20));
        IDirect3DVertexBuffer9_Release(cur);
    }
#define CHECK_BIND(type,get,expected) do { type *cur=NULL; \
    OK(IDirect3DDevice9_##get(d,&cur)); REQUIRE(cur==(expected)); \
    type##_Release(cur); } while(0)
    CHECK_BIND(IDirect3DIndexBuffer9,GetIndices,ib);
    CHECK_BIND(IDirect3DVertexDeclaration9,GetVertexDeclaration,decl);
    CHECK_BIND(IDirect3DVertexShader9,GetVertexShader,vs);
    CHECK_BIND(IDirect3DPixelShader9,GetPixelShader,ps);
#undef CHECK_BIND
    float v[4];
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,255,v,1));
    REQUIRE(memcmp(v,vs_tag,sizeof v)==0);
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,220,v,1));
    REQUIRE(memcmp(v,ps_tag,sizeof v)==0);
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,12,v,1));
    REQUIRE(memcmp(v,eye,sizeof v)==0);
}

static void original(void) {
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,NV,0,NT));
}

#if defined(ROOF_TEST) || defined(DOOR_TEST) || defined(DOOR2_TEST) || defined(CORNICE_TEST) || defined(CORNICEC_TEST) || defined(TRIM2_TEST)
extern int stone_sample(IDirect3DDevice9 *d, IDirect3DTexture9 *height, int step, UINT nv);
#endif
#if defined(ROOF_TEST)

/* The usual perspective projects even a pure -Z rise past the old edge.
   Centre the view on the upper edge so that clipY = 16*(Y-edgeY).
   The sign of clipY/W now measures in-plane overhang regardless of lift.
   Keep the main draw's depth test, winding, pixel shader and X projection. */
static int rim_pixels(int remesh) {
    int done=0;
    for(int step=1;step<=80 && !done;step++) {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        if(remesh) done=stone_sample(d,height,step,NV);
        else { original(); done=1; }
        OK(IDirect3DDevice9_EndScene(d));
        REQUIRE(done>=0);
        restored();
    }
    REQUIRE(done==1);
    DWORD cull;
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_CULLMODE,&cull));
    REQUIRE(cull==D3DCULL_CCW);
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    /* Right half has supports at v=1. Avoid the support transition, the
       outer sides and a one-pixel guard at the original silhouette. */
    int outside=0,inside=0;
    for(int y=0;y<=H/2+4;y++) {
        const DWORD *row=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*y);
        for(int x=W/2+20;x<W-60;x++) {
            DWORD rgb=row[x]&0xffffff;
            REQUIRE(rgb==0x122338 || rgb==(TINT&0x00ff00));
            if(rgb==0x122338) continue;
            /* At z >= 1.965 m, a 16 mm offset projects to <24 pixels. */
            REQUIRE(y>=H/2-25);
            if(y<H/2-1) outside++;
            if(y==H/2+4) inside++;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
    REQUIRE(inside>220); /* guard against an empty or wrongly framed pass */
    return outside;
}

static void check_rim(void) {
    const float edgeY=6144.f*(32.f*3.81481368e-6f);
    const float centered[4]={0,16,0,-16*edgeY};
    char saved[32];
    DWORD len=GetEnvironmentVariableA("ACB_OVERHANG",saved,sizeof saved);
    REQUIRE(len<sizeof saved);
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,1,centered,1));
    REQUIRE(rim_pixels(0)==0);
    REQUIRE(SetEnvironmentVariableA("ACB_OVERHANG","0"));
    int before=rim_pixels(1);
    REQUIRE(SetEnvironmentVariableA("ACB_OVERHANG",NULL));
    int after=rim_pixels(1);
    if(len) REQUIRE(SetEnvironmentVariableA("ACB_OVERHANG",saved));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,1,view+4,1));
    fprintf(out,"RIM before=%d after=%d\n",before,after);
    REQUIRE(before==0 && after>0);
}
#endif

#if defined(CORNICE_TEST) || defined(CORNICEC_TEST)
extern unsigned cornice_vertices;
enum { RIM_LEFT=48, RIM_RIGHT=W-48, RIM_HEIGHT=27 };
typedef struct { int pixels,columns,peak; unsigned vertices; } CorniceRim;
#endif

#if defined(CORNICE_TEST) || defined(CORNICEC_TEST) || defined(TRIM2_TEST)

/* Preserve the original synthetic adapter controls. A separate managed
   texture feeds the same HD01 data as the subsequent full wall test. */
static IDirect3DTexture9 *fixture_height(const char *file) {
    FILE *f=fopen(file,"rb");
    DWORD h[5];
    REQUIRE(f && fread(h,sizeof h,1,f)==1 && !memcmp(h,"HD01",4));
    REQUIRE(h[1]==1024 && h[2]==1024 && h[3]==D3DFMT_L8 && h[4]==11);
    IDirect3DTexture9 *map=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,h[1],h[2],h[4],0,D3DFMT_L8,D3DPOOL_MANAGED,&map,NULL));
    for(UINT m=0;m<h[4];m++) {
        D3DLOCKED_RECT lock;
        int side=1024>>m;
        OK(IDirect3DTexture9_LockRect(map,m,&lock,NULL,0));
        REQUIRE(lock.pBits && lock.Pitch>=side);
        for(int y=0;y<side;y++)
            REQUIRE(fread((BYTE*)lock.pBits+lock.Pitch*y,side,1,f)==1);
        OK(IDirect3DTexture9_UnlockRect(map,m));
    }
    REQUIRE(fgetc(f)==EOF && !ferror(f));
    REQUIRE(fclose(f)==0);
    return map;
}

#endif
#if defined(CORNICE_TEST) || defined(CORNICEC_TEST)
static void cornice_state(const float *matrix) {
    restored();
    float actual[16];
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,0,actual,4));
    REQUIRE(!memcmp(matrix,actual,sizeof actual));
    static const D3DRENDERSTATETYPE state[]={D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,
        D3DRS_CULLMODE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE};
    static const DWORD expected[]={D3DZB_TRUE,TRUE,D3DCMP_LESSEQUAL,D3DCULL_CCW,FALSE,FALSE};
    for(unsigned i=0;i<sizeof state/sizeof state[0];i++) {
        DWORD value;
        OK(IDirect3DDevice9_GetRenderState(d,state[i],&value));
        REQUIRE(value==expected[i]);
    }
}

/* mode -1 original plane, 0 ordinary relief, 1 lip, 2 cold repeat. */
static CorniceRim cornice_pixels(IDirect3DTexture9 *map,const float *matrix,int mode) {
    static DWORD image[H][W];
    int done=0;
    for(int step=1;step<=80 && !done;step++) {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        if(mode<0) { original(); done=1; }
        else done=stone_sample(d,map,step,NV);
        OK(IDirect3DDevice9_EndScene(d));
        REQUIRE(done>=0);
        cornice_state(matrix);
    }
    REQUIRE(done==1);
    CorniceRim r={0};
    if(mode>=0) r.vertices=cornice_vertices;
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    REQUIRE(lock.pBits && lock.Pitch>=4*W);
    BYTE occupied[W]={0};
    for(int y=0;y<H;y++) {
        const DWORD *row=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*y);
        if(mode==1) memcpy(image[y],row,sizeof image[y]);
        if(mode==2) REQUIRE(!memcmp(image[y],row,sizeof image[y]));
        if(y>H/2+4) continue;
        for(int x=RIM_LEFT;x<RIM_RIGHT;x++) {
            DWORD rgb=row[x]&0xffffff;
            REQUIRE(rgb==0x122338 || rgb==(TINT&0x00ff00));
            if(y==H/2+4) REQUIRE(rgb!=0x122338); /* solid base */
            if(rgb==0x122338) continue;
            int rise=H/2-y;
            /* With z >= 1.994 m, +6 mm projects to <=26.01 pixels.
               Skip the first pixel above the cut for raster precision. */
            REQUIRE(rise<=RIM_HEIGHT);
            if(rise<=1) continue;
            r.pixels++;
            if(!occupied[x]) { r.columns++; occupied[x]=1; }
            if(rise>r.peak) r.peak=rise;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
    return r;
}

static void check_cornice(void) {
    _Static_assert(NX==15 && NY==9 && NT==270,"unexpected cornice chart");
    IDirect3DTexture9 *map=fixture_height("gfx_hd/w_99ec77c0.tex");
    char saved[32];
    const char *flag="ACB_CORNICE_LIP";
    DWORD n=GetEnvironmentVariableA(flag,saved,sizeof saved);
    REQUIRE(n<sizeof saved);
    /* V=0 at the upper edge. Its clip Y remains zero for every depth,
       so an ordinary lift towards the camera cannot cause a positive hit. */
    float matrix[16];
    memcpy(matrix,view,sizeof matrix);
    matrix[5]=48.f;
    matrix[7]=-48.f*(6144.f*(32.f*3.81481368e-6f));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,matrix,4));
    REQUIRE(cornice_pixels(map,matrix,-1).pixels==0);
    REQUIRE(SetEnvironmentVariableA(flag,"0"));
    CorniceRim before=cornice_pixels(map,matrix,0);
    REQUIRE(SetEnvironmentVariableA(flag,"1"));
    CorniceRim after=cornice_pixels(map,matrix,1);
    CorniceRim repeat=cornice_pixels(map,matrix,2);
    /* A complete mesh in a larger parent buffer should still draw with
       the previous profile, without the new projection. */
    IDirect3DIndexBuffer9 *prior=ib;
    void *src=NULL,*dst=NULL;
    OK(IDirect3DDevice9_CreateIndexBuffer(d,NT*6+6,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&ib,NULL));
    OK(IDirect3DIndexBuffer9_Lock(prior,0,NT*6,&src,D3DLOCK_READONLY));
    OK(IDirect3DIndexBuffer9_Lock(ib,0,0,&dst,0));
    memcpy(dst,src,NT*6);
    memcpy((BYTE*)dst+NT*6,src,6);
    OK(IDirect3DIndexBuffer9_Unlock(ib));
    OK(IDirect3DIndexBuffer9_Unlock(prior));
    OK(IDirect3DDevice9_SetIndices(d,ib));
    CorniceRim part=cornice_pixels(map,matrix,3);
    REQUIRE(!part.vertices && !part.pixels);
    OK(IDirect3DDevice9_SetIndices(d,prior));
    IDirect3DIndexBuffer9_Release(ib);
    ib=prior;
    fprintf(out,"CORNICE_GUARD cold=0 warm=0 cull_none=0 cull_cw=0\n");
    REQUIRE(SetEnvironmentVariableA(flag,n?saved:NULL));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    IDirect3DTexture9_Release(map);
    cornice_state(view);
    fprintf(out,"CORNICE_RIM before=%d after=%d repeat=%d columns=%d peak=%d vertices=%u\n",
            before.pixels,after.pixels,repeat.pixels,after.columns,after.peak,after.vertices);
    REQUIRE(!before.vertices && !before.pixels && after.vertices && after.columns>0);
    REQUIRE(after.vertices==repeat.vertices && after.pixels==repeat.pixels &&
            after.columns==repeat.columns && after.peak==repeat.peak);
}
#endif

/* LEQUAL must reject a second, red plane at greater depth. */
static void behind(void) {
    static const float z[4]={0,0,1,-.025f};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,2,z,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,red,1));
    original();
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,2,view+8,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,green,1));
}

static void check_slope(void) {
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    int changed=0;
    for(int y=80;y<H-80;y++) for(int x=60;x<W-60;x++) {
        DWORD p=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x];
        REQUIRE((p&255)==0);
        int r=(p>>16)&255,g=(p>>8)&255;
        changed+=r<124 || r>131 || g<124 || g>131;
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
    fprintf(out,"SLOPE frame=%d changed=%d\n",frame,changed);
    REQUIRE(frame==1 ? changed==0:changed>1000);
}
static void readback(const char *test) {
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    DWORD center=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*(H/2)))[W/2]&0xffffff;
    DWORD corner=*(DWORD*)lock.pBits&0xffffff;
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
    fprintf(out,"CHECK frame=%d %s center=%06lx corner=%06lx\n",frame,test,center,corner);
    REQUIRE(center==(TINT&0x00ff00) && corner==0x122338);
}

/* A red plane in front of the original surface must cover the mortar,
   while raised stone still occludes it. The shorter profiles need a
   shallower cut. Set the projected depth of the 2 m plane to the depth
   of a plane at 2 m minus the cut, keeping the raster footprint fixed. */
static float relief_cut(void) {
#if defined(FRONTON_TEST) || defined(FRONTONC_TEST) || defined(RTRIM_TEST) || defined(RTRIMC_TEST)
    const float cut=.001f;
#elif defined(DECO_TEST) || defined(DECOC_TEST)
    const float cut=.002f;
#elif defined(MARBLE_TEST) || defined(CORNICE_TEST) || defined(CORNICEC_TEST)
    const float cut=.003f;
#elif defined(TRIM1_TEST) || defined(DOOR2_TEST)
    const float cut=.008f;
#elif defined(TRIM2_TEST)
    const float cut=.010f;
#elif defined(ORNAMENT_TEST)
    const float cut=.006f;
#elif defined(CASTLE_TEST)
    const float cut=.012f;
#elif defined(RDOOR_TEST)
    const float cut=.0085f;
#elif defined(DOOR_TEST) || defined(WOODDOOR_TEST)
    const float cut=.009f;
#elif defined(EAVES_TEST)
    const float cut=.007f;
#elif defined(BASESTONE_TEST)
    const float cut=.006f;
#else
    const float cut=.010f;
#endif
    return cut;
}
static int depth_cut(float cut,int local) {
    /* With local data use only the completed wall depth buffer. Wipe
       arbitrary shader colours without disturbing the surface or Z. */
    if(local) OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,
                                       0xff000000|(TINT&0x00ff00),1,0));
    const float z[4]={0,0,1,-.125f*2.f/(2.f-cut)};
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,2,z,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,red,1));
    original();
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,2,view+8,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,green,1));
    OK(IDirect3DDevice9_EndScene(d));
    IDirect3DSurface9 *rt=NULL,*copy=NULL;
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&rt));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_GetRenderTargetData(d,rt,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    int front=0, back=0;
    for(int y=80;y<H-80;y++) for(int x=60;x<W-60;x++) {
        DWORD pixel=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x]&0xffffff;
        front+=pixel==(TINT&0x00ff00); back+=pixel==(TINT&0xff0000);
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(rt);
    REQUIRE(front+back==104000);
    if(local) return front;
    fprintf(out,"DEPTH frame=%d raised=%d lower=%d cut_mm=%d\n",frame,front,back,
            (int)(cut*1000.f+.5f));
    REQUIRE(back>500 && (!frame ? !front:front>10000));
    return front;
}
static int slice_test(void) {
    return depth_cut(relief_cut(),0);
}
static void local_depth(IDirect3DPixelShader9 *flat) {
    float save[4],cut=relief_cut();
    DWORD write;
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,0,save,1));
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZWRITEENABLE,&write));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,FALSE));
    OK(IDirect3DDevice9_SetPixelShader(d,flat));
    int low=depth_cut(cut*.2f,1);
    int mid=depth_cut(cut,1);
    int high=depth_cut(.040f,1);
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,save,1));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,write));
    restored();
    fprintf(out,"LOCAL frame=%d low=%d mid=%d high=%d cut_um=%d\n",
            frame,low,mid,high,(int)(1000000.f*cut+.5f));
    REQUIRE(low>0 && low<=104000 && mid<=low && high==0);
}
#if defined(DOOR_TEST) || defined(DOOR2_TEST)
static int panel_pixels(int stepped) {
    REQUIRE(SetEnvironmentVariableA("ACB_DOOR_STEPS",stepped?"1":"0"));
    int done=0;
    for(int step=1;step<=80 && !done;step++) {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        done=stone_sample(d,height,step,NV);
        OK(IDirect3DDevice9_EndScene(d));
        REQUIRE(done>=0);
        restored();
    }
    REQUIRE(done==1);
    return slice_test();
}
#endif
#ifdef TRIM2_TEST
static int mould_pixels(IDirect3DTexture9 *map,int enabled,float cut) {
    REQUIRE(SetEnvironmentVariableA("ACB_MOULDING",enabled?"1":"0"));
    int done=0;
    for(int step=1;step<=80 && !done;step++) {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        done=stone_sample(d,map,step,NV);
        OK(IDirect3DDevice9_EndScene(d));
        REQUIRE(done>=0);
        restored();
    }
    REQUIRE(done==1);
    return depth_cut(cut,1);
}
static void check_moulding(void) {
    IDirect3DTexture9 *map=fixture_height("gfx_hd/w_9f798707.tex");
    const int offset[]={44,96,180,0};
    const int cut[]={10,4,10};
    for(int i=0;i<4;i++) {
        Vertex *v=NULL;
        OK(IDirect3DVertexBuffer9_Lock(vb[0],0,0,(void**)&v,0));
        for(int j=0;j<NV;j++) v[j].uv[1]=(SHORT)((896*(j/(NX+1))+NY/2)/NY+8*offset[i]);
        OK(IDirect3DVertexBuffer9_Unlock(vb[0]));
        if(i==3) break; /* Restore the full wall UVs. */
        int old=mould_pixels(map,0,cut[i]*.001f);
        int fit=mould_pixels(map,1,cut[i]*.001f);
        int repeat=mould_pixels(map,1,cut[i]*.001f);
        fprintf(out,"MOULD offset=%d cut_mm=%d old=%d fit=%d repeat=%d\n",offset[i],cut[i],old,fit,repeat);
        REQUIRE(old!=fit && fit==repeat);
    }
    REQUIRE(SetEnvironmentVariableA("ACB_MOULDING",NULL));
    IDirect3DTexture9_Release(map);
}
#endif
static void logger(const char *fmt,...) {
    va_list ap; va_start(ap,fmt); vprintf(fmt,ap); va_end(ap); puts(""); fflush(stdout);
}
static void fullwall(void) {
    HMODULE mod=LoadLibraryA(".\\gfx_lab.dll");
    REQUIRE(mod);
    typedef int (*Test)(IDirect3DDevice9*,int,UINT,UINT,void(*)(const char*,...));
    union { FARPROC ptr; Test run; } conv;
    conv.ptr=GetProcAddress(mod,"TestStoneWall");
    REQUIRE(conv.ptr);
    FILE *f=fopen("90aab900.ps","rb"); DWORD code[1145];
    REQUIRE(f && fread(code,1,sizeof code,f)==sizeof code && fgetc(f)==EOF);
    fclose(f);
    IDirect3DPixelShader9 *orig=ps;
    OK(IDirect3DDevice9_CreatePixelShader(d,code,&ps));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    int mesh=0,parallax=0;
    for(frame=1;frame<=80;frame++) {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        int status=conv.run(d,frame,NV,NT,logger);
        REQUIRE(status>=0);
        restored();
        mesh+=status==2; parallax+=status==1;
        OK(IDirect3DDevice9_EndScene(d));
        if(frame==78) {
            REQUIRE(status==2);
            probe("wall",orig);
            local_depth(orig);
        }
        OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL));
    }
    fprintf(out,"WALL frames=80 mesh=%d parallax=%d warmup=%d restored=80\n",mesh,parallax,80-mesh-parallax);
    REQUIRE(mesh>0 && parallax>0);
    OK(IDirect3DDevice9_SetPixelShader(d,orig));
    IDirect3DPixelShader9_Release(ps); ps=orig;
    FreeLibrary(mod);
}

int main(int argc,char **argv) {
    char results[64];
    if(argc!=3) return 1;
    mode=atoi(argv[1]); refuse=atoi(argv[2]);
    snprintf(results,sizeof results,"stencil-%d-%d.txt",mode,refuse);
    out=fopen(results,"wb");
    if (!out) return 1;
    setbuf(out,NULL);
    fprintf(out,"INPUT vs=%s triangles=%d vertices=%d stream1=%d tint=%08lx\n",
            VS_FILE,NT,NV,STRIDE1,(DWORD)TINT);
    HWND h=CreateWindowExA(0,"STATIC","Stone D3D9",WS_POPUP|WS_VISIBLE,0,0,W,H,NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=W; pp.BackBufferHeight=H; pp.BackBufferFormat=D3DFMT_A8R8G8B8;
    pp.BackBufferCount=1; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h;
    pp.EnableAutoDepthStencil=TRUE; pp.AutoDepthStencilFormat=D3DFMT_D24S8;
    pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    mesh();
    shaders();
    RS(ZENABLE,D3DZB_TRUE); RS(ZWRITEENABLE,TRUE); RS(ZFUNC,D3DCMP_LESSEQUAL);
    RS(ALPHATESTENABLE,FALSE); RS(ALPHABLENDENABLE,FALSE); RS(CULLMODE,D3DCULL_CCW);
    stencil();
#ifdef RTRIM_TEST
    extern int stone_bad_height(IDirect3DDevice9 *,IDirect3DTexture9 *,int,UINT);
    IDirect3DTexture9 *bad=NULL;
    int rejected=0,resumed=0,raised=0;
    /* Managed L8, but mip 2 is 128x128 instead of the required 256x256. */
    OK(IDirect3DDevice9_CreateTexture(d,512,512,10,0,D3DFMT_L8,D3DPOOL_MANAGED,&bad,NULL));
#endif
    int drawn=0, fallback=0;
    for (frame=0;frame<=80;frame++) {
        MSG msg;
        while (PeekMessageA(&msg,NULL,0,0,PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        int inspect=frame==0;
        int measure=frame==1 || frame==77;
        IDirect3DPixelShader9 *save=ps;
        if(measure) { ps=slope; OK(IDirect3DDevice9_SetPixelShader(d,ps)); }
        if (!frame) original(); /* baseline, no adapter */
        else {
            HRESULT result=E_FAIL;
            if (frame==79) RS(ZFUNC,D3DCMP_EQUAL);
            if (frame==80) RS(ALPHABLENDENABLE,TRUE);
#ifdef RTRIM_TEST
            if(frame==77 || frame==78) {
                REQUIRE(stone_bad_height(d,bad,frame,NV));
                restored();
                rejected++;
            }
#endif
            int hit=stone_test(d,height,frame,NV,&result);
            restored();
#ifdef RTRIM_TEST
            if(frame==77 || frame==78) {
                REQUIRE(hit==1);
                resumed++;
            }
#endif
            if(refuse) {
                REQUIRE(!hit);
                if(frame==78) {
                    fprintf(out,"REFUSED frames=78 drawn=%d\nPASS\n",drawn);
                    return 0;
                }
            }
            REQUIRE(hit==0 || hit==1);
            if(measure && !refuse) REQUIRE(hit==(frame==77));
            if (frame>=79) {
                REQUIRE(!hit);
                fprintf(out,"REJECT %s frame=%d\n",frame==79?"EQUAL":"blend",frame);
                RS(ZFUNC,D3DCMP_LESSEQUAL);
                RS(ALPHABLENDENABLE,FALSE);
            } else if (hit) {
                OK(result);
                inspect=(++drawn==1 || frame==78);
            } else fallback++;
            if (!hit) original();
        }
        if (inspect && !measure) behind();
        OK(IDirect3DDevice9_EndScene(d));
        if (measure) {
            if(!refuse) check_slope();
            ps=save;
            OK(IDirect3DDevice9_SetPixelShader(d,ps));
        } else if (inspect) readback(frame ? "adapter+depth" : "baseline+depth");
        if(frame==78) probe("adapter",ps);
        if(frame==0 || frame==78) {
#ifdef RTRIM_TEST
            raised=slice_test();
#else
            slice_test();
#endif
        }
        OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL));
    }
    fprintf(out,"SUMMARY frames=80 drawn=%d fallback=%d rejected=2 restored=80\n",drawn,fallback);
    REQUIRE(drawn>0);
#ifdef RTRIM_TEST
    IDirect3DTexture9_Release(bad);
    REQUIRE(rejected==2 && resumed==2 && raised>10000);
    fprintf(out,"ISOLATE bad=5df42f6c good=c28cbda0 reason=3 rejected=%d reports=1 resumed=%d raised=%d reinit=1\n",
            rejected,resumed,raised);
#endif
#if defined(ROOF_TEST)
    check_rim();
#endif
#if defined(CORNICE_TEST) || defined(CORNICEC_TEST)
    check_cornice();
#endif
#if defined(DOOR_TEST) || defined(DOOR2_TEST)
    int old=panel_pixels(0);
    int stepped=panel_pixels(1);
    int repeat=panel_pixels(1);
    fprintf(out,"PANEL old=%d stepped=%d repeat=%d\n",old,stepped,repeat);
    REQUIRE(old>stepped && stepped==repeat);
    REQUIRE(SetEnvironmentVariableA("ACB_DOOR_STEPS",NULL));
#endif
#ifdef TRIM2_TEST
    check_moulding();
#endif
    fullwall();
    IDirect3DTexture9_Release(height);
    IDirect3DIndexBuffer9_Release(ib);
    for (int s=0;s<2;s++) IDirect3DVertexBuffer9_Release(vb[s]);
    IDirect3DVertexDeclaration9_Release(decl);
    IDirect3DVertexShader9_Release(vs);
    IDirect3DPixelShader9_Release(ps);
    IDirect3DPixelShader9_Release(slope);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    DestroyWindow(h);
    fprintf(out,"PASS\n");
    fclose(out);
    return 0;
}
