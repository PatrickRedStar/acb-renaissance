/* Compile the production upload body (upload.inc) with strict ownership,
   dirty level, padding, rollover, cancellation and driver-error checks. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t DWORD;
typedef int32_t LONG, HRESULT;
typedef uint8_t BYTE;
typedef struct { int pitch_dummy; } IDirect3DDevice9, Dev;
typedef struct { LONG Pitch; void *pBits; } D3DLOCKED_RECT;
typedef struct {
    Dev *device;
    DWORD pool, locks, fresh;
    int locked;
    D3DLOCKED_RECT rect;
    BYTE *data;
} IDirect3DTexture9;
typedef struct {
    void *tex;
    DWORD key, pending, kh, size;
    IDirect3DTexture9 *hd;
    int st;
} Ent;
static struct { DWORD key; Ent *e; void *tex; BYTE *buf; DWORD n; } Q[4096];
enum { D3DFMT_DXT5=0x35545844, D3DFMT_DXT1=0x31545844, D3DFMT_A8R8G8B8=21,
       D3DPOOL_SYSTEMMEM=2, D3DPOOL_DEFAULT=0, D3DERR_INVALIDCALL=-1,
       RP_ON=2, LEVELS=12, LEN=5592452 };
enum { OK, CREATE, DEST, LOCK, UNLOCK, NULL_DATA, SHORT_ROW, UPDATE };
static int fault, rpMode, cs, held, allocated[3], released[3], writes;
static LONG up, rd, qt;
static DWORD usedMB4, nhd, Fi[64], fr9;
static Dev first, other, *td;
static Ent entries[2];
#define max(a,b) ((a)>(b)?(a):(b))
#define __movsd(d,s,n) memcpy((d),(s),4u*(n))
#define HeapFree(h,f,p) free(p)
#define L(...) ((void)0)
static void EnterCriticalSection(int *p) { assert(p==&cs && !cs); cs=1; }
static void LeaveCriticalSection(int *p) { assert(p==&cs && cs); cs=0; }
static int mine(void) { return 0; }
static Ent *find(void *p,int add) { assert(p && add); return 0; }
typedef struct { int active, status; } StreamStamp;
static StreamStamp stSlots[4096];
static struct { DWORD h[32]; } *stRing;
#define stStep(...) ((void)0)
#define stBegin(t,r,d) ((void)(r))
#define stEnd(...) ((void)0)
#define sgIncomplete() abort()
#define sgBegin(...) abort()
#define sgEnd(f,n) ((void)(f))

static HRESULT create(Dev *d,DWORD w,DWORD h,DWORD m,DWORD usage,DWORD f,
                      DWORD pool,IDirect3DTexture9 **out,void *handle) {
    assert(cs && !*out && w==2048 && h==2048 && m==LEVELS && !usage && f==D3DFMT_DXT5 && !handle);
    if (fault==(pool==D3DPOOL_SYSTEMMEM ? CREATE : DEST)) return -1;
    IDirect3DTexture9 *t=calloc(1,sizeof *t);
    assert(t);
    t->pool=pool; t->device=d;
    if (pool==D3DPOOL_SYSTEMMEM) {
        assert(!held);
        held=1;
        t->data=malloc(8208u*512);
        assert(t->data);
    }
    allocated[pool]++;
    *out=t;
    return 0;
}
static void release(IDirect3DTexture9 *t) {
    assert(cs && t && !t->locked);
    if (t->pool==D3DPOOL_SYSTEMMEM) { assert(held); held=0; }
    released[t->pool]++;
    free(t->data);
    free(t);
}
static DWORD blocks(DWORD l) { return max(512u>>l,1u); }
static HRESULT lock_rect(IDirect3DTexture9 *t,DWORD l,D3DLOCKED_RECT *q,void *box,DWORD flags) {
    assert(cs && t->pool==D3DPOOL_SYSTEMMEM && !t->locked && l==t->locks && !box && !flags);
    if (fault==LOCK && l==4) return -1;
    t->locked=1;
    LONG pitch=16*blocks(l)+(l%2 ? 12 : 0);
    memset(t->data,0xCC,(size_t)pitch*blocks(l));
    t->rect=(D3DLOCKED_RECT){pitch,t->data};
    *q=t->rect;
    if (l==4 && fault==NULL_DATA) q->pBits=0;
    if (l==4 && fault==SHORT_ROW) q->Pitch--;
    return 0;
}
static HRESULT unlock_rect(IDirect3DTexture9 *t,DWORD l) {
    assert(cs && t->locked && t->locks==l);
    t->locked=0;
    if (l==4 && (fault==NULL_DATA || fault==SHORT_ROW || fault==UNLOCK))
        return fault==UNLOCK ? -1 : 0;
    DWORD width=16*blocks(l), pitch=t->rect.Pitch;
    const BYTE *p=Q[up&4095].buf+20;
    for (DWORD k=0;k<l;k++) p+=16*blocks(k)*blocks(k);
    for (DWORD row=0;row<blocks(l);row++) {
        const BYTE *dst=t->data+row*pitch;
        assert(!memcmp(dst,p+row*width,width));
        for (DWORD j=width;j<pitch;j++) assert(dst[j]==0xCC);
    }
    t->locks++;
    t->fresh|=1u<<l;
    return 0;
}
static HRESULT update(Dev *d,IDirect3DTexture9 *s,IDirect3DTexture9 *g) {
    assert(cs && s->device==d && g->device==d && s->pool==2 && !g->pool);
    assert(!s->locked && s->locks==LEVELS && s->fresh==(1u<<LEVELS)-1);
    if (fault==UPDATE) return -1;
    s->fresh=0; s->locks=0; writes++;
    return 0;
}
static const struct { __typeof__(&create) CreateTexture; __typeof__(&update) UpdateTexture; } O={create,update};
static const struct {
    __typeof__(&lock_rect) LockRect;
    __typeof__(&unlock_rect) UnlockRect;
    __typeof__(&release) Release;
} OT={lock_rect,unlock_rect,release};

#include "../tools/upload_budget.h"
#include "../tools/adjacent_stage.h"
#include "upload.inc"

static void setup(int disabled) {
    assert(!adj.src && !cs && !held);
    adjDevices=0; rpMode=RP_ON; fault=OK;
    EnterCriticalSection(&cs); adjDevice(disabled); LeaveCriticalSection(&cs);
    up=4095; qt=rd=4097; writes=0;
    nhd=usedMB4=0;
    memset(allocated,0,sizeof allocated);
    memset(released,0,sizeof released);
    memset(stSlots,0,sizeof stSlots);
    for (int j=0;j<2;j++) {
        int i=(up+j)&4095;
        Ent *e=entries+j;
        *e=(Ent){.tex=e,.key=100u+j,.pending=i+1,.st=1};
        Q[i].e=e; Q[i].tex=e; Q[i].key=e->key; Q[i].n=LEN;
        BYTE *b=Q[i].buf=malloc(LEN);
        assert(b);
        DWORD h[]={0x31304448,2048,2048,D3DFMT_DXT5,LEVELS};
        memcpy(b,h,20);
        for (DWORD n=20;n<LEN;n++) b[n]=(BYTE)(n*43u+(n>>11)+j*57);
    }
}
static void finish(int sources,int published) {
    assert(!cs && !held && !adj.src && up==rd && rd==qt && writes==published);
    assert(nhd==(DWORD)published && usedMB4==nhd*(LEN>>18));
    assert(!Q[4095].buf && !Q[0].buf && allocated[2]==sources);
    EnterCriticalSection(&cs);
    for (int j=0;j<2;j++) if (entries[j].hd) release(entries[j].hd);
    LeaveCriticalSection(&cs);
    assert(!memcmp(allocated,released,sizeof allocated));
}
static void drain_first(void) {
    upload(&first);
    assert(up==4096 && entries[0].hd && !entries[1].hd && writes==1);
}
int main(void) {
    setup(0); drain_first();
    assert(held && adj.src && adj.slot==0);
    upload(&first);
    assert(entries[0].hd!=entries[1].hd && allocated[0]==2);
    finish(1,2);
    for (int n=0;n<9;n++) {
        setup(n==0);
        if (n==1) rpMode=0;
        if (n==2) rd--;
        if (n==3) entries[1].pending=2;
        if (n==4) Q[0].n--;
        if (n==5) ((DWORD *)Q[0].buf)[4]--;
        if (n==6) ((DWORD *)Q[0].buf)[3]=D3DFMT_DXT1;
        if (n==7) ((DWORD *)Q[0].buf)[1]=4096;
        if (n==8) ((DWORD *)Q[0].buf)[2]=4096;
        drain_first();
        assert(!held);
        rd=qt; entries[1].pending=1; Q[0].n=LEN; ((DWORD *)Q[0].buf)[4]=LEVELS;
        ((DWORD *)Q[0].buf)[3]=D3DFMT_DXT5;
        ((DWORD *)Q[0].buf)[1]=((DWORD *)Q[0].buf)[2]=2048;
        upload(&first); finish(2,2);
    }
    for (int n=0;n<7;n++) {
        setup(0); drain_first(); assert(held);
        EnterCriticalSection(&cs);
        if (n==0) adjPause(&first,1);
        if (n==1) adjDevice(0);
        if (n==2) adjForget(entries+1);
        if (n==3) adjPause(&first,0);
        if (n==4) entries[1].pending=22;
        if (n==5) entries[1].key++;
        LeaveCriticalSection(&cs);
        if (n==0) { upload(&first); assert(up==4096 && !held); adjLost=0; }
        if (n==1) assert(adjOff);
        if (n<4) assert(!held);
        upload(n==6?&other:&first);
        int stale=n==4 || n==5;
        if (stale) assert(!entries[1].hd);
        finish(stale?1:2,stale?1:2);
    }
    setup(0);
    EnterCriticalSection(&cs);
    adjDevice(0);
    adjPause(&first,1);
    LeaveCriticalSection(&cs);
    upload(&first);
    assert(up==4095 && !held);
    upload(&other);
    assert(up==4096 && !held && adjOff && adjLost==&first);
    upload(&other);
    finish(2,2);
    for (int n=CREATE;n<=UPDATE;n++) {
        setup(0); drain_first();
        if (n==CREATE) { EnterCriticalSection(&cs); adjPause(&first,0); LeaveCriticalSection(&cs); }
        fault=n; upload(&first);
        assert(!entries[1].hd && stSlots[0].status==(n==CREATE?4:n==DEST?5:n==UPDATE?7:6));
        finish(1,1);
    }
    return 0;
}
