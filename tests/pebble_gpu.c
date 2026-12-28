/* D3D9 coverage of small stones on level and sloped ground. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
static const char *name="setup";
#define REQUIRE(c) do { if(!(c)) { fprintf(out,"FAIL %s line=%d %s\n",name,__LINE__,#c); exit(2); } } while(0)
#define OK(call) do { HRESULT hr_=(call); if(FAILED(hr_)) { \
    fprintf(out,"FAIL %s line=%d hr=%08lx %s\n",name,__LINE__,(DWORD)hr_,#call); exit(3); } } while(0)
typedef struct { float p[3]; DWORD n,t,c,uv,ao; } V;
static float sinf_(float x) {
    float k=x*.15915494f;
    int i=(int)k;
    if(i>k) i--;
    x=(k-i)*2-1;
    float a=x<0?-x:x,y=4*x*(1-a);
    return -(.225f*(y*(y<0?-y:y)-y)+y);
}
static int nbn;
static int covered(const float *w,float x,float y,float z,float h) {
    (void)w; (void)x; (void)y; (void)z; (void)h;
    REQUIRE(0); /* no obstacles in this fixture */
    return 0;
}
#define ND_TEST
#include "dressing.h"

enum { SIDE=640, GROUND=7*SIDE/8, FIRST=5*ND_MIN_GRASS, CAPACITY=FIRST+5*ND_FLOWER };
_Static_assert(ND_FLOWER==14 && ND_PEBBLE==5 && sizeof(V)==32,"near grass layout");
static const D3DVERTEXELEMENT9 layout[]={
    {0, 0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0},
    {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
    {0,16,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
    {0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
    {0,24,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
    {0,28,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()
};
/* ps_3_0, def c0,1,1,1,1, mov oC0,c0 */
static const DWORD white[]={0xffff0300,0x05000051,0xa00f0000,
    0x3f800000,0x3f800000,0x3f800000,0x3f800000,0x02000001,0x800f0800,0xa0e40000,0x0000ffff};
static const float world[]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static IDirect3DDevice9 *d;
static IDirect3DSurface9 *target,*copy;
static IDirect3DVertexBuffer9 *vb;

/* Test the actual strip topology. At each grade the D3D near clip plane
   is the terrain. A sideways orthographic camera keeps its pitch fixed. */
enum { N=160, LEFT=(SIDE-N)/2, TOP=GROUND-104, AREA=N*N, BYTES=AREA/8 };
static IDirect3DSurface9 *crop;
static FILE *masks,*vertices;
static int reads;
typedef struct { int ix,iy; DWORD hash; } Seed;
static const Seed sites[2][12]={
  {{468,7,0x7ff6080eu},{58,180,0x7b17621eu},{103,353,0xc3f5801du},{147,526,0xe980601fu},
   {163,699,0x4a64ac10u},{188,872,0x0d711c02u},{244,21,0x3a853e1eu},{292,194,0x5b612a06u},
   {296,367,0x71b0001du},{350,540,0xa21dd602u},{380,713,0xc475e21bu},{409,886,0x8d28dc10u}},
  {{92,79,0x9fe75009u},{142,252,0xe7845417u},{185,425,0xadb41803u},{191,598,0x1cb0c00bu},
   {232,771,0xeae0620du},{263,944,0xe098fc0bu},{370,93,0xf6c0b415u},{357,266,0xda0f0c19u},
   {373,439,0x5690fa0au},{412,612,0x2bb04c1cu},{445,785,0x7b688402u},{487,958,0x54685e0fu}}
};
static const float directions[2][8][2]={
   {{.8f,.6f},{-.6f,.8f},{.141421356f,.989949494f},{-.989949494f,.141421356f},
    {.509493567f,.860474465f},{-.860474465f,.509493567f},
    {-.248180974f,.968713686f},{-.968713686f,-.248180974f}},
   {{.667574031f,.744543426f},{-.744543426f,.667574031f},
    {-.054425581f,.998517830f},{-.998517830f,-.054425581f},
    {.331833551f,.943337953f},{-.943337953f,.331833551f},
    {-.432398911f,.901682418f},{-.901682418f,-.432398911f}}
};
static const int shift[8][2]={{1,3},{-3,1},{-1,-3},{3,-1},{3,1},{-1,3},{-3,-1},{1,-3}};
static int holdout;
static void check(const Seed *seed){
    float x=(seed->ix+.25f)/256.f,y=(seed->iy+.25f)/256.f;
    V data[CAPACITY]={0};
    for(int j=0;j<5;j++)
        data[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                     (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                     0xffe6d3bc,0x663344ab,0x93950000};
    NdRoot r;
    REQUIRE(ndRoot(&r,data,0,0)>=0 && r.hash==seed->hash && !r.blossom);
    for(int i=1;i<ND_MIN_GRASS;i++) memcpy(data+i*5,data,5*sizeof(V));
    int rows=ndBuild(data,CAPACITY,ND_MIN_GRASS,0,0,world);
    REQUIRE(rows==ND_PEBBLE && ndFits(ND_MIN_GRASS,rows,0,CAPACITY));
    REQUIRE(fwrite(data+FIRST,sizeof(V),25,vertices)==25);
    void *p;
    OK(IDirect3DVertexBuffer9_Lock(vb,0,0,&p,0));
    memcpy(p,data,sizeof(data));
    OK(IDirect3DVertexBuffer9_Unlock(vb));
    for(int axis=0;axis<8;axis++) for(int grade=0;grade<3;grade++) {
        const float *dir=directions[holdout][axis];
        float offset=dir[0]*r.x+dir[1]*r.y;
        float g=grade==0?0:grade==1?.32f:-.32f;
        BYTE nearMask[BYTES];
        for(int i=-1;i<=65;i++){
            float distance=i<0||i==65?1.125f:4.f+i/16.f;
            float fade=ndFade(distance,holdout?.4f:1.f);
            float scale=2494.f/(SIDE*distance);
            float m[]={scale*dir[0],scale*dir[1],0,-scale*offset, 0,0,scale,-.75f,
                       -2*g*dir[0],-2*g*dir[1],2,2*g*offset, 0,0,0,1};
            if(holdout){
                m[3]+=shift[axis][0]*(2.f/(8*SIDE));
                m[7]-=shift[axis][1]*(2.f/(8*SIDE));
            }
            const float cv[]={0,0,-.415f*fade,0};
            OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,m,4));
            OK(IDirect3DDevice9_SetVertexShaderConstantF(d,240,cv,1));
            OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,1,0));
            OK(IDirect3DDevice9_BeginScene(d));
            OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,FIRST,0,5*rows,0,3*rows));
            OK(IDirect3DDevice9_EndScene(d));
            const RECT rect={LEFT,TOP,LEFT+N,TOP+N};
            OK(IDirect3DDevice9_StretchRect(d,target,&rect,crop,NULL,D3DTEXF_NONE));
            OK(IDirect3DDevice9_GetRenderTargetData(d,crop,copy));
            D3DLOCKED_RECT lock;
            OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
            BYTE mask[BYTES]={0};
            int visible=0;
            for(int j=0;j<N;j++){
                const DWORD *line=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*j);
                for(int k=0;k<N;k++){
                    DWORD rgb=line[k]&0xffffff;
                    if(!rgb)continue;
                    REQUIRE(rgb==0xffffff && k>0 && k<N-1 && j>0 && j<N-1);
                    mask[(j*N+k)>>3]|=(BYTE)(1u<<(k&7));
                    visible++;
                }
            }
            OK(IDirect3DSurface9_UnlockRect(copy));
            if(!fade) REQUIRE(visible);
            if(fade==1) REQUIRE(!visible);
            if(i<0)memcpy(nearMask,mask,BYTES);
            if(i==65)REQUIRE(!memcmp(nearMask,mask,BYTES));
            REQUIRE(fwrite(mask,1,BYTES,masks)==BYTES);
            reads++;
        }
    }
}

