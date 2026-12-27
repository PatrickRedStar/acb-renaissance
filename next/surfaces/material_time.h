/* Included just above load() in a patched next/surfaces module. The separate
   SBM1 mesh ring is not modified. One SBR1 sample per synchronous load, never
   a per-frame poll. QPC measures elapsed CPU-side calls including waits. */
#ifndef SW_MATERIAL_TIME_H
#define SW_MATERIAL_TIME_H
enum { MR_SETUP, MR_READ, MR_CREATE, MR_LOCK, MR_COPY, MR_UNLOCK, MR_LOG, MR_COUNT };
typedef struct {
    DWORD elapsed[MR_COUNT], key, kind, active;
    unsigned long long first, previous;
} MrWatch;

static int mrEqual(const char *p,const char *q) {
    while(*p && *p==*q) { ++p; ++q; }
    return *p==*q;
}
static void mrStart(MrWatch *v,const char *path) {
    v->active=0;
    if(!swMapRing || !swClock || !swRun) return;
    const char *name=path;
    for(const char *c=path;*c;c++) if(*c=='/' || *c=='\\') name=c+1;
    DWORD k=0, kind='a'; /* bare hex name */
    if(mrEqual(name,"grit.tex")) kind='g';
    else if(mrEqual(name,"noise_fire.tex")) kind='n';
    else {
        if(*name && name[1]=='_') {
            if(*name!='w' && *name!='s' && *name!='h' && *name!='f') return;
            kind=*name;
            name+=2;
        }
        for(unsigned j=0;j<8;j++) {
            unsigned c=(unsigned char)*name++;
            if(c>='0' && c<='9') c-='0';
            else if((c|32u)>='a' && (c|32u)<='f') c=(c|32u)-'a'+10u;
            else return;
            k=(k<<4)|c;
        }
        if(!mrEqual(name,".tex")) return;
    }
    LARGE_INTEGER n;
    if(!QueryPerformanceCounter(&n)) return;
    memset(v->elapsed,0,sizeof v->elapsed);
    v->key=k; v->kind=kind;
    v->first=v->previous=(unsigned long long)n.QuadPart;
    v->active=1;
}
static void mrStep(MrWatch *v,unsigned phase) {
    if(!v->active) return;
    LARGE_INTEGER n;
    if(!QueryPerformanceCounter(&n)) {v->active=0; return;}
    unsigned long long tick=(unsigned long long)n.QuadPart;
    if(tick<v->previous || tick-v->first>0xffffffffu) {v->active=0; return;}
    if(phase<MR_COUNT) v->elapsed[phase]+=(DWORD)(tick-v->previous);
    v->previous=tick;
}
static int mrEnd(MrWatch *v,DWORD got,DWORD failure) {
    mrStep(v,MR_COUNT);
    if(!v->active || !swMapRing || !swClock || !swRun ||
       swClock[0]!=0x39574241u || swClock[2]!=swRun ||
       swClock[3]!=swMapRing->h[3] || swClock[11]!=swMapRing->h[5] ||
       swMapRing->h[0]!=SW_MAP_MAGIC || swMapRing->h[2]!=swRun) return 0;
    DWORD seq=swMapRing->h[4]+1u, global=swClock[4]+1u;
    if(!seq || !global) return 0;
    DWORD *r=swMapRing->row[seq&4095];
    InterlockedExchange((LONG *)r,0);
    r[1]=global; r[2]=frameNo; r[3]=v->key; r[4]=v->kind; r[5]=got;
    for(unsigned i=0;i<MR_COUNT;++i) r[6+i]=v->elapsed[i];
    r[13]=failure; r[14]=(DWORD)(v->previous-v->first); r[15]=seq;
    InterlockedExchange((LONG *)r,(LONG)seq);
    InterlockedExchange((LONG *)&swMapRing->h[4],(LONG)seq);
    return 1;
}
#endif
