/* Single render-thread producer. Keep wall-clock CPU times in QPC ticks.
   An absent or disabled ACBW proxy cannot enable tracing in a game build. */
#ifndef STONE_TIME_H
#define STONE_TIME_H
#define SW_TIME_MAGIC 0x314d4253u
typedef struct { DWORD h[16], row[4096][16]; } SwTimeRing;
typedef struct { DWORD tick[6],step; } SwWatch;
static SwTimeRing *swRing, *swMapRing;
#define SW_MAP_MAGIC 0x31524253u
static const volatile DWORD *swClock;
static DWORD swRun;
static void swTimePath(char *p,const char *q) {
    unsigned i=0;
    while(i<MAX_PATH && dir[i]) { p[i]=dir[i]; i++; }
    while((p[i++]=*q++)) {}
}

static void swTimeClose(void) {
    if(swMapRing) UnmapViewOfFile(swMapRing);
    swMapRing=0;
    if(swRing) UnmapViewOfFile(swRing);
    if(swClock) UnmapViewOfFile((const void*)swClock);
    swClock=0; swRing=0; swRun=0;
}
static int swTimeClock(DWORD hz) {
    char p[MAX_PATH+32]; swTimePath(p,"acbw.bin");
    HANDLE f=CreateFileA(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,0);
    if(f==INVALID_HANDLE_VALUE) return 0;
    DWORD hi=0;
    HANDLE m=0;
    if(GetFileSize(f,&hi)==18092032 && !hi)
        m=CreateFileMappingA(f,0,PAGE_READONLY,0,0,0);
    CloseHandle(f);
    if(!m) return 0;
    const volatile DWORD *h=MapViewOfFile(m,FILE_MAP_READ,0,0,64);
    CloseHandle(m);
    if(!h) return 0;
    if(h[0]!=0x39574241u || h[1]!=1 || !h[2] || h[3]!=hz || h[11]!=GetCurrentProcessId()){
        UnmapViewOfFile((const void*)h); return 0;
    }
    swRun=h[2]; swClock=h; return 1;
}
static SwTimeRing *swTimeFile(const char *name,DWORD magic,DWORD frequency) {
    char p[MAX_PATH+32]; swTimePath(p,name);
    HANDLE f=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,
                         FILE_FLAG_OPEN_REPARSE_POINT,0);
    if(f==INVALID_HANDLE_VALUE) {
        f=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT,0);
        if(f==INVALID_HANDLE_VALUE) return 0;
        DWORD b[2],n=0,hi=0;
        if(GetFileSize(f,&hi)!=sizeof(SwTimeRing) || hi || !ReadFile(f,b,8,&n,0) ||
           n!=8 || b[0]!=magic || b[1]!=1) { CloseHandle(f); return 0; }
    }
    HANDLE m=CreateFileMappingA(f,0,PAGE_READWRITE,0,sizeof(SwTimeRing),0);
    CloseHandle(f);
    if(!m) return 0;
    SwTimeRing *t=MapViewOfFile(m,FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(SwTimeRing));
    CloseHandle(m);
    if(!t) return 0;
    DWORD pid=GetCurrentProcessId();
    /* Keep previously published chunks on device reset in the same run. */
    if(!swRun || t->h[0]!=magic || t->h[1]!=1 || t->h[2]!=swRun ||
       t->h[3]!=frequency || t->h[5]!=pid) {
        InterlockedExchange((LONG*)t->h,0);
        memset(t,0,sizeof *t);
        t->h[1]=1; t->h[2]=swRun; t->h[3]=frequency; t->h[5]=pid;
        InterlockedExchange((LONG*)t->h,magic);
    }
    return t;
}
static void swTimeInit(int lab) {
    char v[8]; LARGE_INTEGER hz;
    if(swRing || !QueryPerformanceFrequency(&hz) || hz.HighPart || !hz.LowPart) return;
    if(!lab) {
        DWORD n=GetEnvironmentVariableA("ACB_MESH_TIME",v,8);
        if(n && (n!=1 || v[0]!='1')) return;
        if(!swTimeClock(hz.LowPart)) return;
    }
    SwTimeRing *t=swTimeFile("acbw-mesh.bin",SW_TIME_MAGIC,hz.LowPart);
    if(!t) { swTimeClose(); return; }
    swRing=t;
    if(!lab && swRun) {
        DWORD n=GetEnvironmentVariableA("ACB_MAP_TIME",v,8);
        if(!n || (n==1 && v[0]=='1'))
            swMapRing=swTimeFile("acbw-map.bin",SW_MAP_MAGIC,hz.LowPart);
    }
}
static void swMark(SwWatch *w) {
    if(!swRing || w->step>=6) return;
    LARGE_INTEGER n;
    if(!QueryPerformanceCounter(&n)) { w->step=7; return; }
    w->tick[w->step++]=n.LowPart;
}
static void swTimePublish(SwWatch *w,DWORD key,DWORD first,DWORD count,DWORD total,DWORD vertices,int failed) {
    if(!swRing || !w->step || w->step>5 || (swClock && (swClock[0]!=0x39574241u || swClock[2]!=swRun))) return;
    swMark(w);
    if(w->step>6) return;
    DWORD seq=swRing->h[4]+1;
    if(!seq) return;
    DWORD *r=swRing->row[seq&4095];
    InterlockedExchange((LONG*)r,0);
    r[1]=swClock?swClock[4]+1:0; r[2]=frameNo; r[3]=key;
    r[4]=first; r[5]=count; r[6]=total; r[7]=vertices;
    for(DWORD i=1;i<=5;i++) r[7+i]=i<w->step?w->tick[i]-w->tick[i-1]:0;
    r[13]=failed?w->step-1:0; r[14]=w->tick[0]; r[15]=seq;
    InterlockedExchange((LONG*)r,seq);
    InterlockedExchange((LONG*)&swRing->h[4],seq);
}
#endif
