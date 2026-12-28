/* The holds block on a fake device: list, recognition, bias, blend, restoration. Synthetic data only. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned UINT; typedef uint32_t DWORD; typedef int64_t INT64; typedef int HRESULT,INT,BOOL; typedef unsigned char BYTE;
typedef struct { int refs; } Object;
typedef Object IDirect3DVertexDeclaration9,IDirect3DPixelShader9;
typedef struct { int refs; void *data; UINT size; } Buffer;
typedef struct { UINT Size,Pool,Usage; int Format; } D3DVERTEXBUFFER_DESC,D3DINDEXBUFFER_DESC;
typedef Buffer IDirect3DVertexBuffer9,IDirect3DIndexBuffer9;
typedef int D3DRENDERSTATETYPE;
typedef struct { Object *decl,*ps; Buffer *vb,*ib; UINT ofs,stride; float c2[8],p0[4]; DWORD rs[16]; } Dev;
typedef struct { short Stream,Offset; unsigned char Type,Method,Usage,UsageIndex; } D3DVERTEXELEMENT9;
#define MAXD3DDECLLENGTH 64
#define MAX_PATH 260
#define TRUE 1
#define FALSE 0
enum { D3DLOCK_READONLY=16,D3DLOCK_NOOVERWRITE=4096,D3DUSAGE_DYNAMIC=512,D3DUSAGE_WRITEONLY=8,D3DFMT_INDEX16=101,D3DPOOL_MANAGED=1,D3DPT_TRIANGLELIST=4,E_FAIL=-1 };
#define D3DDECL_END() {255,0,0,0,0,0}
enum { D3DDECLTYPE_SHORT4,D3DDECLTYPE_UBYTE4,D3DDECLTYPE_SHORT2N,D3DDECLTYPE_D3DCOLOR };
enum { D3DDECLUSAGE_POSITION,D3DDECLUSAGE_NORMAL,D3DDECLUSAGE_TANGENT,D3DDECLUSAGE_TEXCOORD,D3DDECLUSAGE_COLOR };
enum { D3DRS_ALPHABLENDENABLE,D3DRS_BLENDOP,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,
    D3DRS_COLORWRITEENABLE,D3DRS_COLORWRITEENABLE1,D3DRS_CULLMODE,D3DRS_STENCILENABLE,
    D3DRS_DEPTHBIAS,D3DRS_BLENDFACTOR };
enum { D3DBLENDOP_ADD=1,D3DBLEND_SRCCOLOR=3,D3DBLEND_DESTCOLOR=9,D3DBLEND_BLENDFACTOR=14,D3DCMP_LESSEQUAL=4,D3DCULL_NONE=1 };
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
static int frameNo=100,draws,objects,reads,fail,pass=1,reported,managed=1;
static const char *env="1";
static float eyeY=-3;
static BYTE list[4096]; static DWORD listed; static int present=1;
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
typedef struct { IDirect3DVertexDeclaration9 *decl; Buffer *vb[2],*ib; UINT ofs[2],stride[2]; float scale,eye[4]; int program; SwPlace id; } SwOld;
typedef struct { int n; } HwQuiet;
static int quiet_;
static void hwQuiet(HwQuiet *q) { q->n=7; quiet_++; }
static void hwLoud(const HwQuiet *q) { assert(q->n==7); quiet_--; }
static DWORD tick=5000; static int lines,foreign_,lost_;
#define GetTickCount() tick
#include <stdarg.h>
static void Log(const char *f,...) { va_list a; va_start(a,f); if(strstr(f,"error")) reported++; if(strstr(f,"foreign faces")) foreign_++; if(strstr(f,"lost faces")) lost_++; if(strstr(f,"count")) { lines++; (void)va_arg(a,int); } va_end(a); }
static DWORD GetEnvironmentVariableA(const char *k,char *v,UINT n) { assert(!strcmp(k,"ACB_HOLDS") && n==8); if(!env) return 0; strcpy(v,env); return (DWORD)strlen(env); }
static const char dir[]="x\\";
typedef FILE *HANDLE;
enum { GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING };
#define INVALID_HANDLE_VALUE ((HANDLE)0)
static HANDLE CreateFileA(const char *p,int a,int b,void *c,int e,int f,void *g) { (void)a;(void)b;(void)c;(void)e;(void)f;(void)g; assert(!strcmp(p,"x\\gfx_r01\\holds.bin")); return present?stdin:0; }
#define GetFileSize(f,z) listed
#define ReadFile(f,b,n,g,z) (memcpy(b,list,n),*(g)=(n),1)
#define CloseHandle(f) (void)(f)
#define GetProcessHeap() 0
static void *HeapAlloc(int h,int z,DWORD n) { (void)h;(void)z; objects++; return malloc(n); }
#define HeapFree(h,z,p) (free(p),objects--)
static int swPass(Dev *d,SwOld *o) { (void)d; const float e[4]={0,eyeY,3,1}; memcpy(o->eye,e,sizeof e); o->scale=1; return pass && !d->rs[D3DRS_DEPTHBIAS]; }
/* The guard of the houses layer, tested in house_state.c: the bias of a fading house does not count. */
static int hwPass(Dev *d,SwOld *o) { Dev q=*d; if(q.rs[D3DRS_ALPHABLENDENABLE] && q.rs[D3DRS_SRCBLEND]==D3DBLEND_BLENDFACTOR) q.rs[D3DRS_DEPTHBIAS]=0; return swPass(&q,o); }
static int swVS(Dev *d,SwOld *o) { (void)d;(void)o; return 1; }
static void drop(int *r) { assert(*r>0); --*r; }
static void swDrop(SwOld *o) { if(o->decl) drop(&o->decl->refs); if(o->vb[0]) drop(&o->vb[0]->refs); if(o->ib) drop(&o->ib->refs); }
#define FREE(p) (free((p)->data),free(p),objects--)
#define IDirect3DVertexBuffer9_Release(p) FREE(p)
#define IDirect3DIndexBuffer9_Release(p) FREE(p)
#define IDirect3DVertexDeclaration9_Release(p) (free(p),objects--)
static Object ps;
static void psRelease(Object *p) { if(p==&ps) drop(&p->refs); else { free(p); objects--; } }
#define IDirect3DPixelShader9_Release(p) psRelease(p)
static HRESULT make(UINT n,Buffer **o) { *o=calloc(1,sizeof **o); (*o)->data=malloc(n); (*o)->size=n; objects++; return 0; }
#define IDirect3DDevice9_CreateVertexBuffer(d,n,u,f,p,o,z) ((void)(d),make(n,o))
#define IDirect3DDevice9_CreateIndexBuffer(d,n,u,f,p,o,z) make(n,o)
#define IDirect3DDevice9_CreateVertexDeclaration(d,e,o) (*(o)=calloc(1,sizeof(Object)),objects++,(void)(e),0)
#define IDirect3DDevice9_CreatePixelShader(d,c,o) (*(o)=calloc(1,sizeof(Object)),objects++,(void)(c),0)
static int lock(Buffer *b,UINT a,UINT n,void **p,int f) { if(f) reads++; assert((!f && !n) || a+n<=b->size); *p=(char*)b->data+a; return 0; }
#define IDirect3DVertexBuffer9_Lock(b,a,n,p,f) lock(b,a,n,p,f)
#define IDirect3DIndexBuffer9_Lock(b,a,n,p,f) lock(b,a,n,p,f)
#define IDirect3DVertexBuffer9_Unlock(b) 0
#define IDirect3DIndexBuffer9_Unlock(b) 0
static int desc(Buffer *b,D3DVERTEXBUFFER_DESC *o) { *o=(D3DVERTEXBUFFER_DESC){b->size,(UINT)managed,8,101}; return 0; }
#define IDirect3DVertexBuffer9_GetDesc(b,o) desc(b,o)
#define IDirect3DIndexBuffer9_GetDesc(b,o) desc(b,o)
static int layout(D3DVERTEXELEMENT9 *e,UINT *n) { static const D3DVERTEXELEMENT9 el[]={{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},D3DDECL_END()}; memcpy(e,el,sizeof el); *n=3; return 0; }
#define IDirect3DVertexDeclaration9_GetDeclaration(x,e,n) ((void)(x),layout(e,n))
#define IDirect3DDevice9_GetPixelShader(d,o) (*(o)=(d)->ps,(d)->ps->refs++,0)
#define baseSP(d,x) ((d)->ps=(x),0)
#define IDirect3DDevice9_GetVertexDeclaration(d,o) (*(o)=(d)->decl,(d)->decl->refs++,0)
#define IDirect3DDevice9_GetIndices(d,o) (*(o)=(d)->ib,(d)->ib->refs++,0)
#define IDirect3DDevice9_GetStreamSource(d,i,o,a,s) (*(o)=(d)->vb,*(a)=(d)->ofs,*(s)=(d)->stride,(d)->vb->refs++,0)
#define IDirect3DDevice9_GetStreamSourceFreq(d,i,o) (*(o)=1,0)
#define IDirect3DDevice9_SetVertexDeclaration(d,x) ((d)->decl=(x),0)
#define IDirect3DDevice9_SetIndices(d,x) ((d)->ib=(x),0)
#define IDirect3DDevice9_SetStreamSource(d,i,x,a,s) ((d)->vb=(x),(d)->ofs=(a),(d)->stride=(s),0)
#define IDirect3DDevice9_GetVertexShaderConstantF(d,r,p,n) (assert((r)==2 && (n)==2),memcpy(p,(d)->c2,32),0)
#define IDirect3DDevice9_SetVertexShaderConstantF(d,r,p,n) (assert((r)==2 && (n)==1),memcpy((d)->c2,p,16),0)
#define IDirect3DDevice9_GetPixelShaderConstantF(d,r,p,n) (assert(!(r) && (n)==1),memcpy(p,(d)->p0,16),0)
#define IDirect3DDevice9_SetPixelShaderConstantF(d,r,p,n) (assert(!(r) && (n)==1),memcpy((d)->p0,p,16),0)
#define IDirect3DDevice9_GetRenderState(d,k,o) (*(o)=(d)->rs[k],0)
#define IDirect3DDevice9_SetRenderState(d,k,v) ((d)->rs[k]=(v),0)
static float weight; static DWORD bias;
static HRESULT base(Dev *d,int t,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    assert(t==4 && !b && !mi && !s && nv==4 && n==2 && d->stride==28 && nv*28==d->vb->size);
    /* 2*source*target, colour only, no depth or second target. */
    assert(d->rs[D3DRS_ALPHABLENDENABLE] && d->rs[D3DRS_SRCBLEND]==9 && d->rs[D3DRS_DESTBLEND]==3 && !d->rs[D3DRS_ZWRITEENABLE] && !d->rs[D3DRS_COLORWRITEENABLE1] && d->rs[D3DRS_COLORWRITEENABLE]==7);
    /* Depth at 10 m equals the plain depth 8 cm closer. */
    float w=10,z=d->c2[1]/d->c2[5]*w+d->c2[3]-d->c2[1]/d->c2[5]*d->c2[7],near_=1.0001f-.1f*1.008f/w;
    assert(fabsf(z/w-near_)<1e-5f);
    short p[4]; memcpy(p,d->vb->data,8); assert(p[0]==11 && p[3]==44);
    assert(d->rs[D3DRS_DEPTHBIAS]==bias);
    draws++; weight=d->p0[0]; return fail?E_FAIL:0; }
