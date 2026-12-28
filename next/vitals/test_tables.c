/* The real tables of blades.c, cut out by test_tables.py, on made-up buffers. Each part exits with 0 only without its bug. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef unsigned DWORD,UINT; typedef int INT,HRESULT; typedef unsigned short WORD; typedef unsigned char BYTE;
typedef struct { char *data; UINT size; } Buffer;
typedef Buffer IDirect3DVertexBuffer9,IDirect3DIndexBuffer9; typedef int IDirect3DVertexDeclaration9,IDirect3DVertexShader9,IDirect3DPixelShader9,IUnknown;
typedef struct { WORD Stream,Offset; BYTE Type,Method,Usage,UsageIndex; } D3DVERTEXELEMENT9; typedef struct { UINT Size; } D3DVERTEXBUFFER_DESC;
typedef struct { Buffer *vb,*ib; UINT st; const D3DVERTEXELEMENT9 *el; UINT ne; } Dev;
enum { MAXD3DDECLLENGTH=64,D3DLOCK_READONLY=16,D3DLOCK_NOOVERWRITE=4096,D3DDECLUSAGE_POSITION=0,D3DDECLUSAGE_NORMAL=3,D3DDECLUSAGE_TEXCOORD=5,D3DDECLUSAGE_TANGENT=6,D3DDECLUSAGE_COLOR=10,D3DDECLTYPE_UBYTE4=5,D3DDECLTYPE_SHORT4=7 };
static int failIndex,heap; static int one;
#define Log(...) ((void)0)
#define GetProcessHeap() 0
static void *HeapAlloc(int h,int f,size_t n) { (void)h;(void)f; heap++; return malloc(n); }
static void HeapFree(int h,int f,void *p) { (void)h;(void)f; heap--; free(p); }
#define IDirect3DDevice9_GetStreamSource(d,i,o,a,s) (*(o)=(i)?0:(d)->vb,*(a)=0,*(s)=(d)->st,0)
#define IDirect3DDevice9_GetIndices(d,o) (*(o)=(d)->ib,0)
#define IDirect3DDevice9_GetVertexDeclaration(d,o) (*(o)=&one,0)
#define IDirect3DVertexDeclaration9_GetDeclaration(c,e,n) (memcpy(e,d->el,d->ne*sizeof *(e)),*(n)=d->ne,0)
#define IDirect3DVertexBuffer9_Release(x) 0
#define IDirect3DIndexBuffer9_Release(x) 0
#define IDirect3DVertexDeclaration9_Release(x) 0
#define IDirect3DVertexBuffer9_Lock(b,a,n,p,f) (*(p)=(b)->data+(a),0)
#define IDirect3DIndexBuffer9_Lock(b,a,n,p,f) (failIndex?1:(*(p)=(b)->data+(a),0))
#define IDirect3DVertexBuffer9_Unlock(b) 0
#define IDirect3DIndexBuffer9_Unlock(b) 0
#define IDirect3DVertexBuffer9_GetDesc(b,e) ((e)->Size=(b)->size,0)
#define CHECK(x) do { if(!(x)) { printf("%s\n",#x); return 1; } } while(0)
#include "cut.h"
static char hairData[32*8],groundData[24*4]; static WORD groundIx[6]={0,1,2,0,2,3};
static int hair(void) {
    static const D3DVERTEXELEMENT9 el[]={{0,0,10,0,0,0},{0,24,5,0,2,0},{0,28,8,0,1,0},{0xFF,0,0,0,0,0}}; static Buffer b[200];
    Dev d={0,0,32,el,4}; for(int i=0;i<8;i++) ((short*)(hairData+32*i))[2]=(short)(1000*i);
    for(int i=0;i<200;i++) b[i]=(Buffer){hairData,sizeof hairData};
    for(int i=0;i<64;i++) { frameNo++; d.vb=b+i; CHECK(swayCheck(&d,0,8,1)==i); }
    Sw[5].m=6; Sw[6].m=64; Sw[7].m=1;
    /* All 64 in use: the table keeps them. */
    d.vb=b+64; swayCheck(&d,0,8,1); CHECK(nme==64 && Me[0].vb==b);
    /* 1..63 stay in view, 0 went with its district: the new hair takes its place, moving hair keeps its state. */
    for(int j=0;j<400;j++) { frameNo++; for(int i=1;i<64;i++) { d.vb=b+i; swayCheck(&d,0,8,1); } }
    d.vb=b+64; swayCheck(&d,0,8,1); int k=swayCheck(&d,0,8,1); CHECK(k>=0 && Me[k].vb==b+64 && nme==64);
    CHECK(Sw[5].m==6 && Sw[6].m==1 && Sw[7].m==0 && Me[0].vb==b+63);
    return 0;
}
static int ground(int retry) {
    static const D3DVERTEXELEMENT9 el[]={{0,0,7,0,0,0},{0,8,5,0,3,0},{0,12,5,0,6,0},{0,16,7,0,5,0},{0xFF,0,0,0,0,0}}; static Buffer v[9000]; static Buffer x={(char*)groundIx,sizeof groundIx};
    Dev d={0,&x,24,el,5}; static const short at[4][2]={{0,0},{9,0},{9,9},{0,9}};
    for(int i=0;i<4;i++) { short *q=(short*)(groundData+24*i); q[0]=at[i][0]; q[1]=at[i][1]; q[3]=30000; }
    for(int i=0;i<9000;i++) v[i]=(Buffer){groundData,sizeof groundData};
    frameNo=1000; d.vb=v; if(retry) {      /* a failed index lock is tried again */
        failIndex=1; CHECK(!patchOf(&d,0,0,4,0,2) && !heap); failIndex=0; frameNo+=200; CHECK(patchOf(&d,0,0,4,0,2)); return 0; }
    CHECK(patchOf(&d,0,0,4,0,2)); Ce[3].p=(int)(patchOf(&d,0,0,4,0,2)-Pt)+1; Ce[3].at=9;
    /* Every place taken by districts left behind, all with the same content: new ground still gets grass and its own key. */
    for(int i=1;i<9000;i++) { d.vb=v+i; frameNo+=i%40==0; patchOf(&d,0,0,4,0,2); }
    frameNo+=1000; int got=0; for(int i=8801;i<9000;i++) { d.vb=v+i; Patch *p=patchOf(&d,0,0,4,0,2); got+=p && p->vb==v+i; } CHECK(got==199);
    /* The copies of ground nobody sees go, cells with them, and seen ground stays. */
    d.vb=v+5; Patch *p=patchOf(&d,0,0,4,0,2); CHECK(p); for(int j=0;j<9000;j++) { frameNo++; CHECK(patchOf(&d,0,0,4,0,2)==p); }
    CHECK(heap==1); CHECK(!Ce[3].at);
    d.vb=v+7; p=patchOf(&d,0,0,4,0,2); CHECK(p && p->v && heap==2);      /* and comes back */
    return 0;
}
static int lone(void *p) { (void)p; return 1; }
static int shaders(void) {
    struct { void *sh,*key; } L[1]={{(void*)0x12340,(void*)0x50}}; int n=1; frameNo=50;
    CHECK(!ripe(L[0].sh)); frameNo+=30; CHECK(ripe(L[0].sh));
    SWEEP(L,n,key) CHECK(!n);
    frameNo+=100; CHECK(!ripe((void*)0x12340)); frameNo+=29; CHECK(!ripe((void*)0x12340)); frameNo++; CHECK(ripe((void*)0x12340));
    return 0;
}
int main(int c,char **a) { return c!=2 ? 2 : a[1][0]=='h' ? hair() : a[1][0]=='g' ? ground(0) : a[1][0]=='r' ? ground(1) : shaders(); }
