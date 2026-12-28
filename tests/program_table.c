/* The real swProgramOf and swVS on programs which D3D counts and frees. A freed
   address goes to the very next program, as a real allocator may do. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t DWORD,UINT; typedef uintptr_t UINT_PTR; typedef unsigned char BYTE; typedef int HRESULT;
typedef struct Vs { const struct Vtbl *lpVtbl; int refs,words; DWORD seed; } IDirect3DVertexShader9;
typedef struct Vtbl { HRESULT (*GetFunction)(IDirect3DVertexShader9*,void*,UINT*); } Vtbl;
static int reads,failing;
static HRESULT get(IDirect3DVertexShader9 *v,void *p,UINT *n) {
    reads++; if(failing) return -1;
    if(p) for(int i=0;i<v->words;i++) ((DWORD*)p)[i]=v->seed+i;
    *n=v->words*4; return 0;
}
static const Vtbl table={get};
static IDirect3DVertexShader9 heap[2000];
static IDirect3DVertexShader9 *create(int words,DWORD seed) {
    for(int i=0;i<2000;i++) if(!heap[i].refs) { heap[i]=(IDirect3DVertexShader9){&table,1,words,seed}; return heap+i; }
    assert(0); return 0;
}
#define IDirect3DVertexShader9_AddRef(v) ((v)->refs++)
#define IDirect3DVertexShader9_Release(v) do { assert((v)->refs>0); (v)->refs--; } while(0)
#define IDirect3DVertexShader9_GetFunction(v,p,n) get(v,p,n)
typedef struct { IDirect3DVertexShader9 *now; } Dev;
static HRESULT IDirect3DDevice9_GetVertexShader(Dev *d,IDirect3DVertexShader9 **o) { *o=d->now; d->now->refs++; return 0; }
typedef struct { IDirect3DVertexShader9 *vs; int program,colored; } SwOld;
enum { SW_KNOWN=256 };
static struct { IDirect3DVertexShader9 *vs[4]; struct { IDirect3DVertexShader9 *vs; int k; } known[SW_KNOWN]; int lit[4],mode,error; } sw;
static struct { unsigned words,hash; } swPrograms[4];
#define swDetail(a,b,c) ((void)(b),(void)(c))
static int built; static IDirect3DVertexShader9 *ours;
#include "actual.h"
static int ask(IDirect3DVertexShader9 *v) { Dev d={v}; SwOld o={0,-1,0}; int k=swVS(&d,&o) ? o.program : 4; v->refs--; return k; }
int main(void) {
    for(int k=0;k<4;k++) {
        DWORD h=2166136261u,w; swPrograms[k].words=20+k;
        for(int i=0;i<20+k;i++) { w=1000*k+i; for(int b=0;b<4;b++) h=(h^((BYTE*)&w)[b])*16777619u; }
        swPrograms[k].hash=h;
    }
    ours=create(1,1);
    /* Relief off or observing: known and unknown programs are read once, however often they draw. */
    IDirect3DVertexShader9 *known=create(22,2000),*other=create(22,7),*huge=create(900,5);
    for(int mode=0;mode<2;mode++) for(int i=0;i<100;i++) { sw.mode=1; assert(ask(known)==2 && ask(other)==4 && ask(huge)==4); }
    assert(reads==2+2+1 && !built);
    /* With relief on ours is made once, then nothing is read. */
    sw.mode=2; assert(ask(known)==2 && built==1); reads=0;
    for(int i=0;i<100;i++) assert(ask(known)==2); assert(!reads && built==1);
    /* The game lets go of the unknown one. Its address must not pass to a known program with the old answer, nor the other way round. */
    IDirect3DVertexShader9_Release(other); IDirect3DVertexShader9 *next=create(23,3000); assert(next!=other && ask(next)==3 && ask(other)==4);
    IDirect3DVertexShader9_Release(next); next=create(22,9); assert(ask(next)==4);
    /* Ten thousand programs come and go, addresses are used again all the time: every answer is right. */
    int reused=0; static BYTE used[2000];
    for(int i=0;i<10000;i++) {
        int k=i*7%5; IDirect3DVertexShader9 *v=k<4 ? create(20+k,1000*k) : create(20+i%4,50000+i);
        reused+=used[v-heap]; used[v-heap]=1; assert(ask(v)==k && ask(v)==k); IDirect3DVertexShader9_Release(v);
    }
    assert(reused>8000);
    /* A failed read is not remembered. */
    IDirect3DVertexShader9 *late=create(20,0); failing=1; assert(ask(late)==4); failing=0; assert(ask(late)==0);
    /* All references go back. */
    for(int i=0;i<SW_KNOWN;i++) if(sw.known[i].vs) IDirect3DVertexShader9_Release(sw.known[i].vs);
    int left=0; for(int i=0;i<2000;i++) left+=heap[i].refs;
    assert(left==5); printf("program table ok, %d reused addresses\n",reused); return 0;
}
