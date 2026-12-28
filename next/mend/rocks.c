/* grass-rocks: a frame in the order of the game. Shadows, people and the rock come before the ground with its blades; no blade may grow through the rock. */
#define DWORD_T unsigned
#include "fake.h"
#include <math.h>
#define max(a, b) ((a) > (b) ? (a) : (b))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define MS 4700000ull
static float ab(float x) { return x < 0 ? -x : x; } static int fl(float x) { int i = (int)x; return i > x ? i - 1 : i; }
enum { D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_ZWRITEENABLE, D3DRS_COLORWRITEENABLE, D3DLOCK_READONLY = 0, D3DLOCK_NOOVERWRITE = 0, D3DPOOL_MANAGED = 1, D3DFMT_INDEX16 = 101, D3DDECLTYPE_SHORT4 = 7, D3DDECLUSAGE_POSITION = 0, D3DDECLUSAGE_BLENDWEIGHT, D3DDECLUSAGE_BLENDINDICES, MAXD3DDECLLENGTH = 64 };
typedef struct { int MultiSampleType; } D3DSURFACE_DESC; typedef struct { int Pool; } D3DVERTEXBUFFER_DESC; typedef struct { int Pool, Format; } D3DINDEXBUFFER_DESC; typedef struct { int Stream, Offset, Type, Usage, UsageIndex; } D3DVERTEXELEMENT9;
typedef struct { float p[3]; } V; typedef struct { Obj *v, *i; UINT st, nv, n; float at[3]; } Mesh; typedef struct { Mesh *m; int ms; float cam[4]; } Dev;
static Obj ps_ = { 9 }, rt_ = { 9 }, dc_ = { 9 }; static unsigned long long ftC; static int blades, made; static DWORD need;
static int inMain(Dev *d) { return d->ms == 4; }
#define HeapAlloc(h, f, n) malloc(n)
#define IDirect3DDevice9_GetPixelShader(d, o) (IUnknown_AddRef(*(o) = &ps_), 0)
#define IDirect3DDevice9_GetRenderTarget(d, i, o) (IUnknown_AddRef(*(o) = &rt_), now = (d), 0)
#define IDirect3DDevice9_GetVertexDeclaration(d, o) (IUnknown_AddRef(*(o) = &dc_), 0)
#define IDirect3DDevice9_GetRenderState(d, s, v) (*(v) = (s) >= D3DRS_ZWRITEENABLE, 0)
#define IDirect3DDevice9_GetPixelShaderConstantF(d, i, c, n) (memcpy(c, (d)->cam, 16), 0)
#define IDirect3DDevice9_GetIndices(d, o) (IUnknown_AddRef(*(o) = (d)->m->i), 0)
#define IDirect3DSurface9_GetDesc(s, e) ((e)->MultiSampleType = now->ms)
#define IDirect3DVertexBuffer9_GetDesc(b, e) ((e)->Pool = D3DPOOL_MANAGED)
#define IDirect3DIndexBuffer9_GetDesc(b, e) ((e)->Pool = D3DPOOL_MANAGED, (e)->Format = D3DFMT_INDEX16)
#define IDirect3DVertexBuffer9_Unlock(b) 0
#define IDirect3DIndexBuffer9_Unlock(b) 0
static Dev *now;
static int take(Obj *b, UINT o, UINT n, void **p) { CHECK(o + n <= b->size); *p = b->data + o; return 0; }
#define IDirect3DVertexBuffer9_Lock(b, o, n, p, f) take(b, o, n, p)
#define IDirect3DIndexBuffer9_Lock(b, o, n, p, f) take(b, o, n, p)
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int k, Obj **v, UINT *o, UINT *s) { IUnknown_AddRef(*v = d->m->v); *o = 0; *s = d->m->st; return 0; }
static HRESULT IDirect3DDevice9_GetVertexShaderConstantF(Dev *d, int k, float *w, int n) { memset(w, 0, 48); for (int i = 0; i < 3; i++) w[5*i] = 1, w[4*i+3] = d->m->at[i]; return 0; }
static HRESULT IDirect3DVertexDeclaration9_GetDeclaration(Obj *o, D3DVERTEXELEMENT9 *e, UINT *n) { memset(e, 0, 2*sizeof *e); e[0].Type = D3DDECLTYPE_SHORT4; e[1].Stream = 0xFF; *n = 2; return 0; }
#include "cut.h"
static Mesh mesh(UINT st, float x, float y, int nv, const float (*p)[3], int n, const WORD *x3) { Mesh m = { newObj(nv*st), newObj(n*6), st, nv, n, { x, y, 0 } }; for (int i = 0; i < nv; i++) { short *q = (short *)(m.v->data + i*st); for (int k = 0; k < 3; k++) q[k] = (short)lrintf(p[i][k]/(262*3.81481e-6f)); q[3] = 262; } memcpy(m.i->data, x3, n*6); return m; }
static void draw(Dev *d, Mesh *m, int ms) { d->m = m; d->ms = ms; coverNote(d, 0, 0, m->nv, 0, m->n); }
static Mesh rock, wall, bridge, ground, man; static Dev dev = { 0, 0, { 8, 4, 2 } };
static void frame(void) { frameNo++; ftC = 0; draw(&dev, &rock, 0); for (int i = 0; i < 40; i++) { man.at[0] = 9 + i*.1f + frameNo*.01f; draw(&dev, &man, 4); } draw(&dev, &rock, 4); draw(&dev, &wall, 4); draw(&dev, &bridge, 4); draw(&dev, &ground, 4); blades += 100; present(); }
static int hidden(Cell *c, float x, float y) { coverCell(c, &Pt[1]); return nbn && covered(Pt[1].W, x, y, 0, .13f); }
int main(void) {
    static const float box[8][3] = { { -.4f, -.4f, 0 }, { .4f, -.4f, 0 }, { .4f, .4f, 0 }, { -.4f, .4f, 0 }, { -.35f, -.35f, .12f }, { .35f, -.35f, .12f }, { .35f, .35f, .12f }, { -.35f, .35f, .12f } };      /* 12 cm high, its sides at 67 degrees */
    static const WORD bi[] = { 4,5,6, 4,6,7, 0,1,5, 0,5,4, 1,2,6, 1,6,5, 2,3,7, 2,7,6, 3,0,4, 3,4,7 };
    static const float up[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 3 }, { -1, 0, 3 } }, high[4][3] = { { -1, -1, 2 }, { 1, -1, 2 }, { 1, 1, 2 }, { -1, 1, 2 } }, flat[4][3] = { { 0, 0, .05f }, { 16, 0, .05f }, { 16, 16, .05f }, { 0, 16, .05f } }; static const WORD qi[] = { 0,1,2, 0,2,3 };
    rock = mesh(20, 10, 5, 8, box, 10, bi); wall = mesh(24, 9, 7, 4, up, 2, qi); bridge = mesh(24, 11, 7, 4, high, 2, qi); ground = mesh(24, 0, 0, 4, flat, 2, qi); man = mesh(32, 0, 5, 8, box, 10, bi);
    Pt[1].vb = ground.v; Pt[1].n = 2; for (int i = 0; i < 3; i++) Pt[1].W[5*i] = 1, Pt[1].hi[i] = i < 2 ? 16 : .1f;
    Cell *c = &Ce[5]; c->p = 2; c->x = 2; c->y = 1; c->at = 1;      /* 8..12, 4..8, grown before the rock was known */
    for (int i = 0; i < 40; i++) frame();
    CHECK(hidden(c, 10, 5)); CHECK(c->old);      /* in the middle, and the cell is to be planted again */
    CHECK(hidden(c, 10.38f, 5)); CHECK(!hidden(c, 10.42f, 5));      /* under the steep side; right beside it the grass stays */
    CHECK(!hidden(c, 9, 7.03f)); CHECK(!hidden(c, 11, 7)); CHECK(!hidden(c, 9, 5));      /* at a wall, under a bridge, on open ground */
    int used = 0, was = ntc; for (int i = 0; i < NCV; i++) used += Cv[i].id != 0; CHECK(used <= 4);      /* people and shadows take no place */
    for (int i = 0; i < 200; i++) { dev.cam[0] = i/8 & 1 ? 24 : 8; frame(); } CHECK(ntc == was); CHECK(hidden(c, 10, 5));      /* read again and again, stored once */
    return 0; }
