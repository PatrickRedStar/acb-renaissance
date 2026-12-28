/* The actual D3D9 block on a fake device: cache, budget, fade, restoration. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned UINT; typedef uint32_t DWORD; typedef int HRESULT,INT;
typedef struct { int refs; } Object;
typedef Object IDirect3DVertexDeclaration9,IDirect3DPixelShader9,IDirect3DBaseTexture9;
typedef struct { int refs; void *data; UINT size; } Buffer;
typedef Buffer IDirect3DVertexBuffer9,IDirect3DIndexBuffer9;
typedef struct { Object *decl,*ps,*tex; Buffer *vb,*ib; UINT ofs,stride; } Dev;
typedef struct { short s,o; unsigned char t,m,u,i; } D3DVERTEXELEMENT9;
#define D3DDECL_END() {255,0,0,0,0,0}
enum { D3DDECLTYPE_SHORT4,D3DDECLTYPE_UBYTE4,D3DDECLTYPE_SHORT2N,D3DDECLTYPE_D3DCOLOR };
enum { D3DDECLUSAGE_POSITION,D3DDECLUSAGE_NORMAL,D3DDECLUSAGE_TANGENT,D3DDECLUSAGE_TEXCOORD,D3DDECLUSAGE_COLOR };
enum { D3DUSAGE_WRITEONLY=8,D3DFMT_INDEX16=101,D3DPOOL_MANAGED=1,D3DPT_TRIANGLELIST=4,E_FAIL=-1 };
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
static int frameNo=100,draws,objects,uploads,reads,failDraw,pass=1,enabled=1,reported;
static UINT lastFaces;
static DWORD texKey=0x469065ea,stage=2;
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
typedef struct { unsigned details; int other; } SwStat;
typedef struct { IDirect3DVertexDeclaration9 *decl; Buffer *vb[2],*ib; UINT ofs[2],stride[2];
    float scale,eye[4]; int colored,partial,program; SwPlace id; } SwOld;
static struct { SwStat stats[1]; int kind,mode,logged; } sw={{{5,6}},7,2,9};
static int layered;
static SwInput wall; static float eyeY=-3,placeX;
static void Log(const char *f,...) { if(strstr(f,"error")) reported++; }
static DWORD HdKey(void *p) { (void)p; return texKey; }
static DWORD samples(void *p) { (void)p; return stage; }
static DWORD GetEnvironmentVariableA(const char *k,char *v,UINT n) {
    assert(!strcmp(k,"ACB_HOUSES") && n==8); v[0]=enabled?'1':'0'; v[1]=0; return 1; }
static int swPass(Dev *d,SwOld *o) {
    (void)d; assert(sw.kind==0 && sw.mode==1 && sw.stats[0].details==~0u);
    const float w[12]={1,0,0,placeX,0,1,0,0,0,0,1,0},e[4]={0,eyeY,3,1};
    memcpy(o->id.world,w,sizeof w); memcpy(o->eye,e,sizeof e); o->scale=1; return pass; }
static int swVS(Dev *d,SwOld *o) { (void)d; o->colored=1; o->program=layered?3:1; return 1; }
static int swSource(Dev *d,SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT n,SwInput *in) {
    (void)d;(void)o;(void)b;(void)mi;(void)nv;(void)s;(void)n; reads++; *in=wall; return 1; }
static void drop(int *r) { assert(*r>0); --*r; }
static void swDrop(SwOld *o) { if(o->decl) drop(&o->decl->refs); if(o->vb[0]) drop(&o->vb[0]->refs); if(o->ib) drop(&o->ib->refs); }
#define FREE(p) (free((p)->data),free(p),objects--)
#define IDirect3DVertexBuffer9_Release(p) FREE(p)
#define IDirect3DIndexBuffer9_Release(p) FREE(p)
#define IDirect3DVertexDeclaration9_Release(p) (free(p),objects--)
#define IDirect3DBaseTexture9_Release(p) drop(&(p)->refs)
#define IDirect3DPixelShader9_Release(p) drop(&(p)->refs)
static HRESULT make(UINT n,Buffer **o) { *o=calloc(1,sizeof **o); (*o)->data=malloc(n); (*o)->size=n; objects++; return 0; }
#define IDirect3DDevice9_CreateVertexBuffer(d,n,u,f,p,o,z) ((void)(d),make(n,o))
#define IDirect3DDevice9_CreateIndexBuffer(d,n,u,f,p,o,z) make(n,o)
#define IDirect3DDevice9_CreateVertexDeclaration(d,e,o) (*(o)=calloc(1,sizeof(Object)),objects++,(void)(e),0)
#define IDirect3DVertexBuffer9_Lock(b,a,n,p,f) (uploads++,*(p)=(b)->data,0)
#define IDirect3DIndexBuffer9_Lock(b,a,n,p,f) (*(p)=(b)->data,0)
#define IDirect3DVertexBuffer9_Unlock(b) 0
#define IDirect3DIndexBuffer9_Unlock(b) 0
#define IDirect3DDevice9_GetTexture(d,i,o) (*(o)=(d)->tex,(d)->tex->refs++,0)
#define IDirect3DDevice9_GetPixelShader(d,o) (*(o)=(d)->ps,(d)->ps->refs++,0)
#define IDirect3DDevice9_GetVertexDeclaration(d,o) (*(o)=(d)->decl,(d)->decl->refs++,0)
#define IDirect3DDevice9_GetIndices(d,o) (*(o)=(d)->ib,(d)->ib->refs++,0)
#define IDirect3DDevice9_GetStreamSource(d,i,o,a,s) (*(o)=(d)->vb,*(a)=(d)->ofs,*(s)=(d)->stride,(d)->vb->refs++,0)
#define IDirect3DDevice9_GetStreamSourceFreq(d,i,o) (*(o)=1,0)
#define IDirect3DDevice9_SetVertexDeclaration(d,x) ((d)->decl=(x),0)
#define IDirect3DDevice9_SetIndices(d,x) ((d)->ib=(x),0)
#define IDirect3DDevice9_SetStreamSource(d,i,x,a,s) ((d)->vb=(x),(d)->ofs=(a),(d)->stride=(s),0)
static HRESULT base(Dev *d,int t,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    assert(t==4 && !b && !mi && !s && d->stride==28 && nv==2*n);
    assert(nv*28<=d->vb->size && n*6<=d->ib->size);
    const unsigned short *ix=d->ib->data;
    for(UINT i=0;i<n*3;i++) assert(ix[i]<nv);
    draws++; lastFaces=n; return failDraw?E_FAIL:0; }
#include "../next/houses/window_d9.h"
static Object decl,ps,tex; static Buffer vb,ib;
static Dev dev;
static void frame(int count) {
    frameNo++;
    for(int i=0;i<count;i++) {
        placeX=(float)i;
        Dev before=dev;
        hwDraw(&dev,0,0,wall.count,0,wall.faces);
        assert(!memcmp(&before,&dev,sizeof dev));
        assert(!decl.refs && !ps.refs && !tex.refs && !vb.refs && !ib.refs);
        assert(sw.kind==7 && sw.mode==2 && sw.logged==9 && sw.stats[0].details==5 && sw.stats[0].other==6);
    }
}
static void quad(float x0,float x1,float z0,float z1,float u0,float v0,float u1,float v1) {
    unsigned a=wall.count;
    for(int i=0;i<4;i++) {
        SwVertex *v=wall.v+wall.count++; int s=i==1||i==2,t=i>1;
        v->p[0]=s?x1:x0; v->p[2]=t?z1:z0; v->p[3]=1; v->light=.5f;
        v->uv[0]=(s?u1:u0)/(2576.f*16); v->uv[1]=(t?v1:v0)/(1288.f*16);
        const SwU8 n[4]={127,0,127,127},g[4]={254,127,127,127};
        memcpy(v->normal,n,4); memcpy(v->tangent,g,4);
    }
    const SwU16 q[6]={0,1,2,0,2,3};
    for(int i=0;i<6;i++) wall.ix[wall.faces*3+i]=(SwU16)(a+q[i]);
    wall.faces+=2;
}
int main(void) {
    dev=(Dev){&decl,&ps,&tex,&vb,&ib,64,32};
    quad(-.98f,.98f,1.7f,3.8f,1579,423,1971,3);
    enabled=0; hwInit(&dev); frame(1); assert(!draws && !reads && !objects);
    enabled=1; hwInit(&dev);
    texKey=1; frame(1); texKey=HW_KEY; stage=1; frame(1); stage=2; pass=0; frame(1); pass=1;
    layered=1; frame(1); layered=0;
    assert(!draws && !reads && hw.state==1 && hw.shader==1);
    for(int i=0;i<40;i++) frame(1);
    assert(draws>30 && lastFaces==94 && uploads<=20);
    int u=uploads,r=reads; for(int i=0;i<64;i++) frame(1);
    assert(uploads==u && reads-r>=3 && reads-r<=5);         /* cached, checked every 16 frames */
    eyeY=-34; frame(1); assert(uploads==u+1); int n=draws;
    eyeY=-41; frame(1); assert(draws==n);                   /* faded out completely */
    eyeY=-3; frame(1); assert(draws==n+1);
    /* Streamed geometry: details vanish by the next check. */
    wall.v[0].uv[0]=.9f; for(int i=0;i<18;i++) frame(1);
    assert(hw.changed==1); n=draws; frame(1); assert(draws==n);
    wall.v[0].uv[0]=1579/(2576.f*16);
    hwRelease(); assert(!objects);
    /* Many placements: bounded work per frame, table never overflows. */
    hwInit(&dev);
    for(int i=0;i<200;i++) { r=reads; u=uploads; frame(60); assert(reads-r<=2 && uploads-u<=HW_UPLOADS); }
    assert(hw.full && hw.meshes==HW_SLOTS);
    /* The mesh being fitted leaves the view: the queue goes on. */
    hwInit(&dev); placeX=0; frame(1); assert(hw.job);
    for(int i=0;i<8;i++) { frameNo++; placeX=5; hwDraw(&dev,0,0,wall.count,0,wall.faces); }
    assert(hw.meshes==1);
    /* A failed draw restores the state and switches the layer off. */
    hwInit(&dev); for(int i=0;i<30;i++) frame(1);
    failDraw=1; frame(1); n=draws; frame(1); assert(hw.error && reported==1 && draws==n);
    hwRelease(); assert(!objects);
    puts("house state: cache, budget, fade, streaming, restoration OK");
}
