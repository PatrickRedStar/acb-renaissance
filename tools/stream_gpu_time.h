/* GPU fields shared by SBT2 and SBT3. Submit on the presentation thread only. No waits, flushes or
   allocations in the upload loop. The timestamp pair covers a group of
   commands, not the work of any single texture or the full driver queue. */
typedef struct {
    IDirect3DQuery9 *q[4];
    DWORD frame,first,last,status,cost;
    int opened;
} SgSlot;
static SgSlot sgSlots[8],sgMiss,*sgOpen;
static DWORD sgOff;

/* The CPU writer and this delayed writer run on the same thread. Protect
   readers even when no CPU request advanced the ring during a poll. */
static void sgRecord(SgSlot *s,DWORD status,DWORD ns,DWORD age) {
    if (!stRing || !s->first || s->last<s->first) return;
    DWORD *row=stRing->row[s->last&4095];
    if (row[0]!=s->last || row[31]!=s->last || row[1]!=s->frame || row[27]) return;
    volatile LONG *stamp=(volatile LONG *)(stRing->h+6);
    DWORD v=stRing->h[6];
    InterlockedExchange(stamp,(LONG)(v+1));
    row[25]=s->first; row[26]=s->last; row[27]=status;
    row[28]=ns; row[29]=age; row[30]=s->cost;
    InterlockedExchange(stamp,(LONG)(v+2));
}
static void sgReset(void) {
    for (int i=0;i<8;i++) {
        SgSlot *s=sgSlots+i;
        if (s->opened) IDirect3DQuery9_Issue(s->q[0],D3DISSUE_END);
        if (s->frame) sgRecord(s,10,0,0);
        for (int j=0;j<4;j++) if (s->q[j]) IDirect3DQuery9_Release(s->q[j]);
    }
    memset(sgSlots,0,sizeof sgSlots);
    sgOpen=0; sgOff=2;
}
static void sgInit(Dev *d,int disabled) {
    static const D3DQUERYTYPE ty[4]={D3DQUERYTYPE_TIMESTAMPDISJOINT,
        D3DQUERYTYPE_TIMESTAMPFREQ,D3DQUERYTYPE_TIMESTAMP,D3DQUERYTYPE_TIMESTAMP};
    sgReset();
    if (!stRing || disabled) return;
    for (int i=0;i<8;i++) for (int j=0;j<4;j++) {
        IDirect3DQuery9 **p=&sgSlots[i].q[j];
        if (FAILED(O.CreateQuery((void *)d,ty[j],p)) || !*p) {
            sgReset(); sgOff=4; return;
        }
    }
    sgOff=0;
}
static void sgCost(SgSlot *s,LARGE_INTEGER start) {
    LARGE_INTEGER stop;
    if (start.QuadPart>0 && QueryPerformanceCounter(&stop) && stop.QuadPart>=start.QuadPart) {
        unsigned long long dt=(unsigned long long)(stop.QuadPart-start.QuadPart);
        if (dt<=0xffffffffu-s->cost) s->cost+=(DWORD)dt;
    }
}
static void sgBegin(Dev *d,DWORD frame,DWORD first) {
    (void)d;
    SgSlot *s=&sgMiss;
    if (!sgOff) for (int i=0;i<8;i++) {
        if (!sgSlots[i].frame) { s=sgSlots+i; break; }
    }
    sgOpen=s; s->first=first; s->frame=frame; s->last=s->cost=s->status=0;
    if (s==&sgMiss) { s->status=sgOff?sgOff:3; return; }
    LARGE_INTEGER start={0};
    QueryPerformanceCounter(&start);
    s->opened=!FAILED(IDirect3DQuery9_Issue(s->q[0],D3DISSUE_BEGIN));
    if (!s->opened || FAILED(IDirect3DQuery9_Issue(s->q[1],D3DISSUE_END)) ||
        FAILED(IDirect3DQuery9_Issue(s->q[2],D3DISSUE_END))) s->status=5;
    sgCost(s,start);
}
static void sgIncomplete(void) {
    if (sgOpen && !sgOpen->status) sgOpen->status=11;
}
static void sgEnd(DWORD frame,DWORD last) {
    SgSlot *s=sgOpen;
    if (!s) return;
    sgOpen=0; s->last=last;
    if (s->opened) {
        LARGE_INTEGER start={0};
        QueryPerformanceCounter(&start);
        if (s->status!=5 && FAILED(IDirect3DQuery9_Issue(s->q[3],D3DISSUE_END))) s->status=5;
        if (FAILED(IDirect3DQuery9_Issue(s->q[0],D3DISSUE_END))) s->status=5;
        s->opened=0;
        sgCost(s,start);
    }
    if (!s->status && (frame!=s->frame || last<s->first)) s->status=11;
    if (s->status) {
        if (s->status==5) sgOff=5; /* don't reuse a broken disjoint query */
        sgRecord(s,s->status,0,0);
        s->frame=0;
    }
}
static void sgPoll(DWORD frame) {
    for (int i=0;i<8;i++) {
        SgSlot *s=sgSlots+i;
        DWORD age=frame-s->frame;
        if (!s->frame || age<3) continue;
        BOOL dis=TRUE;
        LARGE_INTEGER hz={0},a={0},b={0};
        HRESULT r=IDirect3DQuery9_GetData(s->q[3],&b,8,0);
        if (!r) r=IDirect3DQuery9_GetData(s->q[2],&a,8,0);
        if (!r) r=IDirect3DQuery9_GetData(s->q[1],&hz,8,0);
        if (!r) r=IDirect3DQuery9_GetData(s->q[0],&dis,4,0);
        if (r==S_FALSE && age<60) continue;
        DWORD status=9, ns=0;
        if (age>60 || r==S_FALSE) status=8;
        else if (r) status=6;
        else if (dis) status=7;
        else if (hz.QuadPart>0 && a.QuadPart>=0 && b.QuadPart>a.QuadPart) {
            double elapsed=(double)(b.QuadPart-a.QuadPart)*1e9/(double)hz.QuadPart;
            if (elapsed>=1 && elapsed<4294967296.0) { status=1; ns=(DWORD)elapsed; }
        }
        sgRecord(s,status,ns,age>60?60:age);
        s->frame=0;
    }
}
