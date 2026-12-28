/* Per-request CPU timings for the HD proxy. No driver queries, extra locks,
   allocation or file I/O in the queue, reader or upload paths. One clock
   passes with the same slot through semaphore -> rd -> up. */
#define ST_MAGIC 0x31544253u
typedef struct { DWORD h[32], row[4096][32]; } StreamRing;
typedef struct {
    unsigned long long last, start;
    DWORD ticks[12], queued, depth, ready, source, status;
    int active;
} StreamStamp;
static StreamRing *stRing;
static StreamStamp stSlots[4096];
static DWORD stChosen; /* only the loader thread writes/reads this */
static void publish(DWORD *, const DWORD *, int, DWORD);

#ifndef STREAM_TIME_TEST
static int stNoGpu;
static void stInit(const DWORD *h) {
    if (stRing || h[0]!=0x39574241u || h[1]!=1 || !h[2] || !h[3] ||
        h[11]!=GetCurrentProcessId()) return;
    char p[MAX_PATH+32];
    path(p,"acbw-stream.off");
    if (GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES) return;
    path(p,"acbw-stream.nogpu");
    stNoGpu=GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES;
    path(p,"acbw-stream.bin");
    HANDLE f=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,
                          CREATE_NEW,FILE_FLAG_OPEN_REPARSE_POINT,0);
    if (f==INVALID_HANDLE_VALUE) {
        f=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,
                      OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,0);
        if (f==INVALID_HANDLE_VALUE) return;
        DWORD b[2], n=0, hi=0;
        if (GetFileSize(f,&hi)!=sizeof(StreamRing) || hi || !ReadFile(f,b,8,&n,0)
            || n!=8 || b[0]!=ST_MAGIC || (b[1]!=1 && b[1]!=2)) { CloseHandle(f); return; }
    }
    HANDLE m=CreateFileMappingA(f,0,PAGE_READWRITE,0,sizeof(StreamRing),0);
    CloseHandle(f);
    if (!m) return;
    StreamRing *s=MapViewOfFile(m,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(StreamRing));
    CloseHandle(m);
    if (!s) return;
    InterlockedExchange((volatile LONG *)s->h,0);
    memset(s,0,sizeof *s);
    s->h[1]=2; s->h[2]=h[2]; s->h[3]=h[3]; s->h[5]=h[11];
    InterlockedExchange((volatile LONG *)s->h,ST_MAGIC);
    stRing=s;
}
#endif

static void stEnqueue(int i, DWORD depth) {
    StreamStamp *t=stSlots+i;
    t->active=0;
    if (!stRing) return;
    LARGE_INTEGER now;
    if (!QueryPerformanceCounter(&now)) return;
    memset(t,0,sizeof *t);
    t->last=now.QuadPart; t->queued=depth; t->active=1;
}
static void stStep(StreamStamp *t, unsigned field) {
    if (!t->active) return;
    LARGE_INTEGER now;
    if (!QueryPerformanceCounter(&now)) { t->active=0; return; }
    unsigned long long delta=(unsigned long long)now.QuadPart-t->last;
    if (delta>0xffffffffu || (field && t->ticks[field-11]>0xffffffffu-delta)) {
        t->active=0; return;
    }
    if (field) t->ticks[field-11]+=(DWORD)delta;
    t->last=now.QuadPart;
}
static void stBegin(StreamStamp *t, DWORD ready, DWORD depth) {
    stStep(t,15);
    t->start=t->last;
    t->depth=depth; t->ready=ready;
    t->status=2; /* stale, unless still live under cs */
}
static void stEnd(StreamStamp *t, DWORD frame, DWORD key, DWORD bytes) {
    stStep(t,0);
    if (!t->active || !frame || frame==0xffffffffu || t->last-t->start>0xffffffffu) return;
    t->active=0;
    DWORD seq=stRing->h[4]+1;
    if (!seq) return;
    DWORD r[32]={0};
    r[1]=frame; r[2]=frame+1; r[3]=key; r[4]=bytes;
    r[5]=t->status; r[6]=t->source;
    r[8]=t->queued; r[9]=t->depth; r[10]=t->ready;
    memcpy(r+11,t->ticks,sizeof t->ticks);
    r[24]=(DWORD)(t->last-t->start);
    publish(stRing->row[seq&4095],r,32,seq);
    InterlockedExchange((volatile LONG *)(stRing->h+4),(LONG)seq);
}
