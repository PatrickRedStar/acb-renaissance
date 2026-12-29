/* CPU-only contract test of the actual stream ring and D3D query scheduler.
   The mock does not need Windows headers or a graphics runtime. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t DWORD,UINT,ULONG;
typedef int32_t LONG,BOOL,HRESULT;
typedef uint64_t UINT64,ULONGLONG;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
enum { FALSE=0, TRUE=1, S_OK=0, S_FALSE=1, D3D_OK=0,
       D3DISSUE_END=1, D3DISSUE_BEGIN=2,
       D3DQUERYTYPE_TIMESTAMP=10, D3DQUERYTYPE_TIMESTAMPDISJOINT=11,
       D3DQUERYTYPE_TIMESTAMPFREQ=12 };
typedef int D3DQUERYTYPE;
#define FAILED(x) ((HRESULT)(x)<0)
#define SUCCEEDED(x) ((HRESULT)(x)>=0)
typedef struct { int id; } Dev;
static Dev device={17};
static DWORD current;
static volatile LONG *version;
static unsigned publications;
static int64_t tick=UINT32_MAX-10;
static int QueryPerformanceCounter(LARGE_INTEGER *now) {
    now->QuadPart=++tick;
    return TRUE;
}
static LONG InterlockedExchange(volatile LONG *d,LONG value) {
    LONG old=*d;
    if(d==version) {
        assert((DWORD)value==(DWORD)old+1);
        ++publications;
    }
    *d=value;
    return old;
}
#define STREAM_TIME_TEST
#include "../tools/stream_time.h"
static StreamRing ring;
static void publish(DWORD *dst,const DWORD *src,int n,DWORD seq) {
    assert(n==32 && seq==ring.h[4]+1 && dst==ring.row[seq&4095]);
    memcpy(dst,src,32*sizeof(*src));
    dst[0]=dst[31]=seq;
}

typedef struct {
    D3DQUERYTYPE type;
    DWORD issued,polled;
    int alive,begun,ended,stop,failed_end;
} IDirect3DQuery9;
static struct {
    IDirect3DQuery9 pool[32];
    int create,release,issue,reads,live,stamps;
    int opened,closed,refused;
    int fail_create,fail_issue,fail_read,wait,disjoint,wait_read;
    uint64_t freq,start,end;
} driver;
static HRESULT create_query(void *d,D3DQUERYTYPE type,IDirect3DQuery9 **out) {
    assert(d==&device);
    assert(type==D3DQUERYTYPE_TIMESTAMP || type==D3DQUERYTYPE_TIMESTAMPDISJOINT ||
           type==D3DQUERYTYPE_TIMESTAMPFREQ);
    if(!out) return S_OK;
    *out=NULL;
    if(++driver.create==driver.fail_create) return -1;
    for(unsigned i=0;i<32;i++) if(!driver.pool[i].alive) {
        *out=driver.pool+i;
        **out=(IDirect3DQuery9){.type=type,.alive=1};
        assert(++driver.live<=32);
        return S_OK;
    }
    assert(0 && "more than eight four-query slots");
    return -1;
}
static const struct {
    HRESULT (*CreateQuery)(void *,D3DQUERYTYPE,IDirect3DQuery9 **);
} O={create_query};
static HRESULT IDirect3DQuery9_Issue(IDirect3DQuery9 *q,DWORD flags) {
    assert(q && q->alive);
    tick+=7;
    if(++driver.issue==driver.fail_issue) {
        if(q->type==D3DQUERYTYPE_TIMESTAMPDISJOINT && flags==D3DISSUE_END) {
            assert(q->begun && !q->failed_end);
            q->failed_end=1; driver.refused++;
        }
        return -1;
    }
    if(flags==D3DISSUE_BEGIN) {
        assert(q->type==D3DQUERYTYPE_TIMESTAMPDISJOINT && !q->begun);
        q->begun=1; q->ended=0; driver.opened++;
    } else {
        assert(flags==D3DISSUE_END);
        if(q->type==D3DQUERYTYPE_TIMESTAMPDISJOINT) {
            assert(q->begun); driver.closed++;
        }
        if(q->type==D3DQUERYTYPE_TIMESTAMP) q->stop=driver.stamps++&1;
        q->ended=1; q->begun=0;
    }
    q->issued=current;
    return S_OK;
}
static HRESULT IDirect3DQuery9_GetData(IDirect3DQuery9 *q,void *data,DWORD size,DWORD flags) {
    assert(q && q->alive && q->ended && data && !flags);
    /* No early GPU read and no S_FALSE retry loop in a single frame. */
    assert(current-q->issued>=3 && q->polled!=current);
    q->polled=current;
    tick+=5;
    if(++driver.reads==driver.fail_read) return -1;
    if(driver.wait || driver.reads==driver.wait_read) return S_FALSE;
    if(q->type==D3DQUERYTYPE_TIMESTAMPDISJOINT) {
        BOOL value=driver.disjoint;
        assert(size==sizeof(value)); memcpy(data,&value,size);
    } else {
        uint64_t value=q->type==D3DQUERYTYPE_TIMESTAMPFREQ ? driver.freq :
                       q->stop ? driver.end : driver.start;
        assert(size==sizeof(value)); memcpy(data,&value,size);
    }
    return S_OK;
}
static ULONG IDirect3DQuery9_Release(IDirect3DQuery9 *q) {
    assert(q && q->alive && driver.live>0);
    assert(!q->begun || q->failed_end);
    q->alive=0; driver.release++; driver.live--;
    return 0;
}
#include "../tools/stream_gpu_time.h"

