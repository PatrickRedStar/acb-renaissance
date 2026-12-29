/* Isolated D3D9 silhouette test. Use the local grass VS, the production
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
#include "../next/dressing/dressing.h"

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

typedef struct { unsigned pixels; int top; } Shape;
static FILE *series;
static FILE *distanceSeries;
static BYTE current[SIDE][SIDE];
static void save_image(const char *distance) {
    char path[80];
    int n=snprintf(path,sizeof(path),"%s-%s.ppm",name,distance);
    REQUIRE(n>0 && n<(int)sizeof(path));
    FILE *f=fopen(path,"wb");
    REQUIRE(f && fprintf(f,"P6\n%d %d\n255\n",SIDE,SIDE)>0);
    for(int y=0;y<SIDE;y++) {
        BYTE row[3*SIDE];
        for(int x=0;x<SIDE;x++)
            row[3*x]=row[3*x+1]=row[3*x+2]=current[y][x]?255:0;
        REQUIRE(fwrite(row,1,sizeof(row),f)==sizeof(row));
    }
    REQUIRE(fclose(f)==0);
}
static Shape render(int rows,float fade,int pass) {
    static BYTE mask[SIDE][SIDE];
    const float cv[]={0,0,-.415f*fade,0};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,240,cv,1));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    /* Skip the entire grass prefix, including the blades hidden by LOD. */
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,FIRST,0,rows*5,0,rows*3));
    OK(IDirect3DDevice9_EndScene(d));
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    Shape result={0,SIDE};
    for(int y=0;y<SIDE;y++) for(int x=0;x<SIDE;x++) {
        DWORD rgb=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x]&0xffffff;
        REQUIRE(rgb==0 || rgb==0xffffff);
        if(series) current[y][x]=(rgb!=0);
        if(pass==0) mask[y][x]=(rgb!=0);
        if(pass==3) REQUIRE(mask[y][x]==(rgb!=0));
        if(rgb) {
            REQUIRE(y<=GROUND && y>0 && x>0 && x<SIDE-1);
            if(!result.pixels++) result.top=y;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    if(series && (pass==0 || pass==1)) save_image(pass?"half":"near");
    return result;
}

/* Fixed side projection. Only the real ndFade burial changes with distance.
   Sample every 62.5 mm (3.75 m/s at 60 Hz), including the exact half-fade
   at 6 m for full detail. Separate area jumps from normal pixel motion. */
static void sweep(int rows,int detail,Shape full,Shape half,const NdRoot *root,int axis) {
    static BYTE previous[SIDE][SIDE],older[SIDE][SIDE];
    unsigned last=full.pixels,peak=0,xorPeak=0,increases=0;
    float oldFade=0;
    for(int i=0;i<=64;i++) {
        float distance=4.f+i/16.f,fade=ndFade(distance,detail/100.f);
        REQUIRE(fade>=oldFade && fade<=1);
        if(axis) {
            /* Central crop at 1247 pixels of focal length. Two perpendicular
               training views plus two unused angles rotated by 45 degrees. */
            float scale=2494.f/(SIDE*distance);
            static const float camera[4][2]={{.8f,.6f},{-.6f,.8f},
                {.141421356f,.989949494f},{-.989949494f,.141421356f}};
            float x=scale*camera[axis-1][0],y=scale*camera[axis-1][1];
            const float m[]={x,y,0,-x*root->x-y*root->y, 0,0,scale,-.75f, 0,0,2,0, 0,0,0,1};
            OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,m,4));
        }
        Shape s=render(rows,fade,i||axis?4:3);
        if(!i && axis) { last=s.pixels; full=s; REQUIRE(last>0); }
        if(!i) REQUIRE(!fade && s.pixels==full.pixels && s.top==full.top);
        if(!axis && detail==100 && i==32) REQUIRE(fade==.5f && s.pixels==half.pixels && s.top==half.top);
        if(fade==1) REQUIRE(s.pixels==0);
        unsigned gained=0,lost=0,pulses=0;
        if(i) for(int y=0;y<SIDE;y++) for(int x=0;x<SIDE;x++) {
            if(current[y][x] && !previous[y][x]) gained++;
            if(!current[y][x] && previous[y][x]) lost++;
            if(i>=2 && current[y][x]==older[y][x] && current[y][x]!=previous[y][x]) pulses++;
        }
        REQUIRE(s.pixels+lost==last+gained);
        unsigned jump=last>s.pixels?last-s.pixels:s.pixels-last;
        if(jump>peak) peak=jump;
        if(gained+lost>xorPeak) xorPeak=gained+lost;
        if(s.pixels>last) increases+=jump;
        if(axis) REQUIRE(fprintf(distanceSeries,"%d,",axis)>0);
        REQUIRE(fprintf(axis?distanceSeries:series,"%s,%d,%d,%.4f,%.8f,%u,%u,%u,%d,%u\n",
                name,detail,i,distance,fade,s.pixels,gained,lost,s.top,pulses)>0);
        last=s.pixels; oldFade=fade;
        memcpy(older,previous,sizeof(previous));
        memcpy(previous,current,sizeof(current));
    }
    /* Quantization can grow individual steps. A single loss/gain above
       one quarter of the near silhouette is a gross discontinuity. */
    printf("FADE %s detail=%d peak=%u near=%u xor=%u increases=%u\n",
           name,detail,peak,full.pixels,xorPeak,increases);
    REQUIRE(!last && oldFade==1 && (axis || peak*4<=full.pixels));
}