int main(int argc,char **argv){
    if(argc>2 || (argc==2 && strcmp(argv[1],"--holdout")))return 64;
    holdout=argc==2;
    if(GetFileAttributesA("pebble-test.txt")!=INVALID_FILE_ATTRIBUTES ||
       GetFileAttributesA("vertices.bin")!=INVALID_FILE_ATTRIBUTES ||
       GetFileAttributesA("masks.bin")!=INVALID_FILE_ATTRIBUTES)return 64;
    out=fopen("pebble-test.txt","wb");
    if(!out)return 1;
    setbuf(out,NULL);
    masks=fopen("masks.bin","wb");
    vertices=fopen("vertices.bin","wb");
    REQUIRE(masks && vertices);
    DWORD code[463],hash=2166136261u;
    FILE *f=fopen("6ee815b7.vs","rb");
    REQUIRE(f && fread(code,1,sizeof code,f)==sizeof code && fgetc(f)==EOF && !ferror(f));
    fclose(f);
    for(UINT j=0;j<sizeof code;j++) hash=(hash^((BYTE*)code)[j])*16777619u;
    REQUIRE(hash==0x6ee815b7u);
    HWND h=CreateWindowExA(0,"STATIC","Dressing D3D9",WS_POPUP|WS_VISIBLE,0,0,SIDE,SIDE,
                           NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=SIDE; pp.BackBufferHeight=SIDE; pp.BackBufferFormat=D3DFMT_A8R8G8B8;
    pp.BackBufferCount=1; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h;
    pp.EnableAutoDepthStencil=TRUE; pp.AutoDepthStencilFormat=D3DFMT_D24S8;
    pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    IDirect3DVertexShader9 *vs;
    IDirect3DPixelShader9 *ps;
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DIndexBuffer9 *ib;
    OK(IDirect3DDevice9_GetRenderTarget(d,0,&target));
    OK(IDirect3DDevice9_CreateRenderTarget(d,N,N,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&crop,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,N,N,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_CreateVertexShader(d,code,&vs));
    OK(IDirect3DDevice9_CreatePixelShader(d,white,&ps));
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,layout,&decl));
    OK(IDirect3DDevice9_CreateVertexBuffer(d,CAPACITY*sizeof(V),D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&vb,NULL));
    OK(IDirect3DDevice9_CreateIndexBuffer(d,ND_FLOWER*9*sizeof(WORD),D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_MANAGED,&ib,NULL));
    static const BYTE indices[]={0,1,2,1,3,2,2,3,4};
    WORD *idx;
    OK(IDirect3DIndexBuffer9_Lock(ib,0,0,(void**)&idx,0));
    for(int i=0;i<ND_FLOWER;i++) for(int j=0;j<9;j++) *idx++=(WORD)(5*i+indices[j]);
    OK(IDirect3DIndexBuffer9_Unlock(ib));
    OK(IDirect3DDevice9_SetIndices(d,ib));
    OK(IDirect3DDevice9_SetStreamSource(d,0,vb,0,sizeof(V)));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,8,world,4));
    BOOL off=FALSE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,D3DZB_TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,D3DCMP_LESSEQUAL));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CLIPPING,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE));
    name="pebble";
    for(int r=0;r<12;r++)check(&sites[holdout][r]);
    REQUIRE(fclose(masks)==0 && fclose(vertices)==0 && reads==12*8*3*67);
    fprintf(out,"PEBBLE holdout=%d reads=%d\n",holdout,reads);
    IDirect3DSurface9_Release(crop);
    IDirect3DIndexBuffer9_Release(ib);
    IDirect3DVertexBuffer9_Release(vb);
    IDirect3DVertexDeclaration9_Release(decl);
    IDirect3DVertexShader9_Release(vs);
    IDirect3DPixelShader9_Release(ps);
    IDirect3DSurface9_Release(copy);
    IDirect3DSurface9_Release(target);
    IDirect3DDevice9_Release(d);
    IDirect3D9_Release(api);
    DestroyWindow(h);
    fputs("PASS\n",out);
    return fclose(out)!=0;
}