static void fresh(int disabled,int fail_create) {
    sgReset();
    assert(driver.live==0 && driver.opened==driver.closed+driver.refused);
    memset(&driver,0,sizeof(driver));
    memset(&ring,0,sizeof(ring));
    stRing=&ring;
    ring.h[0]=ST_MAGIC; ring.h[1]=ST_VERSION; ring.h[2]=77; ring.h[3]=10000000;
    version=(volatile LONG *)(ring.h+6);
    publications=0;
    driver.freq=10000000;
    driver.start=(1ULL<<48)-8;
    driver.end=driver.start+37500; /* 3.75 ms, crossing the low DWORD */
    driver.fail_create=fail_create;
    current=1;
    sgInit(&device,disabled);
}
static void emit(DWORD frame) {
    DWORD seq=ring.h[4]+1;
    int i=(int)seq&4095;
    StreamStamp *s=stSlots+i;
    stEnqueue(i,1);
    for(int f=11;f<=14;f++) stStep(s,(unsigned)f);
    stBegin(s,1,1);
    for(int f=16;f<=22;f++) stStep(s,(unsigned)f);
    s->status=1; s->source=stChosen=2;
    stEnd(s,frame,0x7300a000u+seq,8192);
    assert(ring.h[4]==seq);
}
static void submit(DWORD frame,int count) {
    current=frame;
    sgBegin(&device,frame,ring.h[4]+1);
    for(int i=0;i<count;i++) emit(frame);
    sgEnd(frame,ring.h[4]);
    assert(!(ring.h[6]&1));
}
static void poll(DWORD frame) {
    int reads=driver.reads;
    current=frame;
    sgPoll(frame);
    assert(driver.reads-reads<=32 && !(ring.h[6]&1));
}
static void result(DWORD seq,DWORD status) {
    DWORD *r=ring.row[seq&4095];
    assert(r[0]==seq && r[31]==seq && r[27]==status);
    assert(r[26]==seq && r[25]>0 && r[25]<=seq);
    assert(r[28]==(status==1?3750000u:0u));
}
static void success(void) {
    fresh(0,0);
    submit(10,3);
    DWORD saved[3][32];
    memcpy(saved,ring.row+1,sizeof(saved));
    assert(!ring.h[6] && !ring.row[3][27]);
    poll(10); poll(11); poll(12);
    assert(!driver.reads);
    driver.wait=1;
    poll(13); poll(14);
    assert(driver.reads && !ring.h[6] && !memcmp(saved,ring.row+1,sizeof(saved)));
    driver.wait=0; poll(15);
    result(3,1);
    assert(ring.h[6]==2 && !memcmp(saved,ring.row+1,2*128+25*4));
    assert(ring.row[3][25]==1 && ring.row[3][29]==5 && ring.row[3][30]>0);
    int reads=driver.reads;
    poll(16);
    assert(driver.reads==reads && ring.h[6]==2);
    for(DWORD f=20;f<120;f++) { submit(f,1); poll(f); }
    poll(120); poll(121); poll(122);
    for(DWORD s=4;s<=103;s++) result(s,1);
    assert(ring.h[6]==202 && publications==202);
}
static void pending(void) {
    fresh(0,0);
    driver.wait_read=4; /* disjoint still unreadable after three successes */
    submit(10,1); poll(13);
    assert(!ring.h[6] && driver.reads==4);
    poll(14); result(1,1);
    assert(ring.row[1][29]==4);
    fresh(0,0);
    submit(10,1); driver.wait=1;
    for(DWORD f=10;f<69;f++) poll(f);
    assert(!ring.h[6]);
    driver.wait=0; poll(69);
    result(1,1);
    assert(ring.row[1][29]==59);
    fresh(0,0);
    driver.wait=1;
    for(DWORD f=10;f<=18;f++) { submit(f,1); poll(f); }
    result(9,3);
    assert(ring.h[6]==2);
    for(DWORD seq=1;seq<=8;seq++) assert(!ring.row[seq][27]);
    sgReset();
    assert(driver.live==0 && ring.h[6]==18);
    for(DWORD seq=1;seq<=8;seq++) result(seq,10);
    result(9,3);
    fresh(0,0);
    submit(20,1); driver.wait=1;
    for(DWORD f=20;f<80;f++) poll(f);
    assert(!ring.h[6]);
    poll(80); poll(81);
    result(1,8);
    assert(ring.h[6]==2 && ring.row[1][29]==60);
    fresh(0,0);
    current=30;
    sgBegin(&device,30,1);
    sgReset();
    assert(!driver.live && driver.closed==1 && !ring.h[6]);
}
static void overwritten(void) {
    fresh(0,0);
    submit(200,1);
    for(int i=0;i<4096;i++) emit(201);
    DWORD saved[32];
    memcpy(saved,ring.row[1],sizeof(saved));
    assert(saved[0]==4097 && saved[31]==4097 && !saved[27]);
    poll(203); sgReset();
    assert(!memcmp(saved,ring.row[1],sizeof(saved)) && !ring.h[6]);
    fresh(0,0);
    submit(UINT32_MAX-1,1);
    poll(UINT32_MAX); poll(0);
    assert(!driver.reads);
    poll(1);
    result(1,1);
    assert(ring.row[1][29]==3);
}
static void errors(void) {
    fresh(1,0); submit(40,1); poll(43); result(1,2);
    assert(!driver.create && !driver.issue && !driver.reads);
    for(int k=1;k<=32;k++) {
        fresh(0,k); submit(40,1); poll(43); result(1,4);
        assert(driver.release==k-1 && !driver.live && !driver.issue && !driver.reads);
    }
    for(int k=1;k<=5;k++) {
        fresh(0,0); driver.fail_issue=k; submit(40,1); poll(43); result(1,5);
        assert(driver.opened==(k>1) && driver.closed+driver.refused==driver.opened);
        assert(driver.refused==(k==5));
        /* Even a failed closing END must retire the timer until reset. */
        int calls=driver.issue;
        submit(44,1); poll(47); result(2,5);
        assert(driver.issue==calls && !driver.reads);
    }
    for(int k=1;k<=4;k++) {
        fresh(0,0); driver.fail_read=k; submit(40,1); poll(43); result(1,6);
        assert(driver.reads==k);
    }
    fresh(0,0); driver.disjoint=1; submit(40,1); poll(43); result(1,7);
    fresh(0,0); driver.freq=0; submit(40,1); poll(43); result(1,9);
    fresh(0,0); driver.end=driver.start-1; submit(40,1); poll(43); result(1,9);
    fresh(0,0); driver.end=driver.start+driver.freq*8; submit(40,1); poll(43); result(1,9);
    fresh(0,0); driver.end=driver.start; submit(40,1); poll(43); result(1,9);
    fresh(0,0);
    current=40; sgBegin(&device,current,1);
    emit(current); sgIncomplete(); emit(current);
    sgEnd(current,2); poll(43);
    result(2,11);
    assert(ring.row[2][25]==1 && !ring.row[1][27] && !driver.reads && driver.closed==1);
    submit(44,1); poll(47); result(3,1);
}
int main(void) {
    success(); pending(); overwritten(); errors();
    sgReset();
    assert(!driver.live && driver.opened==driver.closed+driver.refused);
    puts("PASS asynchronous D3D9 query mocks, ring publication, busy, timeout, reset and failures");
    return 0;
}
