/* Synthetic two-profile test. The Python runner takes the real admission,
   map selection, state, reset and swDraw functions from stone_d9.h. D3D
   resources, scene input, buffer generation and final submission are mocks. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include "stone_mesh.h"
#include "stone_moulding.h"
#include "stone_budget.h"
enum { OLD=1,TRIM=16,TRIM_BIT=65536 };
_Static_assert(SW_KINDS>TRIM && (1u<<TRIM)==TRIM_BIT,"Check 17th material");
static SwU8 plain[SW_SIDE*SW_SIDE],filtered[SW_SIDE*SW_SIDE];
typedef uint32_t DWORD,UINT;
typedef int INT,HRESULT,Dev;
typedef unsigned char BYTE;
typedef int IDirect3DVertexBuffer9,IDirect3DIndexBuffer9;
typedef int IDirect3DVertexShader9,IDirect3DVertexDeclaration9;
enum { D3DFMT_L8=50,D3DPOOL_MANAGED=1,D3DLOCK_READONLY=16 };
enum { CORNICE=13 };
static int partial;
typedef struct { DWORD Format,Pool,Width,Height; } D3DSURFACE_DESC;
typedef struct { BYTE *pBits; int Pitch; } D3DLOCKED_RECT;
typedef struct { int error,reads,locks,unlocks; BYTE data[SW_SIDE][SW_SIDE+16]; } IDirect3DTexture9;
static int frameNo,events,reason,lastKind,submitted,fallbacks;
static unsigned logKey;
static Dev a,b;
static void Log(const char *fmt,...) {
    if(strstr(fmt,"STONE code=14 ")) {
        va_list args;
        va_start(args,fmt);
        assert(va_arg(args,int)==frameNo);
        lastKind=va_arg(args,int); reason=va_arg(args,int); logKey=va_arg(args,DWORD);
        va_end(args);
        events++;
    }
}
static int IDirect3DTexture9_GetLevelDesc(IDirect3DTexture9 *t,int level,D3DSURFACE_DESC *d) {
    assert(level==2); t->reads++;
    *d=(D3DSURFACE_DESC){t->error==2?21:50,1,t->error==3?128:256,256};
    return t->error==1;
}
static int IDirect3DTexture9_LockRect(IDirect3DTexture9 *t,int level,D3DLOCKED_RECT *r,
                                      void *rect,unsigned flags) {
    assert(level==2 && !rect && flags==D3DLOCK_READONLY); t->locks++;
    *r=(D3DLOCKED_RECT){&t->data[0][0],t->error==5?255:SW_SIDE+16};
    return t->error==4;
}
static int IDirect3DTexture9_UnlockRect(IDirect3DTexture9 *t,int level) {
    assert(level==2); t->unlocks++;
    return t->error==6;
}
static int shaderRefs;      /* taken by swVS, must be back to zero after every draw */
#define IDirect3DVertexShader9_Release(t) ((void)(*(t)-=1))
#define IDirect3DVertexDeclaration9_Release(t) ((void)(t))
#define IDirect3DVertexBuffer9_Release(t) ((void)(t))
#define IDirect3DIndexBuffer9_Release(t) ((void)(t))
#define GetEnvironmentVariableA(n,v,len) ((void)(v),0)
#define swTimeInit(n) ((void)0)
#define swTimeClose() ((void)0)
#define ab fabsf
#define sq sqrtf
static int IDirect3DDevice9_GetStreamSource(Dev *d,UINT n,IDirect3DVertexBuffer9 **vb,UINT *ofs,UINT *stride) {
    static IDirect3DVertexBuffer9 one; (void)d;
    assert(!n); *vb=&one; *ofs=0; *stride=24; return 0;
}
#include "actual.h"
static int swPass(Dev *d,SwOld *o) {
    assert(d==sw.dev); o->scale=1;
    o->id.world[0]=1;
    return 1;
}
static int swVS(Dev *d,SwOld *o) { (void)d;shaderRefs++;o->vs=&shaderRefs;sw.lit[o->colored]=1;return 1; }
static int swLayers(Dev *d,SwOld *o) { (void)d;o->uvScale[0]=o->uvScale[1]=1;return 1; }
static int swSource(Dev*d,SwOld *o,INT base,UINT mi,UINT nv,UINT s,UINT faces,SwInput *in) {
    (void)d; assert(!base && !mi && nv==3 && faces==1);
    o->partial=partial;
    in->count=3; in->faces=1;
    for(int j=0;j<3;j++) {
        in->v[j]=(SwVertex){{j==1,j==2,0,1},{.01f*j,.01f*s},1,
                      {127,127,0,255},{254,127,127,255},{0},{255,255,255,255}};
        in->ix[j]=j;
    }
    if(sw.kind==OLD && s==0) o->eye[2]=7.1f; /* resident with low weight */
    return 1;
}
static int swBuild(Dev*d,SwSlot *slot) {
    (void)d;
    assert(sw.kind==TRIM || sw.kind==OLD || sw.kind==CORNICE);
    assert(slot->plan.cornice==(sw.kind==CORNICE && !partial));
    assert(!memcmp(slot->map,sw.kind==TRIM?filtered:plain,sizeof(filtered)));
    slot->tilts=1;
    slot->start=frameNo-20; return 1;
}
static int swSubmit(Dev*d,SwSlot *c,SwOld *o,float w,HRESULT *hr) {
    (void)d; (void)o;
    assert(w>0 && c->input.count==3); *hr=0; submitted++; return 1;
}
#include "draw.h"
static int draw(Dev *d,int kind,IDirect3DTexture9 *tex,int pos) {
    HRESULT hr=999; int before=submitted+fallbacks;
    int hit=swDraw(d,tex,0,0,3,pos,1,swMat[kind].key,&hr);
    assert(!shaderRefs);
    if(!hit){ assert(hr==999); fallbacks++; }
    else assert(!hr);
    assert(before+1==submitted+fallbacks);
    return hit;
}
static void run(int fault,int n) {
    static SwSlot copy[SW_ACTIVE];
    static IDirect3DTexture9 good,bad;
    events=0;
    memset(&good,0,sizeof good); memset(&bad,0,sizeof bad);
    memset(good.data,0xa5,sizeof good.data);
    memset(bad.data,0x5a,sizeof bad.data);
    for(int y=0;y<SW_SIDE;y++) {
        memcpy(good.data[y],plain+y*SW_SIDE,SW_SIDE);
        memset(bad.data[y],0,SW_SIDE);
    }
    bad.data[0][0]=255;
    bad.error=fault;
    frameNo=0;
    swInit(&a);
    /* A scan admits SW_PROBES per frame, then every placement is steady. */
    for(frameNo=1;frameNo<=40;frameNo++) for(int i=0;i<n;i++) {
        int hit=draw(&a,OLD,&good,i);
        if(frameNo>8) assert(hit);
        if(frameNo==1) assert(!hit);
    }
    frameNo=40;
    unsigned drawn=sw.stats[OLD].drawn;
    assert(good.reads==1 && good.unlocks==1);
    assert(sw.drawnKeys==(1u<<OLD) && sw.litKeys==(1u<<OLD));
    /* Supply a nonempty pending set. A rejected candidate must not erase
       the next build reservation, release a buffer or retire a resident. */
    sw.builds.pending=sw.builds.chosen=1u<<(SW_ACTIVE-1);
    sw.builds.age[SW_ACTIVE-1]=7;
    memcpy(copy,sw.slot,sizeof copy);
    SwBuildQueue builds=sw.builds;
    SwStat stat=sw.stats[OLD];
    SwLease busy[SW_ACTIVE];
    memcpy(busy,sw.budget.slot,sizeof busy);
    for(int i=0;i<20;i++) assert(!draw(&a,TRIM,&bad,i));
    assert(sw.badMaps==TRIM_BIT && !sw.error);
    assert(events==1 && lastKind==TRIM && reason==fault && logKey==swMat[TRIM].key);
    assert(sw.seenKeys==(TRIM_BIT|(1u<<OLD)));
    assert(sw.drawnKeys==(1u<<OLD) && sw.litKeys==(1u<<OLD));
    assert(!sw.budget.retire && !sw.budget.confirmed && !sw.budget.promoted);
    assert(!memcmp(copy,sw.slot,sizeof copy) && !memcmp(busy,sw.budget.slot,sizeof busy));
    assert(!memcmp(&stat,sw.stats+OLD,sizeof stat) && !memcmp(&builds,&sw.builds,sizeof builds));
    assert(sw.stats[TRIM].invalid==1 && sw.stats[TRIM].candidate==1);
    assert(!sw.stats[TRIM].pace.n[SW_ADMITTED] && !sw.stats[TRIM].drawn);
    assert(bad.reads==1 && bad.locks==(fault>=4) && bad.unlocks==(fault>=5));
    for(frameNo=41;frameNo<=69;frameNo++){
        assert(!draw(&a,TRIM,&bad,0));
        for(int i=0;i<n;i++) assert(draw(&a,OLD,&good,i));
    }
    assert(events==1 && bad.reads==1 && !sw.error && sw.stats[OLD].drawn==drawn+29*n);
    assert(sw.stats[TRIM].invalid==1 && sw.stats[TRIM].candidate==1);
    swInit(&b);
    assert(!sw.badMaps && !sw.stagedKey && !sw.stats[TRIM].candidate);
    assert(!sw.seenKeys && !sw.drawnKeys && !sw.litKeys && !sw.builds.pending);
    bad.error=0;
    assert(!draw(&a,TRIM,&bad,1) && bad.reads==1); /* old device */
    assert(!draw(&b,TRIM,&bad,1));
    assert(!draw(&b,TRIM,&bad,2)); /* same key, different UV, staged map */
    assert(!draw(&b,OLD,&good,1));  /* change staging key */
    assert(!draw(&b,TRIM,&bad,3)); /* copy from an existing resident */
    assert(sw.stats[TRIM].pace.n[SW_ADMITTED]==1 && !sw.stats[TRIM].drawn);
    frameNo++;
    for(int i=1;i<=3;i++) assert(draw(&b,TRIM,&bad,i));
    assert(sw.drawnKeys==TRIM_BIT && sw.litKeys==TRIM_BIT);
    assert(draw(&b,OLD,&good,1));
    assert(sw.drawnKeys==(TRIM_BIT|(1u<<OLD)) && sw.litKeys==sw.drawnKeys);
    assert(sw.stats[TRIM].drawn==3 && sw.stats[TRIM].pace.n[SW_DRAW]==1);
    assert(!sw.error && !sw.badMaps && events==1 && bad.reads==2 && good.reads==2);
    assert(bad.data[0][0]==255 && !bad.data[0][1] && bad.data[0][SW_SIDE]==0x5a);
    swRelease();
}
static void check_cornice(void) {
    static IDirect3DTexture9 height;
    for(int y=0;y<SW_SIDE;y++) memcpy(height.data[y],plain+y*SW_SIDE,SW_SIDE);
    assert(swClass(0xd584afbcu,0x99ec77c0u)==CORNICE);
    frameNo=0;
    swInit(&a);
    for(frameNo=1;frameNo<=21;frameNo++) assert(draw(&a,CORNICE,&height,0)==(frameNo>1));
    /* Geometry and keys are unchanged. Only the buffer extent changes. */
    for(int i=0;i<8;i++){
        partial=i%4;
        int hits=0;
        for(int j=0;j<20;j++,frameNo++) hits+=draw(&a,CORNICE,&height,0);
        assert(hits>0);
    }
    assert(!sw.error && (sw.stats[CORNICE].details&0x180)==0x80);
    partial=0;
    swRelease();
}
/* Meshes out of use go back, the one still drawn stays, and a wall seen again comes back. */
static void check_idle(void) {
    static IDirect3DTexture9 height; int held=0;
    for(int y=0;y<SW_SIDE;y++) memcpy(height.data[y],plain+y*SW_SIDE,SW_SIDE);
    frameNo=0; swInit(&a);
    for(frameNo=1;frameNo<=40;frameNo++) for(int i=0;i<SW_ACTIVE;i++) draw(&a,OLD,&height,i);
    for(int i=0;i<SW_SLOTS;i++) held+=sw.slot[i].input.count>0;
    assert(held==SW_ACTIVE && !sw.freed);
    for(;frameNo<=40+SW_IDLE;frameNo++) draw(&a,OLD,&height,1);
    assert(!sw.freed);
    draw(&a,OLD,&height,1); held=0;
    for(int i=0;i<SW_SLOTS;i++) held+=sw.slot[i].input.count>0;
    assert(sw.freed==SW_ACTIVE-1 && held==1);
    frameNo++; assert(draw(&a,OLD,&height,1));
    for(int i=0;i<30;i++,frameNo++) draw(&a,OLD,&height,5);
    assert(draw(&a,OLD,&height,5));
    swRelease();
}
int main(void) {
    assert(swClass(0xa1afe833u,0xc28cbda0u)==TRIM);
    assert(swClass(0x37b3f468u,0x0ee03349u)==OLD);
    /* Independent expectation for a single impulse and periodic [1 2 1]
       filtering. The corners expose both wrong wrap and a second pass. */
    for(int y=0;y<SW_SIDE;y++) for(int x=0;x<SW_SIDE;x++)
        plain[y*SW_SIDE+x]=(SwU8)(17*x+79*y+3*x*y);
    for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++)
        filtered[((y+SW_SIDE)%SW_SIDE)*SW_SIDE+(x+SW_SIDE)%SW_SIDE]=16*(x?1:2)*(y?1:2);
    for(int e=1;e<=6;e++){run(e,1);run(e,SW_ACTIVE);}
    check_cornice();
    check_idle();
    printf("PASS 12 map isolation cases, reset, filter once, bit 65536, submitted=%d fallback=%d\n",
           submitted,fallbacks);
    return 0;
}