#include "../next/holds/holds_d9.h"
static Object decl; static Buffer vb,ib; static Dev dev;
static short vert[4*2100]; static SwU16 ix[]={9,9,9, 2,3,4, 2,4,5};
static INT bv=0; static UINT mi=2;
static DWORD hash_(void) { DWORD h=0,w[2]; for(int i=3;i<9;i++) { memcpy(w,vert+4*(ix[i]+bv),8); h=h*0x01000193u+w[0]; h=h*0x01000193u+w[1]; } return h; }
static void build(DWORD hash) {
    DWORD h[4]={0x48424341u,3,2,8}; HoEntry e[2]={{hash,2,4,4,1,3,{-1,0,2},{1,0,3}},{hash,7,9,0,1,1,{0,0,0},{1,1,1}}}; HoPoint p[8]={0}; p[4]=(HoPoint){{11,22,33,44},{0,0}};
    memcpy(list,h,16); memcpy(list+16,e,96); memcpy(list+112,p,96); listed=208; }
static void frame(int n) { for(int i=0;i<n;i++) { frameNo++; Dev old=dev; hoDraw(&dev,bv,mi,4,3,2); assert(!memcmp(&old,&dev,sizeof dev)); assert(!decl.refs && !ps.refs && !vb.refs && !ib.refs && !quiet_); } }
int main(void) {
    int n;
    for(int i=0;i<24;i++) vert[i]=(short)(i*37);
    vb=(Buffer){0,vert,sizeof vert}; ib=(Buffer){0,ix,sizeof ix};
    dev=(Dev){&decl,&ps,&vb,&ib,0,8,{0,1.0001f,0,-.1f-1.0001f*eyeY*0,0,1,0,0},{5,6,7,8},{0,1,2,1,0,1,4,15,15,3,1}};
    build(hash_());
    env="0"; hoInit(&dev); frame(2); assert(!draws && !objects);
    env=0; present=0; hoInit(&dev); frame(2); assert(!ho.on && !draws && !objects); present=1;
    hoInit(&dev); assert(ho.on); frame(1); assert(draws==1 && weight>0 && weight<.1f); frame(29); assert(draws==30 && weight==1 && ho.n.houses==1 && ho.n.edges==3 && ho.n.drawn==30 && reads==2 && !lines);
    tick+=9999; frame(1); assert(!lines); tick++; frame(1); assert(lines==1 && !ho.n.drawn); frame(1); assert(ho.n.houses==1 && ho.n.drawn==1); draws=3;
    pass=0; frame(1); assert(draws==3 && ho.n.state==1 && !lost_); tick+=10000; frame(1); assert(!lost_); tick+=10000; frame(1); assert(lost_==1); pass=1;
    eyeY=-25; frame(1); assert(draws==4 && fabsf(weight-1.4f)<1e-4f); eyeY=-40; frame(1); assert(weight>0 && weight<1); eyeY=-46; frame(1); assert(draws==5 && ho.n.distant==1); eyeY=-3;
    /* A house fades in by the blend factor with a depth bias. Its edges get as strong as it is, with the same bias. */
    { DWORD plain[16]; memcpy(plain,dev.rs,sizeof plain); n=draws; dev.rs[D3DRS_ALPHABLENDENABLE]=1; dev.rs[D3DRS_SRCBLEND]=D3DBLEND_BLENDFACTOR; dev.rs[D3DRS_DESTBLEND]=15; dev.rs[D3DRS_DEPTHBIAS]=bias=0xb8d1b717u;
      for(DWORD f=0;f<=255;f+=51) { dev.rs[D3DRS_BLENDFACTOR]=f*0x01010101u; frame(1); assert(fabsf(weight-(float)f/255)<1e-4f); } assert(draws==n+6);
      dev.rs[D3DRS_ALPHABLENDENABLE]=0; frame(1); assert(draws==n+6);      /* a bias alone is another pass */
      memcpy(dev.rs,plain,sizeof plain); bias=0; frame(1); assert(draws==n+7 && weight==1); }
    { unsigned c=ho.n.calls,q=reads; hoDraw(&dev,bv,mi,4,3,1); hoDraw(&dev,bv,mi,5,3,2); assert(ho.n.calls==c && reads==(int)q); }         /* another shape costs nothing */
    vert[4*3]++; frame(70); assert(ho.n.changed==1 && ho.n.foreign && foreign_==1); n=draws; frame(5); assert(draws==n); vert[4*3]--;   /* other content: silent */
    frame(700); assert(draws>n);                            /* and back */
    /* One failed read must not take the edges away. */
    managed=0; n=draws; { unsigned u=ho.n.unread; frame(70); assert(draws==n+70 && ho.n.unread>u && weight==1); } managed=1;
    /* A crowded street: many other submeshes of the listed shape come first in every frame. */
    hoInit(&dev); n=draws; for(int j=0;j<300;j++) { frameNo++; for(int i=1;i<=400;i++) hoDraw(&dev,bv+5*i,mi,4,3,2); frameNo--; frame(1); if(j==210) n=draws; }
    assert(!ho.n.full && draws==n+89 && weight==1);
    /* 140 known submeshes use up both reads of every frame for their checks. A new one, drawn last, must not wait for them,
       and with 118 of them, the most seen in play, every one is still checked. */
    for(int i=0;i<=140;i++) memcpy(vert+4*(mi+400+4*i),vert+4*mi,32);
    for(int many=118;many<=140;many+=22) {
        hoInit(&dev);
        for(int j=0;j<400;j++) { frameNo++; for(int i=0;i<many;i++) hoDraw(&dev,bv+400+4*i,mi,4,3,2); if(j>=390) { n=draws; hoDraw(&dev,bv+400+4*many,mi,4,3,2); } }
        assert(draws==n+1);
        for(int j=0;j<200;j++) { frameNo++; for(int i=0;i<=many;i++) hoDraw(&dev,bv+400+4*i,mi,4,3,2); }
        int late=0; for(int i=0;i<HO_SLOTS;i++) late+=ho.slot[i].state==2 && ho.frame-ho.slot[i].checked>HO_CHECK+5;
        assert(many>120 || !late);
    }
    managed=0; hoInit(&dev); n=draws; frame(3); assert(draws==n && ho.n.unread==1); managed=1;
    ix[8]=6; hoInit(&dev); frame(3); assert(draws==n); ix[8]=5;                 /* index outside the declared vertices */
    dev.c2[0]=.5f; hoInit(&dev); frame(1); assert(draws==n && ho.n.state==1); dev.c2[0]=0;      /* oblique clip plane */
    /* Damaged lists. */
    for(DWORD at=0;at<112;at+=4) { build(hash_()); DWORD x=0xffffffffu; memcpy(list+at,&x,4); hoInit(&dev); frame(1); }
    build(hash_()); listed-=12; hoInit(&dev); assert(!ho.on); build(hash_());
    n=draws; fail=1; hoInit(&dev); reported=0; frame(2); assert(draws==n+1 && ho.error && reported==1);
    hoRelease(); assert(!objects);
    puts("holds state: list, recognition, depth, blend, restoration OK");
}
