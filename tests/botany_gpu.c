/* D3D9 silhouette test over 12 independently selected flower roots. Use the local grass VS, the production
   scatter builder and a white PS. No terrain assets or game hooks. */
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

/* Keep the old 640x640 viewport, clip positions and D3D9 pixel centres.
   Copy only an integer-aligned rectangle around the projected root. */
enum { N=192, LEFT=(SIDE-N)/2, TOP=GROUND-144, AREA=N*N };
static IDirect3DSurface9 *crop;
static FILE *csv;
static int reads,records;
typedef struct { int ix,iy; DWORD hash; int fork; } Seed;
static const Seed seeds[]={
    {728,12,0x096eb110u,1}, {74,173,0x23183d17u,0},
    {266,346,0xd4ee091cu,1}, {260,519,0x2dc02112u,0},
    {305,692,0x943d350fu,1}, {389,865,0xa94c3104u,0},
    {486,14,0x7b436921u,1}, {509,187,0x160bd109u,0},
    {875,360,0x70255d17u,1}, {656,533,0x4eb3511cu,0},
    {861,706,0x2e08c91cu,1}, {813,879,0xb1494d1cu,0}
};
static int holdout;
static const Seed otherSeeds[]={
    {151,87,0x47315d18u,1}, {114,260,0xeb7c5117u,0},
    {337,433,0xace5e505u,1}, {281,606,0x46a5fd00u,0},
    {417,779,0xd6cb491bu,1}, {408,952,0xa761c917u,0},
    {812,101,0xe3db3516u,1}, {545,274,0x6401050du,0},
    {620,447,0x8c9df910u,1}, {679,620,0xfae9e105u,0},
    {243,793,0x6a4a010du,1}, {915,966,0x9dda651du,0}
};
/* 1..4 reproduce the old distance sweep. 5..8 rotate them 22.5 degrees. */
static const float camera[][2]={
    {.8f,.6f},{-.6f,.8f},{.141421356f,.989949494f},{-.989949494f,.141421356f},
    {.509493567f,.860474465f},{-.860474465f,.509493567f},
    {-.248180974f,.968713686f},{-.968713686f,-.248180974f}
};
/* Halfway between the previous angles. A fixed phase in eighths of
   a screen pixel (right, down) per axis, shared by every distance,
   root, detail level and component of the silhouette. */
static const float otherCamera[][2]={
    {.667574031f,.744543426f},{-.744543426f,.667574031f},
    {-.054425581f,.998517830f},{-.998517830f,-.054425581f},
    {.331833551f,.943337953f},{-.943337953f,.331833551f},
    {-.432398911f,.901682418f},{-.901682418f,-.432398911f}
};
static const int shift[][2]={{1,3},{-3,1},{-1,-3},{3,-1},{3,1},{-1,3},{-3,-1},{1,-3}};
_Static_assert(sizeof(otherSeeds)==sizeof(seeds) && sizeof(otherCamera)==sizeof(camera) &&
               sizeof(shift)/sizeof(shift[0])==sizeof(camera)/sizeof(camera[0]),"holdout grid");
enum { ALL,STEM,LEAF,BLOOM,NO_STEM,NO_LEAF,NO_BLOOM,PARTS };
enum { ROOTS=sizeof(seeds)/sizeof(seeds[0]), AXES=sizeof(camera)/sizeof(camera[0]) };
static const char *labels[PARTS]={"all","stem","leaf","bloom","no_stem","no_leaf","no_bloom"};
typedef BYTE Mask[AREA];
static Mask history[3][PARTS];

static void strips(int first,int count) {
    REQUIRE(first>=0 && count>0 && first+count<=ND_FLOWER);
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,
                                             FIRST,5*first,5*count,9*first,3*count));
}