static void check(const char *label,int ix,int iy,DWORD hash,int strips,int herb) {
    name=label;
    /* Pick real ndRoot cells with a 0.258 m flower, 0.040 m stone and
       0.190 m herb. Offset inside the hash bins to avoid rounding edges. */
    float x=(ix+.25f)/256.f,y=(iy+.25f)/256.f;
    V data[CAPACITY]={0};
    for(int j=0;j<5;j++) {
        data[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                     (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                     0xffe6d3bc,0x663344ab,0x93950000};
    }
    NdRoot root;
    REQUIRE(ndRoot(&root,data,0,0)>=0 && root.hash==hash);
    REQUIRE(root.blossom==(strips==ND_FLOWER) && ndIsHerb(&root)==herb);
    /* ndBuild dispatches to ndFlower, ndDome or ndHerb on this exact root. */
    for(int i=1;i<ND_MIN_GRASS;i++) memcpy(data+i*5,data,5*sizeof(V));
    int rows=ndBuild(data,CAPACITY,ND_MIN_GRASS,0,0,world);
    REQUIRE(rows==strips && ndFits(ND_MIN_GRASS,rows,0,CAPACITY));
    void *p;
    OK(IDirect3DVertexBuffer9_Lock(vb,0,0,&p,0));
    memcpy(p,data,sizeof(data));
    OK(IDirect3DVertexBuffer9_Unlock(vb));
    /* Side view. The grass VS adds c240 * TEXCOORD4.g before the four
       dot products. The near clip plane is exactly the soil at world Z=0. */
    const float view[]={4,3,0,-4*root.x-3*root.y, 0,0,5,-.75f, 0,0,2,0, 0,0,0,1};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    float start=ndFade(3,1),middle=ndFade(6,1),end=ndFade(8,1);
    REQUIRE(start==0 && middle==.5f && end==1);
    Shape full=render(rows,start,0),half=render(rows,middle,1);
    /* The game skips the last draw. Force it to verify complete burial. */
    Shape hidden=render(rows,end,2),again=render(rows,start,3);
    fprintf(out,"%s near=%u half=%u hidden=%u repeat=%u\n",name,
            full.pixels,half.pixels,hidden.pixels,again.pixels);
    REQUIRE(full.pixels>half.pixels && half.pixels>0 && full.top<half.top);
    if(!strcmp(name,"stone")) REQUIRE(5*half.pixels>=full.pixels);
    REQUIRE(!hidden.pixels && full.pixels==again.pixels);
    if(series) {
        for(int axis=0;axis<=4;axis++){
            sweep(rows,100,full,half,&root,axis);
            sweep(rows,40,full,half,&root,axis);
        }
    }
}

int main(int argc,char **argv) {
    if(argc>2 || (argc==2 && strcmp(argv[1],"--sweep"))) return 64;
    out=fopen("dressing-test.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    if(argc==2) {
        series=fopen("dressing-fade.csv","wb");
        distanceSeries=fopen("dressing-distance.csv","wb");
        REQUIRE(distanceSeries && fputs("axis,shape,detail_pct,step,meters,fade,visible,gained,lost,top,pulses\n",distanceSeries)>=0);
        REQUIRE(series && fputs("shape,detail_pct,step,meters,fade,visible,gained,lost,top,pulses\n",series)>=0);
    }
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
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,SIDE,SIDE,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL));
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
    check("flower",728,12,0x096eb110u,ND_FLOWER,0);
    check("stone",468,7,0x7ff6080eu,ND_PEBBLE,0);
    check("herb",968,20,0xeb4bf304u,ND_FLOWER,1);
    if(series) REQUIRE(fclose(series)==0);
    if(distanceSeries) REQUIRE(fclose(distanceSeries)==0);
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
