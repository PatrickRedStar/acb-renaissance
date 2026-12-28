/* lock.h and vitals.h. Natively on a made-up address space, and as a 32-bit program (REAL) on the real one. */
#ifdef REAL
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#endif
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#undef assert
#define assert(x) do { if(!(x)) { printf("failed line %d: %s\n",__LINE__,#x); fflush(stdout); _Exit(1); } } while(0)
#include <stdlib.h>
static char text[400][300]; static int lines,frameNo;
static void Log(const char *f,...) { va_list a; va_start(a,f); assert(lines<400); vsnprintf(text[lines++],300,f,a); va_end(a);
#ifdef REAL
    puts(text[lines-1]); fflush(stdout);
#endif
}
static int said(const char *w) { int n=0; for(int i=0;i<lines;i++) n+=strstr(text[i],w)!=0; return n; }
#ifndef REAL
#include <sys/mman.h>
#include <stdint.h>
typedef unsigned UINT,DWORD; typedef int LONG,HRESULT; 
#define CALLBACK
#define D3DERR_INVALIDCALL ((HRESULT)0x8876086c)
typedef struct { UINT Size; } D3DVERTEXBUFFER_DESC,D3DINDEXBUFFER_DESC;
typedef struct Buf { const struct Vt *lpVtbl; UINT size; char data[64]; } Buf,IDirect3DVertexBuffer9,IDirect3DIndexBuffer9;
struct Vt { HRESULT (*Lock)(Buf*,UINT,UINT,void**,DWORD); };
static HRESULT raw(Buf *b,UINT at,UINT n,void **p,DWORD f) { (void)n; (void)f; *p=b->data+at; return 0; }
static const struct Vt vtable={raw};
static HRESULT IDirect3DVertexBuffer9_GetDesc(Buf *b,D3DVERTEXBUFFER_DESC *e) { e->Size=b->size; return 0; }
static HRESULT IDirect3DIndexBuffer9_GetDesc(Buf *b,D3DINDEXBUFFER_DESC *e) { e->Size=b->size; return 0; }
enum { MEM_COMMIT=0x1000,MEM_RESERVE=0x2000,MEM_FREE=0x10000,MEM_PRIVATE=0x20000,MEM_MAPPED=0x40000,MEM_IMAGE=0x1000000,PAGE_NOACCESS=1,PAGE_GUARD=0x100 };
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_STACK_OVERFLOW 0xc00000fdu
typedef struct { void *BaseAddress,*AllocationBase; size_t RegionSize; DWORD State,Protect,Type; } MEMORY_BASIC_INFORMATION;
typedef struct { DWORD ExceptionCode,NumberParameters; uintptr_t ExceptionInformation[2]; } EXCEPTION_RECORD;
typedef struct { DWORD Eax,Ebx,Ecx,Edx,Esi,Edi,Ebp,Esp,Eip; } CONTEXT;
typedef struct { EXCEPTION_RECORD *ExceptionRecord; CONTEXT *ContextRecord; } EXCEPTION_POINTERS;
static DWORD now,stackAt; static int asked;
static MEMORY_BASIC_INFORMATION area[400]; static int areas;
static void add(DWORD mb,DWORD state,DWORD type,DWORD protect) { MEMORY_BASIC_INFORMATION *a=area+areas; DWORD at=areas?(DWORD)(uintptr_t)a[-1].BaseAddress+(DWORD)a[-1].RegionSize:0;
    a->BaseAddress=a->AllocationBase=(void*)(uintptr_t)at; a->RegionSize=(size_t)mb<<20; a->State=state; a->Type=type; a->Protect=protect; areas++; }
static size_t VirtualQuery(const void *p,MEMORY_BASIC_INFORMATION *m,size_t n) { asked++;
    if(stackAt && (uintptr_t)p>=stackAt && (uintptr_t)p<stackAt+4096u) { *m=(MEMORY_BASIC_INFORMATION){(void*)(uintptr_t)stackAt,(void*)(uintptr_t)stackAt,4096,MEM_COMMIT,4,MEM_PRIVATE}; return n; }
    for(int i=0;i<areas;i++) if((uintptr_t)p>=(uintptr_t)area[i].BaseAddress && (uintptr_t)p<(uintptr_t)area[i].BaseAddress+area[i].RegionSize) { *m=area[i]; return n; } return 0; }
