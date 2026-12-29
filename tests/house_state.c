/* The actual D3D9 block on a fake device: cache, budget, fade, restoration. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned UINT; typedef uint32_t DWORD; typedef int64_t INT64; typedef int HRESULT,INT;
typedef struct { int refs; } Object;
typedef Object IDirect3DVertexDeclaration9,IDirect3DPixelShader9,IDirect3DBaseTexture9,IDirect3DTexture9;
typedef unsigned char BYTE;
typedef struct { int refs; void *data; UINT size; } Buffer;
typedef struct { UINT Size,Pool,Usage; int Format; } D3DVERTEXBUFFER_DESC,D3DINDEXBUFFER_DESC;
typedef Buffer IDirect3DVertexBuffer9,IDirect3DIndexBuffer9;
typedef struct { Object *decl,*ps,*tex,*nor; Buffer *vb,*ib; UINT ofs,stride; float tone[4],glass[8]; } Dev;
typedef struct { short Stream,Offset; unsigned char Type,Method,Usage,UsageIndex; } D3DVERTEXELEMENT9;
#define MAXD3DDECLLENGTH 64
enum { D3DLOCK_READONLY=16,D3DLOCK_NOOVERWRITE=4096,D3DUSAGE_DYNAMIC=512 };
#define D3DDECL_END() {255,0,0,0,0,0}
enum { D3DDECLTYPE_SHORT4,D3DDECLTYPE_UBYTE4,D3DDECLTYPE_SHORT2N,D3DDECLTYPE_D3DCOLOR,D3DDECLTYPE_UBYTE4N };
enum { D3DDECLUSAGE_POSITION,D3DDECLUSAGE_NORMAL,D3DDECLUSAGE_TANGENT,D3DDECLUSAGE_TEXCOORD,D3DDECLUSAGE_COLOR };
enum { D3DUSAGE_WRITEONLY=8,D3DFMT_INDEX16=101,D3DPOOL_MANAGED=1,D3DPT_TRIANGLELIST=4,E_FAIL=-1 };
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
static int frameNo=100,draws,objects,uploads,reads,failDraw,pass=1,enabled=1,reported;
static UINT lastFaces;
static DWORD texKey=0x469065ea,stage=2;
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
typedef struct { unsigned details; int other,view; } SwStat;
typedef struct { IDirect3DVertexDeclaration9 *decl; Buffer *vb[2],*ib; UINT ofs[2],stride[2];
    float scale,eye[4]; int colored,partial,program; SwPlace id; } SwOld;
static struct { SwStat stats[1]; int kind,mode,logged; } sw={{{5,6,0}},7,2,9};
static int layered,mirrored;
static float eyeY=-3,placeX;
static int counts,refusals;
static void Log(const char *f,...) { reported+=strstr(f,"HOUSE error")!=0; counts+=strstr(f,"count key")!=0; refusals+=strstr(f,"refused")!=0; }
static DWORD HdKey(void *p) { (void)p; return texKey; }
typedef int D3DRENDERSTATETYPE;
enum { D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_COLORWRITEENABLE,D3DRS_STENCILENABLE,
    D3DRS_STENCILFUNC,D3DRS_STENCILZFAIL,D3DRS_STENCILPASS,D3DRS_SRCBLEND,D3DRS_DESTBLEND,
    D3DRS_STENCILFAIL,D3DRS_TWOSIDEDSTENCILMODE,D3DRS_DEPTHBIAS,D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_COUNT };
enum { D3DBLEND_ONE=2,D3DBLEND_BLENDFACTOR=14,D3DBLEND_INVBLENDFACTOR=15 };
enum { D3DSTENCILOP_KEEP=1 };
static DWORD state[D3DRS_COUNT];
#define IDirect3DDevice9_GetRenderState(d,s,o) ((void)(d),*(o)=state[s],0)
#define IDirect3DDevice9_SetRenderState(d,s,x) ((void)(d),state[s]=(x),0)
static DWORD psHash(void *p) { (void)p; return 1; }
static DWORD samples(void *p) { (void)p; return stage; }
static DWORD GetEnvironmentVariableA(const char *k,char *v,UINT n) {
    assert(!strcmp(k,"ACB_HOUSES") && n==8); v[0]=enabled?'1':'0'; v[1]=0; return 1; }
static int swPass(Dev *d,SwOld *o) {
    (void)d; if(!pass) sw.stats[0].view+=mirrored;
    assert(sw.kind==0 && sw.mode==1 && sw.stats[0].details==~0u);
    const float w[12]={1,0,0,placeX,0,1,0,0,0,0,1,0},e[4]={0,eyeY,3,1};
    memcpy(o->id.world,w,sizeof w); memcpy(o->eye,e,sizeof e); o->scale=1; return pass && !state[D3DRS_ALPHABLENDENABLE] && !state[D3DRS_STENCILENABLE] &&
        !(state[D3DRS_DEPTHBIAS]&0x7fffffff) && !(state[D3DRS_SLOPESCALEDEPTHBIAS]&0x7fffffff); }
static int swVS(Dev *d,SwOld *o) { (void)d; o->colored=1; o->program=layered?3:1; return 1; }
static void drop(int *r) { assert(*r>0); --*r; }
static void swDrop(SwOld *o) { if(o->decl) drop(&o->decl->refs); if(o->vb[0]) drop(&o->vb[0]->refs); if(o->ib) drop(&o->ib->refs); }
#define FREE(p) (free((p)->data),free(p),objects--)
#define IDirect3DVertexBuffer9_Release(p) FREE(p)
#define IDirect3DIndexBuffer9_Release(p) FREE(p)
#define IDirect3DVertexDeclaration9_Release(p) (free(p),objects--)
#define IDirect3DBaseTexture9_Release(p) drop(&(p)->refs)
#define IDirect3DTexture9_Release(p) (free(p),objects--)
static int noFile;
static Object *load(Dev *d,const char *f) { (void)d; assert(strstr(f,"gfx_hd\\")==f && strlen(f)==19); if(noFile) return 0; objects++; return calloc(1,sizeof(Object)); }
#define IDirect3DPixelShader9_Release(p) drop(&(p)->refs)
static HRESULT make(UINT n,Buffer **o) { *o=calloc(1,sizeof **o); (*o)->data=malloc(n); (*o)->size=n; objects++; return 0; }
#define IDirect3DDevice9_CreateVertexBuffer(d,n,u,f,p,o,z) ((void)(d),make(n,o))
#define IDirect3DDevice9_CreateIndexBuffer(d,n,u,f,p,o,z) make(n,o)
#define IDirect3DDevice9_CreateVertexDeclaration(d,e,o) (*(o)=calloc(1,sizeof(Object)),objects++,(void)(e),0)
static int lock(Buffer *b,UINT a,UINT n,void **p,int f) { if(f) reads++; else uploads++; assert(a+n<=b->size); *p=(char*)b->data+a; return 0; }
#define IDirect3DVertexBuffer9_Lock(b,a,n,p,f) lock(b,a,n,p,f)
#define IDirect3DIndexBuffer9_Lock(b,a,n,p,f) (*(p)=(b)->data,0)
#define IDirect3DVertexBuffer9_Unlock(b) 0
#define IDirect3DIndexBuffer9_Unlock(b) 0
static Object **unit_(Dev *d,int i) { return i?&d->tex:&d->nor; }
#define IDirect3DDevice9_GetTexture(d,i,o) (*(o)=*unit_(d,i),(*(o))->refs++,0)
#define IDirect3DDevice9_SetTexture(d,i,x) (*unit_(d,i)=(x),0)
/* c133 lamp behind the pane, c134 sky in it: the only constants the layer may touch. */
#define IDirect3DDevice9_GetPixelShaderConstantF(d,r,p,n) (assert((r)==133 && (n)==2),memcpy(p,(d)->glass,32),0)
#define IDirect3DDevice9_SetPixelShaderConstantF(d,r,p,n) (assert((r)==133 && (n)==2),memcpy((d)->glass,p,32),0)
static int managed=1;
static int desc(Buffer *b,D3DVERTEXBUFFER_DESC *o) { *o=(D3DVERTEXBUFFER_DESC){b->size,(UINT)managed,8,101}; return 0; }
#define IDirect3DVertexBuffer9_GetDesc(b,o) desc(b,o)
#define IDirect3DIndexBuffer9_GetDesc(b,o) desc(b,o)
static int layout(D3DVERTEXELEMENT9 *e,UINT *n) {
    static const D3DVERTEXELEMENT9 el[]={{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},{0,24,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()};
    memcpy(e,el,sizeof el); *n=7; return 0; }
#define IDirect3DVertexDeclaration9_GetDeclaration(x,e,n) layout(e,n)
#define IDirect3DDevice9_GetPixelShader(d,o) (*(o)=(d)->ps,(d)->ps->refs++,0)
#define IDirect3DDevice9_GetVertexDeclaration(d,o) (*(o)=(d)->decl,(d)->decl->refs++,0)
#define IDirect3DDevice9_GetIndices(d,o) (*(o)=(d)->ib,(d)->ib->refs++,0)
#define IDirect3DDevice9_GetStreamSource(d,i,o,a,s) (*(o)=(d)->vb,*(a)=(d)->ofs,*(s)=(d)->stride,(d)->vb->refs++,0)
#define IDirect3DDevice9_GetStreamSourceFreq(d,i,o) (*(o)=1,0)
#define IDirect3DDevice9_SetVertexDeclaration(d,x) ((d)->decl=(x),0)
#define IDirect3DDevice9_SetIndices(d,x) ((d)->ib=(x),0)
#define IDirect3DDevice9_SetStreamSource(d,i,x,a,s) ((d)->vb=(x),(d)->ofs=(a),(d)->stride=(s),0)
static int planted;
static DWORD faded;
static HRESULT base(Dev *d,int t,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    assert(t==4 && !b && d->stride==28 && nv==2*n);
    assert((mi+nv)*28<=d->vb->size && (s+n*3)*2<=d->ib->size);
    const unsigned short *ix=d->ib->data;
    for(UINT i=0;i<n*3;i++) assert(ix[s+i]>=mi && ix[s+i]<mi+nv);
    for(int i=0;i<8;i++) assert(d->glass[i]==0);      /* no part glows like a pane */
    assert(d->tone[0]==.5f);
    if(mi) { planted++; return 0; }
    assert(!s && state[D3DRS_ALPHABLENDENABLE]==faded && state[D3DRS_STENCILENABLE]==faded);
    assert(state[D3DRS_DEPTHBIAS]==(faded?0xb8d1b717u:0) && state[D3DRS_SLOPESCALEDEPTHBIAS]==(faded?0xbf800000u:0));      /* as the house itself */
    draws++; lastFaces=n; return failDraw?E_FAIL:0; }
#include "../next/houses/window_d9.h"
static Object decl,ps,tex,nor; static Buffer vb,ib;
static Dev dev;
static BYTE vert[64*28]; static SwU16 index_[96];
static UINT count,faces,panes=2,start; static INT baseVertex;
static float away;
static void frame(int n) {
    frameNo++;
    for(int i=0;i<n;i++) {
        placeX=away+(float)i;
        Dev before=dev;
        hwDraw(&dev,baseVertex,0,4,start,panes);
        assert(!memcmp(&before,&dev,sizeof dev));
        assert(!decl.refs && !ps.refs && !tex.refs && !nor.refs && !vb.refs && !ib.refs);
        assert(sw.kind==7 && sw.mode==2 && sw.logged==9 && sw.stats[0].details==5 && sw.stats[0].other==6);
    }
}
static void quad(float x0,float x1,float z0,float z1,float y,float u0,float v0,float u1,float v1) {
    UINT a=count;
    for(int i=0;i<4;i++) {
        BYTE *o=vert+28*count++; int s=i==1||i==2,t=i>1;
        const short w=-200;
        const float step=200*3.81481368e-6f;
        short p[4]={(short)lroundf((s?x1:x0)/step),(short)lroundf(y/step),(short)lroundf((t?z1:z0)/step),w};
        short uv[2]={(short)((s?u1:u0)/(2576.f*16)*32767),(short)((t?v1:v0)/(1288.f*16)*32767)};
        const SwU8 n[4]={127,0,127,127},g[4]={254,127,127,127};
        memcpy(o,p,8); memcpy(o+8,n,4); memcpy(o+12,g,4); memcpy(o+16,uv,4); memset(o+20,200,8);
    }
    const SwU16 q[6]={0,1,2,0,2,3};
    for(int i=0;i<6;i++) index_[faces*3+i]=(SwU16)(a+q[i]);
    faces+=2;
}
int main(void) {
    dev=(Dev){&decl,&ps,&tex,&nor,&vb,&ib,0,28,{.5f,.5f,.5f,0},{3,3,3,3,2,2,2,2}};
    quad(-.5f,.5f,2,3.4f,0,1590,500,1960,1040);
    quad(-3,3,0,5,.02f,1400,1240,1500,1280);
    quad(-.7f,.7f,1.8f,1.95f,-.25f,1400,1240,1500,1280);
    vb.data=vert; vb.size=count*28; ib.data=index_; ib.size=faces*6;
    enabled=0; hwInit(&dev); frame(1); assert(!draws && !reads && !objects);
    enabled=1; hwInit(&dev);
    texKey=1; frame(1); texKey=0x469065ea; stage=1; frame(1); stage=2; pass=0; frame(1); pass=1;
    layered=1; frame(1); layered=0;
    assert(!draws && !reads && hw.n[0][HW_STATE]==1 && hw.n[0][HW_SHADER]==1 && hw.n[0][HW_GATE]==1 && hw.n[0][HW_SEEN]==3 && refusals==1);
    for(int i=0;i<60;i++) frame(1);
    assert(draws>30 && lastFaces>94 && lastFaces<=2*(HW_QUADS+HW_SLATS) && uploads<=49);
    int u=uploads,r=reads; for(int i=0;i<64;i++) frame(1);
    assert(uploads==u && reads-r>=3 && reads-r<=5);         /* cached, checked every 16 frames */
    assert(dev.tone[0]==.5f);
    /* A fading house keeps its shutters, drawn with the blending of the game; any other blending does not. */
    int before=draws;
    DWORD fade[D3DRS_COUNT]={0},plain[D3DRS_COUNT]={0};
    fade[D3DRS_ALPHABLENDENABLE]=fade[D3DRS_STENCILENABLE]=1; fade[D3DRS_SRCBLEND]=D3DBLEND_BLENDFACTOR; fade[D3DRS_DESTBLEND]=D3DBLEND_INVBLENDFACTOR;
    fade[D3DRS_STENCILFAIL]=fade[D3DRS_STENCILZFAIL]=fade[D3DRS_STENCILPASS]=D3DSTENCILOP_KEEP;
    fade[D3DRS_DEPTHBIAS]=0xb8d1b717u; fade[D3DRS_SLOPESCALEDEPTHBIAS]=0xbf800000u;      /* -.0001 and -1: the game never fades without a bias */
    memcpy(state,fade,sizeof state); faded=1; frame(1); assert(draws==before+1 && !memcmp(state,fade,sizeof state));
    fade[D3DRS_SRCBLEND]=D3DBLEND_ONE; memcpy(state,fade,sizeof state); frame(1); assert(draws==before+1);
    fade[D3DRS_SRCBLEND]=D3DBLEND_BLENDFACTOR; fade[D3DRS_STENCILPASS]=3; memcpy(state,fade,sizeof state); frame(1); assert(draws==before+1);
    memcpy(state,plain,sizeof state); state[D3DRS_DEPTHBIAS]=0xb8d1b717u; frame(1); assert(draws==before+1);      /* a bias without the fade: a decal */
    memcpy(state,plain,sizeof state); faded=0;
    eyeY=-34; frame(1); assert(uploads==u+1 && lastFaces<=2*HW_QUADS); int n=draws;
    eyeY=-41; frame(1); assert(draws==n);                   /* faded out completely */
    eyeY=-3; frame(1); assert(draws==n+1);
    pass=0; mirrored=1; frame(1); assert(draws==n+1 && hw.n[0][HW_VIEW]==1); pass=1; mirrored=0;
    /* Streamed geometry: details vanish by the next check. */
    vert[16]^=0x40; for(int i=0;i<18;i++) frame(1);
    assert(hw.changed==1); n=draws; vert[17]^=0x40; frame(4); assert(draws<=n+4);
    vert[16]^=0x40; vert[17]^=0x40;
    hwRelease(); assert(!objects);
    /* Buffers not kept by the runtime, or without a start of the mesh, are left alone. */
    hwInit(&dev); managed=0; for(int i=0;i<30;i++) frame(1);
    assert(hw.n[0][HW_BUFFER] && !hw.meshes); managed=1;
    hwInit(&dev); index_[0]=1; for(int i=0;i<30;i++) frame(1);
    assert(hw.n[0][HW_BUFFER] && !hw.meshes); index_[0]=0;
    /* The same house in the middle of shared buffers gives the same windows. */
    hwInit(&dev); for(int i=0;i<30;i++) frame(1);
    { HwSlot alone=hw.slot[0]; assert(alone.n==1 && !hw.pooled);
      BYTE *v=calloc(1,12+vb.size*3); SwU16 *x=malloc(ib.size*3); Buffer a=vb,c=ib;
      memcpy(v+12+vb.size,vert,vb.size); for(int i=0;i<3;i++) memcpy(x+i*faces*3,index_,ib.size);
      vb.data=v; vb.size=12+vb.size*3; ib.data=x; ib.size*=3; dev.ofs=12; baseVertex=(INT)count; start=faces*3;
      hwInit(&dev); for(int i=0;i<30;i++) frame(1);
      assert(hw.pooled && hw.slot[0].n==1 && !memcmp(alone.w,hw.slot[0].w,sizeof(HwWindow)));
      hwRelease(); vb=a; ib=c; dev.ofs=0; baseVertex=0; start=0; free(v); free(x); }
    hwRelease(); assert(!objects);
    /* Many placements: bounded work per frame, table never overflows. */
    hwInit(&dev);
    for(int i=0;i<700;i++) { r=reads; u=uploads; frame(HW_SLOTS+10); assert(reads-r<=2 && uploads-u<=HW_UPLOADS); }
    assert(hw.n[0][HW_FULL] && hw.meshes==HW_SLOTS);
    /* Another street with the table full: the houses left behind make room at once. */
    away=1000; n=draws; for(int i=0;i<20;i++) frame(1);
    assert(draws>n); away=0;
    /* More houses in view than places, most without any window: every one with windows still gets its parts. */
    hwInit(&dev);
    for(int i=0;i<2500;i++) { r=reads; frameNo++; for(int j=0;j<HW_SLOTS+40;j++) { placeX=(float)j; hwDraw(&dev,0,0,4,j<HW_SLOTS+20?6:0,2); } assert(reads-r<=2); }
    n=draws; for(int j=0;j<HW_SLOTS+40;j++) { placeX=(float)j; hwDraw(&dev,0,0,4,j<HW_SLOTS+20?6:0,2); }
    assert(draws==n+20);
    /* Ten houses that all change size every frame take turns: none waits longer than the ten need. */
    hwInit(&dev); for(int i=0;i<200;i++) frame(10);
    { unsigned char old[10]; int wait[10]={0};
      for(int i=0;i<10;i++) old[i]=hw.slot[i].k[0];
      for(int i=0;i<30;i++) {
          eyeY=-30-.25f*i; u=uploads; frame(10); assert(uploads-u<=HW_UPLOADS);
          for(int j=0;j<10;j++) { if(hw.slot[j].k[0]!=old[j]) wait[j]=0; else wait[j]++; old[j]=hw.slot[j].k[0]; assert(wait[j]<=5); }
      }
      for(int i=0;i<5;i++) frame(10);
      for(int j=1;j<10;j++) assert(abs(hw.slot[j].k[0]-hw.slot[0].k[0])<=8);
      eyeY=-3; }
    /* The mesh being fitted leaves the view: the queue goes on. */
    hwInit(&dev); placeX=0; frame(1); assert(hw.job);
    for(int i=0;i<12;i++) { frameNo++; placeX=5; hwDraw(&dev,0,0,4,0,panes); }
    assert(hw.meshes==1);
    /* Flower boxes: seven in eight, with their own draw. Not without the cloth. */
    planted=0; hwInit(&dev); for(int i=0;i<400;i++) frame(40);
    assert(hw.why.boxes>=30 && hw.why.boxes<hw.meshes && planted);
    planted=0; noFile=1; hwInit(&dev); for(int i=0;i<200;i++) frame(40);
    assert(hw.meshes && !planted); noFile=0;
    /* Another copy of a house in the same place appears at full size. */
    hwInit(&dev); for(int i=0;i<60;i++) frame(1);
    vb.refs=0; Buffer other=vb; dev.vb=&other; for(int i=0;i<4;i++) frame(1);
    { int full=0; for(int i=0;i<HW_SLOTS;i++) if(hw.slot[i].vb==(void*)&other) full=hw.slot[i].k[0]; assert(full==64); }
    dev.vb=&vb;
    /* A far copy decides nothing: bare until the near copy is known, then the same parts, also long after. */
    { SwU16 *x=malloc(1255*6); Buffer coarse=ib,fine=ib; coarse.data=x; coarse.size=1255*6;
      memcpy(x,index_,faces*6); for(UINT i=faces*3;i<1255*3;i++) x[i]=(SwU16)(count-1);
      hwInit(&dev); dev.ib=&coarse; n=draws; for(int i=0;i<60;i++) frame(1);
      assert(draws==n && hw.slot[0].coarse && hw.n[0][HW_FARCOPY]);
      dev.ib=&fine; for(int i=0;i<70;i++) frame(1);
      n=draws; u=uploads; UINT same=lastFaces;
      dev.ib=&coarse; for(int i=0;i<900;i++) frame(1);
      assert(draws==n+900 && uploads==u && lastFaces==same && hw.meshes==1);
      dev.ib=&ib; free(x); }
    /* The report comes without any window too, and every draw is counted once. */
    hwInit(&dev); texKey=1; counts=0; frameNo+=600; frame(1); assert(counts==HW_SKINS); texKey=0x469065ea; frame(1); assert(counts==HW_SKINS);
    for(int i=0;i<90;i++) { eyeY=i<60?-3:-60; frame(3); }
    { unsigned sum=0; for(int i=1;i<HW_ENDS;i++) sum+=hw.n[0][i]; assert(sum==hw.n[0][HW_SEEN] && hw.n[0][HW_DRAWN] && hw.n[0][HW_DISTANT] && hw.n[0][HW_WAIT]); }
    eyeY=-3;
    /* A failed draw restores the state and switches the layer off. */
    hwInit(&dev); for(int i=0;i<30;i++) frame(1);
    failDraw=1; frame(1); n=draws; frame(1); assert(hw.error && reported==1 && draws==n);
    hwRelease(); assert(!objects);
    puts("house state: cache, budget, fade, streaming, restoration OK");
}
