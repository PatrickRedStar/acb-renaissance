/* Address space every 10 s and the place of a crash, for the log. ACB_VITALS=0 turns both off.
   free_mb is only what Wine manages. space.py counts the empty space inside outside_mb too. */
#define VT_STEP 128             /* regions asked per frame: the whole walk takes about a second */
#define VT_SEEN 32
#define VT_STACK 1024           /* words of the stack looked through */
static struct {
    int on,walk; DWORD ms; size_t at;
    unsigned regions,free,largest,kind[3],reserved,outside;      /* KB. kind: committed private, mapped, image */
    struct { DWORD base; unsigned kb; } idle[3];      /* the largest reserved and unused pieces */
    struct { DWORD code,eip; unsigned n; } seen[VT_SEEN]; int next; volatile LONG busy;
} vt;
static void vtPulse(void) {
    if(!vt.on) return;
    if(!vt.walk) {
        if(GetTickCount()-vt.ms<10000u) return;
        vt.ms=GetTickCount(); vt.walk=1; vt.at=0; vt.regions=vt.free=vt.largest=vt.reserved=vt.outside=0; memset(vt.kind,0,sizeof vt.kind); memset(vt.idle,0,sizeof vt.idle);
    }
    for(int i=0;i<VT_STEP;i++) {
        MEMORY_BASIC_INFORMATION m; size_t end=0;
        if(VirtualQuery((void*)vt.at,&m,sizeof m)) end=(size_t)m.BaseAddress+m.RegionSize;
        if(end>vt.at) {
            unsigned kb=(unsigned)(m.RegionSize>>10); vt.regions++; vt.at=end;
            if(m.State==MEM_FREE) { vt.free+=kb; if(kb>vt.largest) vt.largest=kb; }
            /* Wine calls everything it does not manage reserved and NOACCESS, all of 2 to 4 GB at first: the driver and
               also empty space it still hands out. A real reservation has Protect 0. */
            else if(m.State==MEM_RESERVE && m.Protect==PAGE_NOACCESS) vt.outside+=kb;
            else if(m.State==MEM_RESERVE) {
                vt.reserved+=kb; int k=vt.idle[1].kb<vt.idle[0].kb?1:0; if(vt.idle[2].kb<vt.idle[k].kb) k=2;
                if(kb>vt.idle[k].kb) { vt.idle[k].kb=kb; vt.idle[k].base=(DWORD)(size_t)m.AllocationBase; }
            } else vt.kind[m.Type==MEM_PRIVATE?0:m.Type==MEM_MAPPED?1:2]+=kb;
            continue;
        }
        Log("MEMORY frame=%d free_mb=%d largest_mb=%d outside_mb=%d reserved_mb=%d private_mb=%d mapped_mb=%d image_mb=%d regions=%d short=%d idle=%x:%d,%x:%d,%x:%d",frameNo,vt.free>>10,vt.largest>>10,
            vt.outside>>10,vt.reserved>>10,vt.kind[0]>>10,vt.kind[1]>>10,vt.kind[2]>>10,vt.regions,vtShort,
            vt.idle[0].base,vt.idle[0].kb>>10,vt.idle[1].base,vt.idle[1].kb>>10,vt.idle[2].base,vt.idle[2].kb>>10);
        vtShort=0; vt.walk=0; return;
    }
}
/* The game may catch some of these itself, so a line alone is no crash: the last one before the log ends is.
   Addresses are base+offset, because asking for a module's name could wait for a lock of the dead thread. */
static LONG CALLBACK vtFault(EXCEPTION_POINTERS *x) {
    const EXCEPTION_RECORD *e=x->ExceptionRecord; const CONTEXT *c=x->ContextRecord; DWORD code=e->ExceptionCode;
    if((code>>30)!=3 || InterlockedExchange(&vt.busy,1)) return EXCEPTION_CONTINUE_SEARCH;
    int k=0; while(k<VT_SEEN && !(vt.seen[k].code==code && vt.seen[k].eip==c->Eip)) k++;
    if(k==VT_SEEN) { k=vt.next++%VT_SEEN; vt.seen[k].code=code; vt.seen[k].eip=c->Eip; vt.seen[k].n=0; }
    unsigned n=++vt.seen[k].n;
    if(!(n&(n-1))) {      /* the 1st, 2nd, 4th ... time at the same place */
        MEMORY_BASIC_INFORMATION m; DWORD base=VirtualQuery((void*)c->Eip,&m,sizeof m)?(DWORD)m.AllocationBase:0;
        Log("FAULT code=%x at=%x+%x access=%d address=%x thread=%x times=%d frame=%d",code,base,c->Eip-base,
            e->NumberParameters>1?(int)e->ExceptionInformation[0]:-1,e->NumberParameters>1?(DWORD)e->ExceptionInformation[1]:0,GetCurrentThreadId(),n,frameNo);
        Log("FAULT eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x ebp=%x esp=%x",c->Eax,c->Ebx,c->Ecx,c->Edx,c->Esi,c->Edi,c->Ebp,c->Esp);
        if(code!=EXCEPTION_STACK_OVERFLOW && VirtualQuery((void*)c->Esp,&m,sizeof m) && m.State==MEM_COMMIT && !(m.Protect&(PAGE_NOACCESS|PAGE_GUARD))) {
            const DWORD *p=(const DWORD*)(c->Esp&~3u),*end=(const DWORD*)((DWORD)m.BaseAddress+m.RegionSize); int said=0;
            for(int i=0;i<VT_STACK && p<end && said<24;i++,p++)
                if(*p>=0x10000u && VirtualQuery((void*)*p,&m,sizeof m) && m.Type==MEM_IMAGE && m.State==MEM_COMMIT && (m.Protect&0xf0)) { said++; Log("FAULT stack+%x %x+%x",i*4,(DWORD)m.AllocationBase,*p-(DWORD)m.AllocationBase); }
        }
    }
    vt.busy=0; return EXCEPTION_CONTINUE_SEARCH;
}
static void vtInit(void) {
    static int once; char e[4]; DWORD n; if(once) return; once=1;
    n=GetEnvironmentVariableA("ACB_VITALS",e,sizeof e); vt.on=!(n==1 && e[0]=='0'); vt.ms=GetTickCount();
    if(vt.on) AddVectoredExceptionHandler(0,vtFault);
    Log("VITALS on=%d exe=%x d3d9=%x ntdll=%x kernelbase=%x kernel32=%x",vt.on,GetModuleHandleA(0),GetModuleHandleA("d3d9.dll"),GetModuleHandleA("ntdll.dll"),GetModuleHandleA("kernelbase.dll"),GetModuleHandleA("kernel32.dll"));
}