static void render(int part,Mask dest) {
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    /* Only the first root is decomposed. Its 14 strips are main stem (2),
       leaves (2), side stem (2), five petals and three bud sectors. */
    switch(part) {
        case ALL: strips(0,ND_FLOWER); break;
        case STEM: strips(0,2); strips(4,2); break;
        case LEAF: strips(2,2); break;
        case BLOOM: strips(6,8); break;
        default: REQUIRE(0);
    }
    OK(IDirect3DDevice9_EndScene(d));
    const RECT rect={LEFT,TOP,LEFT+N,TOP+N};
    OK(IDirect3DDevice9_StretchRect(d,target,&rect,crop,NULL,D3DTEXF_NONE));
    OK(IDirect3DDevice9_GetRenderTargetData(d,crop,copy));
    reads++;
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    for(int y=0;y<N;y++) {
        const DWORD *line=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*y);
        for(int x=0;x<N;x++) {
            DWORD rgb=line[x]&0xffffff;
            REQUIRE(!rgb || rgb==0xffffff);
            if(rgb) REQUIRE(x>0 && x<N-1 && y>0 && y+TOP<=GROUND);
            dest[y*N+x]=(BYTE)!!rgb;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
}

static int pulse(const BYTE *a,const BYTE *b,const BYTE *c,int j) {
    return c[j]==a[j] && c[j]!=b[j];
}

static void sweep(const NdRoot *root,const Seed *seed,int axis,int detail) {
    int split=seed==(holdout?otherSeeds:seeds) && axis==4;
    const float *dir=(holdout?otherCamera:camera)[axis-1];
    int previous[PARTS]={0};
    float oldFade=0;
    for(int i=0;i<=64;i++) {
        float distance=4.f+i/16.f,fade=ndFade(distance,detail/100.f);
        REQUIRE(fade>=oldFade && fade<=1);
        oldFade=fade;
        float scale=2494.f/(SIDE*distance);
        float x=scale*dir[0],y=scale*dir[1];
        float m[]={x,y,0,-x*root->x-y*root->y, 0,0,scale,-.75f, 0,0,2,0, 0,0,0,1};
        if(holdout) {
            m[3]+=shift[axis-1][0]*(2.f/(8*SIDE));
            m[7]-=shift[axis-1][1]*(2.f/(8*SIDE));
        }
        const float cv[]={0,0,-.415f*fade,0};
        OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,m,4));
        OK(IDirect3DDevice9_SetVertexShaderConstantF(d,240,cv,1));
        Mask *a=history[(i+1)%3], *b=history[(i+2)%3], *c=history[i%3];
        render(ALL,c[ALL]);
        if(split) {
            REQUIRE(seed->fork);
            for(int p=STEM;p<=BLOOM;p++) render(p,c[p]);
            /* With the same opaque white PS every union is exact, even
               where parts overlap. Check against the whole draw first. */
            for(int j=0;j<AREA;j++) {
                BYTE s=c[STEM][j],l=c[LEAF][j],f=c[BLOOM][j];
                REQUIRE(c[ALL][j]==(s|l|f));
                c[NO_STEM][j]=l|f;
                c[NO_LEAF][j]=s|f;
                c[NO_BLOOM][j]=s|l;
            }
        }
        for(int p=0;p<(split?PARTS:1);p++) {
            int visible=0,gained=0,lost=0,top=SIDE,pulses=0,exclusive=0,vital=0;
            int omit=p>=STEM && p<=BLOOM ? NO_STEM+p-STEM : 0;
            for(int j=0;j<AREA;j++) {
                if(c[p][j]) {
                    if(!visible) top=TOP+j/N;
                    visible++;
                    if(omit && !c[omit][j]) exclusive++;
                }
                if(!i) continue;
                gained+=c[p][j] && !b[p][j];
                lost+=b[p][j] && !c[p][j];
                if(i>=2) {
                    pulses+=pulse(a[p],b[p],c[p],j);
                    /* Count actual whole-plant returns suppressed by
                       omitting this part. Different parts may share one. */
                    if(omit && pulse(a[ALL],b[ALL],c[ALL],j) &&
                       !pulse(a[omit],b[omit],c[omit],j)) vital++;
                }
            }
            if(i) REQUIRE(previous[p]+gained==visible+lost);
            if(!i && p==ALL) REQUIRE(fade==0 && visible>0);
            if(fade==1) REQUIRE(!visible);
            previous[p]=visible;
            REQUIRE(fprintf(csv,"%08lx,%d,%d,%d,%d,%.4f,%.8f,%s,%d,%d,%d,%d,%d,%d,%d\n",
                    seed->hash,seed->fork,axis,detail,i,distance,fade,labels[p],
                    visible,gained,lost,top,pulses,exclusive,vital)>0);
            records++;
        }
    }
    REQUIRE(oldFade==1);
}

static void check(const Seed *seed) {
    float x=(seed->ix+.25f)/256.f,y=(seed->iy+.25f)/256.f;
    V data[CAPACITY]={0};
    for(int j=0;j<5;j++) {
        data[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                     (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                     0xffe6d3bc,0x663344ab,0x93950000};
    }
    NdRoot root;
    REQUIRE(ndRoot(&root,data,0,0)>=0 && root.hash==seed->hash);
    REQUIRE(root.blossom && !ndIsHerb(&root) && ndFork(&root)==seed->fork);
    for(int i=1;i<ND_MIN_GRASS;i++) memcpy(data+i*5,data,5*sizeof(V));
    int rows=ndBuild(data,CAPACITY,ND_MIN_GRASS,0,0,world);
    REQUIRE(rows==ND_FLOWER && ndFits(ND_MIN_GRASS,rows,0,CAPACITY));
    void *p;
    OK(IDirect3DVertexBuffer9_Lock(vb,0,0,&p,0));
    memcpy(p,data,sizeof(data));
    OK(IDirect3DVertexBuffer9_Unlock(vb));
    for(int axis=1;axis<=AXES;axis++) {
        sweep(&root,seed,axis,100);
        sweep(&root,seed,axis,40);
    }
}

int main(int argc,char **argv) {
    if(argc>2 || (argc==2 && strcmp(argv[1],"--holdout"))) return 64;
    holdout=argc==2;
    /* A default and a holdout run have the same artifact names. Never
       overwrite the other set of evidence when reusing the executable. */
    if(GetFileAttributesA("botany-test.txt")!=INVALID_FILE_ATTRIBUTES ||
       GetFileAttributesA("botany.csv")!=INVALID_FILE_ATTRIBUTES) {
        fputs("Use a fresh lab for each sweep.\n",stderr);
        return 64;
    }
    out=fopen("botany-test.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    csv=fopen("botany.csv","wb");
    REQUIRE(csv && fputs("root,fork,axis,detail_pct,step,meters,fade,part,visible,gained,lost,top,pulses,exclusive,vital\n",csv)>=0);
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
    name="flowers";
    for(int r=0;r<ROOTS;r++) check((holdout?otherSeeds:seeds)+r);
    REQUIRE(fclose(csv)==0 && ROOTS==12 && AXES==8 && records==13260 && reads==12870);
    fprintf(out,"BOTANY%s roots=%d axes=%d rows=%d reads=%d\n",
            holdout?" holdout=1":"",ROOTS,AXES,records,reads);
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
