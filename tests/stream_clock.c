/* Synthetic monotonic ticks, including a rollover while sleeping on the reader. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
static int ok, calls;
static int64_t tick;
static int QueryPerformanceCounter(LARGE_INTEGER *now) {
    ++calls;
    now->QuadPart=tick;
    return ok;
}
static void InterlockedExchange(volatile LONG *d,LONG n) { *d=n; }
#define STREAM_TIME_TEST
#include "../tools/stream_time.h"
#include "../tools/upload_budget.h"
static StreamRing ring;
static void publish(DWORD *dst,const DWORD *src,int n,DWORD tag) {
    assert(n==32 && tag==ring.h[4]+1);
    memcpy(dst,src,128);
    dst[0]=dst[31]=tag;
}
static void request(DWORD k) {
    int i=(int)(k&4095);
    StreamStamp *s=stSlots+i;
    stEnqueue(i,6);
    for(int f=11;f<=14;f++) { tick+=f; stStep(s,f); }
    stChosen=2;
    s->source=stChosen;
    tick+=15;
    stBegin(s,3,6);
    for(int f=16;f<=22;f++) { tick+=f; stStep(s,f); }
    tick+=2;
    stStep(s,0);
    for(int f=19;f<=21;f++) { tick+=f; stStep(s,f); }
    tick+=59;
    stStep(s,ST_RELEASE_SYSTEM);
    tick+=4;
    stStep(s,0);
    tick+=37;
    stStep(s,ST_HEAP_FREE);
    s->status=1;
    tick+=3;
    stEnd(s,k,k+11,2048);
}
int main(void) {
    const DWORD limit=8u<<20;
    assert(!stDefer(0,22369668) && !stDefer(1,0) && !stDefer(1,limit-1));
    assert(stDefer(1,limit) && stDefer(5592452,5592452));
    assert(stDefer(5592452,22369668) && stDefer(limit-1,UINT32_MAX));
    /* A large head must never permanently block a small, ready follower. */
    const DWORD sizes[]={1,limit-1,limit,limit+1,0,5592452,5592452,22369668,16,24};
    const DWORD totals[]={limit,limit,limit+1,5592452,5592452,22369668,40};
    unsigned next=0;
    for(unsigned i=0;i<sizeof(totals)/sizeof(*totals);i++) {
        DWORD sum=0;
        while(next<sizeof(sizes)/sizeof(*sizes) && sum<limit && !stDefer(sum,sizes[next]))
            sum+=sizes[next++];
        assert(sum==totals[i]);
    }
    assert(next==sizeof(sizes)/sizeof(*sizes));
    assert(sizeof(StreamRing)==524416);
    request(1);
    assert(!calls);
    stRing=&ring;
    request(1);
    assert(calls==1 && !ring.h[4]);
    ok=1;
    tick=UINT32_MAX-5;
    for(DWORD k=1;k<=9000;k++) {
        request(k);
        DWORD *p=ring.row[k&4095];
        assert(ring.h[4]==k && p[0]==k && p[31]==k);
        assert(p[1]==k && p[2]==k+1 && p[3]==k+11 && p[4]==2048);
        assert(p[5]==1 && p[6]==2 && p[7]==59 && p[8]==6 && p[9]==6 && p[10]==3);
        for(DWORD f=11;f<=22;f++) assert(p[f]==f*(1+(f>=19 && f<=21)));
        assert(p[24]==298 && p[23]==37 && !p[30]);
    }
    assert(ring.row[0][31]==8192);
    StreamStamp *s=stSlots;
    for (int kind=0;kind<9;kind++) {
        stEnqueue(0,1);
        stBegin(s,1,1);
        if (!kind) ok=0;
        if (kind==1) tick--;
        if (kind==2) tick+=(1LL<<32);
        if (kind==3) { tick+=UINT32_MAX; stStep(s,20); ++tick; }
        if (kind==4) { tick+=UINT32_MAX; stStep(s,20); ++tick; stStep(s,20); }
        if (kind==5 || kind==6) {
            unsigned field=kind==5 ? ST_RELEASE_SYSTEM : ST_HEAP_FREE;
            tick+=UINT32_MAX; stStep(s,field); ++tick; stStep(s,field);
            assert(!s->active);
        }
        if (kind==7 || kind==8) stStep(s,kind==7 ? 10 : 24);
        stEnd(s,9001,1,2048);
        assert(ring.h[4]==9000);
        ok=1;
    }
    puts("PASS 9000 HD queue events, disabled clock, QPC wrap and invalid deltas");
    return 0;
}
