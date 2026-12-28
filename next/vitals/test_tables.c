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
int main(int c,char **a) { return c!=2 ? 2 : a[1][0]=='h' ? hair() : 2; }