static DWORD GetTickCount(void) { return now; }
static DWORD GetCurrentThreadId(void) { return 7; } static LONG InterlockedExchange(volatile LONG *a,LONG b) { LONG o=*a; *a=b; return o; }
static DWORD GetEnvironmentVariableA(const char *n,char *b,DWORD z) { const char *v=getenv(n); if(!v) return 0; snprintf(b,z,"%s",v); return (DWORD)strlen(v); }
static void *GetModuleHandleA(const char *n) { (void)n; return 0; } static void *AddVectoredExceptionHandler(DWORD f,LONG (*h)(EXCEPTION_POINTERS*)) { (void)f; (void)h; return 0; }
#endif
#include "lock.h"
#include "vitals.h"
#ifdef REAL
int main(void) {
    LARGE_INTEGER a,b,f; double worst=0; int steps=0; QueryPerformanceFrequency(&f); AddVectoredExceptionHandler(0,vtFault);
    for(int i=0;i<3000;i++) assert(VirtualAlloc(0,65536,MEM_RESERVE|(i&1?MEM_COMMIT:0),i&2?PAGE_READWRITE:PAGE_READONLY));      /* as many regions as a game */
    assert(VirtualAlloc(0,80<<20,MEM_RESERVE,PAGE_READWRITE));
    vt.on=1; vt.ms=GetTickCount()-20000u;
    do { QueryPerformanceCounter(&a); vtPulse(); QueryPerformanceCounter(&b); double u=(b.QuadPart-a.QuadPart)*1e6/f.QuadPart; if(u>worst) worst=u; steps++; } while(vt.walk);
    printf("steps=%d worst=%.0f us\n",steps,worst); assert(lines==1 && vt.largest && (vt.free+vt.outside+vt.reserved+vt.kind[0]+vt.kind[1]+vt.kind[2])/1024>=4000 && vt.outside/1024>1000);
    fflush(stdout); *(volatile int*)0x1234=1;      /* the handler must write its lines before the process dies */
}
#else
int main(void) {
    IDirect3DVertexBuffer9 v={&vtable,64,{0}}; void *p;
    assert(!IDirect3DVertexBuffer9_Lock(&v,0,64,&p,0) && p==v.data && !IDirect3DVertexBuffer9_Lock(&v,60,4,&p,0) && !IDirect3DIndexBuffer9_Lock(&v,0,0,&p,0) && !vtShort);
    assert(IDirect3DVertexBuffer9_Lock(&v,60,5,&p,0) && !p && IDirect3DVertexBuffer9_Lock(&v,(UINT)-24,24,&p,0) && IDirect3DIndexBuffer9_Lock(&v,65,1,&p,0) && IDirect3DIndexBuffer9_Lock(&v,8,0xfffffff8u,&p,0) && vtShort==4);
    add(16,MEM_FREE,0,1); add(20,MEM_COMMIT,MEM_IMAGE,0x20); for(int i=0;i<300;i++) add(1,MEM_COMMIT,i&1?MEM_PRIVATE:MEM_MAPPED,4); add(500,MEM_FREE,0,1); add(8,MEM_COMMIT,MEM_IMAGE,2);
    add(30,MEM_RESERVE,MEM_PRIVATE,0); add(9,MEM_RESERVE,MEM_PRIVATE,0); add(70,MEM_RESERVE,MEM_PRIVATE,0); add(10,MEM_RESERVE,MEM_PRIVATE,0); add(900,MEM_RESERVE,MEM_PRIVATE,PAGE_NOACCESS);
    vtInit(); int off=getenv("ACB_VITALS")!=0; assert(vt.on==!off && said("VITALS on=")==1);
    now=9999; vtPulse(); assert(!asked); now=10000; int f=0;
    while(!said("MEMORY") && f<50) { int q=asked; vtPulse(); assert(asked-q<=VT_STEP); f++; }
    if(off) { assert(!asked && f==50); return 0; }
    puts(text[lines-1]); assert(f==3 && strstr(text[lines-1],"free_mb=516 largest_mb=500 outside_mb=900 reserved_mb=119 private_mb=150 mapped_mb=150 image_mb=28 regions=309 short=4 idle=") && !vtShort);
    assert(strstr(text[lines-1],":30") && strstr(text[lines-1],":70") && strstr(text[lines-1],":10"));
    vtPulse(); assert(!vt.walk); now=20000; vtPulse(); assert(vt.walk);
    DWORD *s=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0); assert(s!=MAP_FAILED); stackAt=(DWORD)(uintptr_t)s; s[1000]=(17u<<20)+5; s[1001]=(840u<<20); s[1023]=(18u<<20);
    EXCEPTION_RECORD e={0xc0000005u,2,{1,0x44}}; CONTEXT c={0}; c.Esp=stackAt+3996; c.Eip=(16u<<20)+0x123; EXCEPTION_POINTERS x={&e,&c};
    for(int i=0;i<5;i++) assert(vtFault(&x)==EXCEPTION_CONTINUE_SEARCH && !vt.busy);
    for(int i=0;i<lines;i++) if(strstr(text[i],"FAULT") && said("FAULT code")==3 && i<8) puts(text[i]);
    assert(said("FAULT code=c0000005 at=1000000+123 access=1 address=44")==3 && said("times=4")==1 && said("stack+4 1000000+100005")==3 && said("stack+60 1000000+200000")==3 && said("FAULT stack")==6);
    e.ExceptionCode=0x40010006u; int n=lines; vtFault(&x); assert(n==lines);      /* debug output is no fault */
    e.ExceptionCode=EXCEPTION_STACK_OVERFLOW; vtFault(&x); assert(lines==n+2);
    puts("vitals ok");
}
#endif
