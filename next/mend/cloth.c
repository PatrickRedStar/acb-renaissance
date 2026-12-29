/* cloth-nature-1 and -5: the real cloth() on a made-up cape: a 10x20 sheet, 15 loose triangles and spare vertices, so the counts are Ezio's (275, 357). */
#include "fake.h"
#include <math.h>
#include <smmintrin.h>
enum { D3DUSAGE_DYNAMIC = 512, D3DUSAGE_WRITEONLY = 8, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096, D3DPOOL_MANAGED = 1, D3DFMT_INDEX16 = 101, D3DPT_TRIANGLELIST = 4, HEAP_ZERO_MEMORY = 8, MAXD3DDECLLENGTH = 64 };
typedef struct { UINT Size, Usage; } D3DVERTEXBUFFER_DESC; typedef struct { WORD Stream, Offset; BYTE Type, Method, Usage, UsageIndex; } D3DVERTEXELEMENT9;
typedef struct { Obj *v[2], *ib, *dc; UINT o[2], st[2]; } Dev; static int busy, drawn; static Obj *shown[2]; static DWORD tick; static DWORD GetTickCount(void) { return tick; }
static void *GetProcessHeap(void) { return 0; } static void *HeapAlloc(void *h, int f, size_t n) { return calloc(1, n); }
static HRESULT mkBuf(UINT n, Obj **o) { *o = newObj(n); return 0; }
#define IDirect3DDevice9_CreateVertexBuffer(d, n, u, f, p, o, x) mkBuf(n, o)
#define IDirect3DDevice9_CreateIndexBuffer(d, n, u, f, p, o, x) mkBuf(n, o)
static HRESULT lock(Obj *v, UINT o, UINT n, void **p) { CHECK(o + n <= v->size); *p = v->data + o; return 0; }
#define IDirect3DVertexBuffer9_Lock(v, o, n, p, f) lock(v, o, n, p)
#define IDirect3DIndexBuffer9_Lock(v, o, n, p, f) lock(v, o, n, p)
#define IDirect3DVertexBuffer9_Unlock(v) (void)(v)
#define IDirect3DIndexBuffer9_Unlock(v) (void)(v)
#define IDirect3DVertexBuffer9_GetDesc(v, e) ((e)->Size = (v)->size, (e)->Usage = (v)->usage, 0)
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int k, Obj **v, UINT *o, UINT *s) { *v = d->v[k]; if (*v) IUnknown_AddRef(*v); *o = d->o[k]; *s = d->st[k]; return 0; }
static HRESULT IDirect3DDevice9_SetStreamSource(Dev *d, int k, Obj *v, UINT o, UINT s) { d->v[k] = v; d->o[k] = o; d->st[k] = s; return 0; }
#define IDirect3DDevice9_GetIndices(d, p) (IUnknown_AddRef(*(p) = (d)->ib), 0)
#define IDirect3DDevice9_SetIndices(d, p) ((d)->ib = (p), 0)
#define IDirect3DDevice9_GetVertexDeclaration(d, p) (IUnknown_AddRef(*(p) = (d)->dc), 0)
static HRESULT IDirect3DVertexDeclaration9_GetDeclaration(Obj *o, D3DVERTEXELEMENT9 *e, UINT *n) { *n = o->size/sizeof *e; memcpy(e, o->data, o->size); return 0; }
static HRESULT IDirect3DDevice9_GetVertexShaderConstantF(Dev *d, int i, float *w, int n) { memset(w, 0, 48); w[0] = w[5] = w[10] = 1; return 0; }
static HRESULT base(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) { drawn++; shown[0] = d->v[0]; shown[1] = d->v[1]; return 0; }
#include "cape.h"
enum { NV = 275, NT = 357, GX = 10, GY = 20 }; static WORD ix[NT*3]; static BYTE CG_275[NV]; static WORD CL_275[586];
#define CLNOSKIRT
#include "cut.h"
static float P[NV][6];
static void pose(int f) { float t = f/60.f; for (int i = 0; i < NV; i++) { int x = i%GX, y = i/GX; float *p = P[i]; if (i >= 245) x = y = 0; else if (i >= 200) { int j = i - 200; x = 12 + j%3; y = 4 + j/3 + (j%3 == 1); } p[0] = x*.07f + t; p[1] = .02f*sinf(t*2 + y*.3f)*y/GY; p[2] = 1.6f - y*.07f; p[3] = 0; p[4] = 1; p[5] = 0; CG_275[i] = i >= 245 ? 0 : y*7; } }
static int near_(void) { if (!drawn || shown[0]->size == NV*24) return 0; float *w = (float *)shown[0]->data; for (int i = 0; i < 200; i++) for (int j = 0; j < 3; j++) if (!(fabsf(w[6*i+j] - P[i][j]) < .4f)) return 0; return 1; }      /* our cloth, and it hangs where the cape is */
int main(void) { int n = 0; pose(0);
    for (int y = 0; y < GY - 1; y++) for (int x = 0; x < GX - 1; x++) { int a = y*GX + x; WORD q[6] = { a, a + 1, a + GX, a + 1, a + GX + 1, a + GX }; memcpy(ix + n, q, sizeof q); n += 6; } for (int i = 200; i < 245; i++) ix[n++] = i; CHECK(n == NT*3);
    { static BYTE seen[NV][NV]; int m = 0; for (int i = 0; i < NT; i++) for (int j = 0; j < 3; j++) { int a = ix[3*i+j], b = ix[3*i+(j+1)%3]; if (a > b) { int t = a; a = b; b = t; } if (seen[a][b]++) continue; float l = 0; for (int k = 0; k < 3; k++) l += (P[a][k]-P[b][k])*(P[a][k]-P[b][k]); CL_275[m++] = (WORD)(sqrtf(l)*1000 + .5f); } CHECK(m == 586); }
    D3DVERTEXELEMENT9 one[2] = { { 0, 0, 2 }, { 255 } }, two[3] = { { 0, 0, 2 }, { 1, 0, 1, 0, 5 }, { 255 } }; Obj *d1 = newObj(sizeof one), *d2 = newObj(sizeof two); memcpy(d1->data, one, sizeof one); memcpy(d2->data, two, sizeof two);
    Dev d = { 0 }; d.v[0] = newObj(NV*24); d.v[0]->usage = D3DUSAGE_DYNAMIC; d.st[0] = 24; d.ib = newObj(sizeof ix); memcpy(d.ib->data, ix, sizeof ix); d.dc = d1; HRESULT r; Dev was = d;
#define FRAME(f) (frameNo = (f), tick = (f)*17, pose(f))
#define DRAW (memcpy(d.v[0]->data, P, sizeof P), drawn = 0, cloth(&d, 0, 0, NV, 0, NT, &r))
#ifdef CASE_cloth_nature_1
    float junk[] = { NAN, INFINITY, 1e30f, 5e4f, 30 }; int f = 1;
    for (int k = 0; k < 5; k++) { for (int i = 0; i < 60; i++, f++) { FRAME(f); CHECK(DRAW == 1 && near_()); }
        FRAME(f); P[105][k%3] = junk[k]; int a = DRAW, b = DRAW; f++;
        FRAME(f); CHECK(DRAW == 1 && near_()); f++;
        CHECK(!a && !b); }      /* every pass of the bad frame was the game's */
    FRAME(f); P[0][1] = NAN; CHECK(DRAW == 0); for (int j = 0; j < 3; j++) CHECK(hrP[j] == hrP[j]);
#else
    Obj *uv = newObj(NV*8), *foreign = newObj(64); for (int i = 0; i < NV; i++) { float *u = (float *)(uv->data + i*8); u[0] = i%GX/9.f; u[1] = i/GX/19.f; }
    FRAME(1); d.v[1] = uv; d.st[1] = 8; CHECK(DRAW == 1 && shown[1] == uv);      /* a depth pass: its layout has no stream 1 */
    d.dc = d2; CHECK(DRAW == 1 && shown[1] != uv); Cloth *c = Ci[0].c; for (int i = NV; i < c->nrv; i++) for (int z = 0; z < 2; z++) { float *u = (float *)shown[1]->data, *g = (float *)uv->data; CHECK(fabsf(u[2*i+z] - .5f*(g[2*c->rv[i][1]+z] + g[2*c->rv[i][2]+z])) < 1e-5f); }
    d.dc = d1; d.v[1] = foreign; CHECK(DRAW == 1 && shown[1] == foreign); d.dc = d2; CHECK(DRAW == 0);      /* a foreign short buffer matters only to a pass that reads it */
    CHECK(d.st[1] == 8 && d.v[1] == foreign);
#endif
    CHECK(d.v[0] == was.v[0] && d.st[0] == 24 && d.ib == was.ib && d.v[0]->refs == 1 && d.ib->refs == 1); return 0; }
