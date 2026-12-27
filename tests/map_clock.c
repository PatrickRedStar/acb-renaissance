/* Native CPU-only test of the actual patched load() body. The clock moves
   exclusively inside deterministic fakes. No Win32, D3D, disk or GPU calls. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t DWORD;
typedef int32_t LONG;
typedef unsigned char BYTE;
typedef int32_t HRESULT;
typedef struct { long long QuadPart; } LARGE_INTEGER;
typedef struct { int kind; } Dev;
typedef struct { BYTE image[16]; } IDirect3DTexture9;
typedef struct { LONG Pitch; void *pBits; } D3DLOCKED_RECT;
typedef int HANDLE;
enum { MAX_PATH=260, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, INVALID_HANDLE_VALUE=-1,
       E_FAIL=-1, D3DFMT_L8=50, D3DFMT_DXT1, D3DFMT_DXT3, D3DFMT_DXT5, D3DPOOL_MANAGED };
enum { OK, OPEN_FAIL, READ_FAIL, BAD_HEADER, CREATE_FAIL, LOCK_FAIL,
       UNLOCK_FAIL, BAD_PITCH, SHORT_READ, QPC_FAIL, ALLOC_FAIL };

#define SW_MAP_MAGIC 0x31524253u
typedef struct {DWORD h[16], row[4096][16];} SwTimeRing;
static SwTimeRing dest, *swMapRing=&dest;
static DWORD clock9[16]={[0]=0x39574241u,[2]=42,[3]=1000000,[4]=90,[11]=19};
static const volatile DWORD *swClock=clock9;
static DWORD swRun=42;
static int frameNo=59;
static const char dir[]="C:\\synthetic\\";
static long long timer;
static DWORD file[10];
static int mode, calls, logs, locks, unlocks, released;
static IDirect3DTexture9 fake;
static int QueryPerformanceCounter(LARGE_INTEGER *n) {
    ++calls; n->QuadPart=timer; return mode!=QPC_FAIL || calls!=3;
}
static void InterlockedExchange(LONG *p,LONG val) { memcpy(p,&val,4); }
static int openFake(void) {timer+=11; return mode==OPEN_FAIL ? INVALID_HANDLE_VALUE : 1;}
#define CreateFileA(...) openFake()
#define GetFileSize(...) (timer+=1,40u)
#define HeapAlloc(...) (timer+=3,mode==ALLOC_FAIL?NULL:(BYTE*)file)
#define HeapFree(...) ((void)(timer+=9))
#define CloseHandle(f) do { assert((f)==1); timer+=5; } while(0)
static int readFake(BYTE *p,DWORD *g) {
    timer+=99; assert(p==(BYTE*)file);
    file[0]=mode==BAD_HEADER?0:0x31304448;
    file[1]=file[2]=4; file[3]=D3DFMT_L8; file[4]=2;
    memset(p+20,0xa5,20);
    *g=mode==SHORT_READ?38:40;
    return mode!=READ_FAIL;
}
#define ReadFile(f,b,z,g,o) readFake((b),(g))
static HRESULT create(Dev *d, IDirect3DTexture9 **t) {
    assert(!d); timer+=17;
    if(mode==CREATE_FAIL) return E_FAIL;
    *t=&fake; return 0;
}
#define IDirect3DDevice9_CreateTexture(d,w,y,m,u,f,p,t,h) create((d),(t))
static HRESULT lock(IDirect3DTexture9 *t,DWORD l,D3DLOCKED_RECT *r) {
    assert(t==&fake && l<2); ++locks; timer+=4;
    if(mode==LOCK_FAIL) return E_FAIL;
    r->pBits=t->image; r->Pitch=mode==BAD_PITCH?1:4; return 0;
}
#define IDirect3DTexture9_LockRect(t,l,r,a,b) lock((t),(l),(r))
#define IDirect3DTexture9_UnlockRect(t,l) (timer+=7,++unlocks,mode==UNLOCK_FAIL?E_FAIL:0)
#define IDirect3DTexture9_Release(t) do { ++released; timer+=13; } while(0)
#define Log(...) do { ++logs; timer+=41; } while(0)
#define memcpy(to,from,len) (timer+=2,memcpy((to),(from),(len)))
#include "../next/surfaces/material_load.h"
#undef memcpy
static DWORD *run(int test,const char *path,int success,int publish) {
    mode=test; calls=logs=locks=unlocks=released=0;
    DWORD prev=dest.h[4];
    timer=0xffffffffLL-60;
    IDirect3DTexture9 *t=load(NULL,path);
    assert(!!t==success && logs==1 && dest.h[4]==prev+(DWORD)publish);
    DWORD *r=dest.row[dest.h[4]&4095];
    if(publish) {
        assert(r[0]==dest.h[4] && r[15]==r[0] && r[1]==91 && r[2]==59);
        assert(timer-(0xffffffffLL-60)==r[14]);
        unsigned total=0;
        for(int i=6;i<=12;++i) total+=r[i];
        assert(total<=r[14] && r[12]==41);
    }
    return r;
}
int main(void) {
    dest.h[0]=SW_MAP_MAGIC; dest.h[1]=1; dest.h[2]=42; dest.h[3]=1000000; dest.h[5]=19;
    const char *path="gfx_hd\\w_fc1F7b74.tex";
    DWORD *r=run(OK,path,1,1);
    assert(r[3]==0xfc1f7b74u && r[4]=='w' && r[5]==40 && r[13]==0);
    assert(r[6]==15 && r[7]==99 && r[8]==17 && r[9]==8 && r[10]==12 && r[11]==14);
    assert(r[14]==220 && locks==2 && unlocks==2 && !released);
    assert(run(OPEN_FAIL,path,0,1)[13]==1);
    assert(run(READ_FAIL,path,0,1)[13]==2);
    assert(run(BAD_HEADER,path,0,1)[13]==3);
    assert(run(CREATE_FAIL,path,0,1)[13]==4 && !locks);
    assert(run(LOCK_FAIL,path,0,1)[13]==5 && !unlocks && released==1);
    /* Observe the pre-existing ignored UnlockRect failure without changing the result. */
    assert(run(UNLOCK_FAIL,path,1,1)[13]==5 && unlocks==2 && !released);
    assert(run(BAD_PITCH,path,0,1)[13]==5 && unlocks==1 && released==1);
    assert(run(SHORT_READ,path,0,1)[5]==38);
    assert(run(ALLOC_FAIL,path,0,1)[7]==0);
    run(QPC_FAIL,path,1,0);
    run(OK,"gfx_hd\\w_0.tex",1,0);
    assert(run(OK,"gfx_hd\\\\grit.tex",1,1)[4]=='g');
    assert(run(OK,"gfx_hd\\noise_fire.tex",1,1)[4]=='n');
    assert(run(OK,"gfx_hd\\2024434d.tex",1,1)[4]=='a');
    dest.h[4]=4095;
    assert(run(OK,path,1,1)==dest.row[0]);
    ++clock9[2]; run(OK,path,1,0); --clock9[2];
    ++clock9[11]; run(OK,path,1,0); --clock9[11];
    swMapRing=NULL; run(OK,path,1,0); assert(!calls);
    puts("PASS material load CPU: 7 phases, 2 mips, errors, Log, session, slot and QPC wrap");
    return 0;
}
