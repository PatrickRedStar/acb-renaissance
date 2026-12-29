/* CPU: весь слой на подставном устройстве D3D9. Чтение сеток, выбор мест, рисование, возврат состояния при любом отказе.
   Настоящего D3D, шейдеров и картинки здесь нет. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint32_t DWORD, UINT; typedef int32_t INT, HRESULT; typedef uint8_t BYTE; typedef uint16_t WORD; typedef int D3DPRIMITIVETYPE, D3DRENDERSTATETYPE, D3DSAMPLERSTATETYPE, BOOL;
typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;
typedef struct { int refs, size, key, cut; BYTE *data; } Obj;
typedef Obj IDirect3DVertexBuffer9, IDirect3DIndexBuffer9, IDirect3DVertexDeclaration9, IDirect3DVertexShader9, IDirect3DPixelShader9, IDirect3DBaseTexture9, IDirect3DTexture9;
typedef struct { WORD Stream, Offset; BYTE Type, Method, Usage, UsageIndex; } D3DVERTEXELEMENT9;
typedef struct { int Format, Pool; UINT Size; } D3DVERTEXBUFFER_DESC, D3DINDEXBUFFER_DESC;
#define IDirect3DPixelShader9_AddRef(o) ((o)->refs++)
enum { MAXD3DDECLLENGTH = 64, D3DPT_TRIANGLELIST = 4, D3DPOOL_MANAGED = 1, D3DFMT_INDEX16 = 101, D3DUSAGE_WRITEONLY = 8, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096, D3DDECLTYPE_SHORT4 = 7, D3DDECLTYPE_UBYTE4 = 5, D3DDECLUSAGE_POSITION = 0, D3DDECLUSAGE_BLENDWEIGHT = 1, D3DDECLUSAGE_BLENDINDICES = 2, D3DDECLUSAGE_NORMAL = 3, D3DTADDRESS_WRAP = 1, D3DCULL_NONE = 1,
       D3DRS_ALPHATESTENABLE = 0, D3DRS_ALPHABLENDENABLE, D3DRS_ZWRITEENABLE, D3DRS_CULLMODE, D3DRS_ZENABLE, D3DRS_ZFUNC, D3DRS_STENCILENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_BLENDOP, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1, D3DRS_DEPTHBIAS, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, RS_N, D3DCMP_GREATEREQUAL = 7, D3DCMP_LESSEQUAL = 4, D3DBLENDOP_ADD = 1, D3DBLEND_ZERO = 1, D3DBLEND_INVSRCALPHA = 6, D3DSAMP_ADDRESSU = 0, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MAXANISOTROPY, D3DSAMP_SRGBTEXTURE, SM_N };
typedef struct { float vc[32][4], pc[140][4]; Obj *vb, *ib, *dc, *vs, *ps, *tx[4]; UINT of, st; DWORD rs[RS_N], sm[4][SM_N]; BOOL b[16]; } State;
typedef struct Dev { const struct Vtbl *lpVtbl; State s; int calls, fail, draws, tris, glows, shades; } Dev; struct Vtbl { HRESULT (*GetPixelShader)(Dev *, Obj **); };
static int set(Dev *d) { return ++d->calls == d->fail ? -1 : 0; }
static Obj *ref(Obj *o) { if (o) o->refs++; return o; }
#define DROP(x) do { if (x) (x)->refs--; } while (0)
#define KEEP(x) ((x)->refs++)
#define UNKEEP(x) DROP(x)
#define REL(T) static void T##_Release(T *o) { o->refs--; }
REL(IDirect3DVertexBuffer9) REL(IDirect3DIndexBuffer9) REL(IDirect3DVertexDeclaration9) REL(IDirect3DPixelShader9) REL(IDirect3DBaseTexture9)
static int IDirect3DDevice9_GetStreamSource(Dev *d, int i, Obj **v, UINT *o, UINT *s) { (void)i; *v = ref(d->s.vb); *o = d->s.of; *s = d->s.st; return 0; }
static int IDirect3DDevice9_SetStreamSource(Dev *d, int i, Obj *v, UINT o, UINT s) { (void)i; if (set(d)) return -1; d->s.vb = v; d->s.of = o; d->s.st = s; return 0; }
static int IDirect3DDevice9_GetStreamSourceFreq(Dev *d, int i, UINT *f) { (void)d; (void)i; *f = 1; return 0; }
#define GETSET(N, F) static int IDirect3DDevice9_Get##N(Dev *d, Obj **v) { *v = ref(d->s.F); return 0; } static int IDirect3DDevice9_Set##N(Dev *d, Obj *v) { if (set(d)) return -1; d->s.F = v; return 0; }
GETSET(Indices, ib) GETSET(VertexDeclaration, dc) GETSET(VertexShader, vs)
static int rawPS(Dev *d, Obj **v) { *v = ref(d->s.ps); return 0; } static const struct Vtbl vtbl = { rawPS };
#define IDirect3DDevice9_GetPixelShader rawPS
static int baseSP(Dev *d, Obj *p) { if (set(d)) return -1; d->s.ps = p; return 0; }
static int IDirect3DDevice9_GetVertexShaderConstantB(Dev *d, int r, BOOL *v, int n) { memcpy(v, d->s.b + r, n*sizeof *v); return 0; } static int IDirect3DDevice9_SetVertexShaderConstantB(Dev *d, int r, const BOOL *v, int n) { if (set(d)) return -1; memcpy(d->s.b + r, v, n*sizeof *v); return 0; }
static int IDirect3DDevice9_GetTexture(Dev *d, int i, Obj **v) { *v = ref(d->s.tx[i]); return 0; }
static int IDirect3DDevice9_SetTexture(Dev *d, int i, void *v) { if (set(d)) return -1; d->s.tx[i] = v; return 0; }
#define CONST(N, F, M) static int IDirect3DDevice9_Get##N(Dev *d, int r, float *v, int n) { CHECK(r + n <= M); memcpy(v, d->s.F[r], 16*n); return 0; } static int IDirect3DDevice9_Set##N(Dev *d, int r, const float *v, int n) { CHECK(r + n <= M); if (set(d)) return -1; memcpy(d->s.F[r], v, 16*n); return 0; }
CONST(VertexShaderConstantF, vc, 32) CONST(PixelShaderConstantF, pc, 140)
static int IDirect3DDevice9_GetRenderState(Dev *d, int r, DWORD *v) { *v = d->s.rs[r]; return 0; }
static int IDirect3DDevice9_SetRenderState(Dev *d, int r, DWORD v) { if (set(d)) return -1; d->s.rs[r] = v; return 0; }
static int IDirect3DDevice9_GetSamplerState(Dev *d, int i, int r, DWORD *v) { *v = d->s.sm[i][r]; return 0; }
static int IDirect3DDevice9_SetSamplerState(Dev *d, int i, int r, DWORD v) { if (set(d)) return -1; d->s.sm[i][r] = v; return 0; }
static Obj *mk(int size) { Obj *o = calloc(1, sizeof *o); o->refs = 1; o->size = size; o->data = calloc(1, size + 1); return o; }
static int IDirect3DDevice9_CreateVertexBuffer(Dev *d, UINT z, DWORD u, DWORD f, int p, Obj **o, void *h) { (void)d; (void)u; (void)f; (void)p; (void)h; *o = mk(z); return 0; }
static int IDirect3DDevice9_CreateIndexBuffer(Dev *d, UINT z, DWORD u, int f, int p, Obj **o, void *h) { (void)d; (void)u; (void)f; (void)p; (void)h; *o = mk(z); return 0; }
static int IDirect3DDevice9_CreatePixelShader(Dev *d, const DWORD *c, Obj **o) { (void)d; CHECK(c[0] == 0xffff0300u); *o = mk(4); return 0; }
static int lockB(Obj *o, UINT at, UINT n, void **p) { CHECK(at + n <= (UINT)o->size); *p = o->data + at; return 0; }
#define IDirect3DVertexBuffer9_Lock(o, a, n, p, f) lockB(o, a, n, p)
#define IDirect3DIndexBuffer9_Lock(o, a, n, p, f) lockB(o, a, n, p)
static void IDirect3DVertexBuffer9_Unlock(Obj *o) { (void)o; }
static void IDirect3DIndexBuffer9_Unlock(Obj *o) { (void)o; }
static int IDirect3DVertexBuffer9_GetDesc(Obj *o, D3DVERTEXBUFFER_DESC *e) { e->Pool = 1; e->Size = o->size; return 0; }
static int IDirect3DIndexBuffer9_GetDesc(Obj *o, D3DINDEXBUFFER_DESC *e) { e->Pool = 1; e->Format = 101; e->Size = o->size; return 0; }
static int IDirect3DVertexDeclaration9_GetDeclaration(Obj *o, D3DVERTEXELEMENT9 *e, UINT *n) { (void)o; const D3DVERTEXELEMENT9 k[3] = { { 0, 0, 7, 0, 0, 0 }, { 0, 8, 5, 0, 3, 0 }, { 0xFF, 0, 17, 0, 0, 0 } }; memcpy(e, k, sizeof k); *n = 3; return 0; }
static const char *env[2], *lamps = "1", *cloth; static int bare;      /* bare: an unset ACB_PROPS stays unset, as in the game; otherwise the old cases ask for street items */
static DWORD GetEnvironmentVariableA(const char *n, char *o, DWORD z) { if (!strcmp(n, "ACB_LANTERNS") || !strcmp(n, "ACB_CLOTH")) { const char *v = n[4] == 'L' ? lamps : cloth; if (!v) return 0; strcpy(o, v); return 1; } CHECK(!strcmp(n, "ACB_PROPS") || !strcmp(n, "ACB_HANGING")); const char *e = env[n[4] == 'H']; if (!e && n[4] == 'P' && !bare) e = "1"; if (!e || strlen(e) >= z) return 0; strcpy(o, e); return (DWORD)strlen(o); }
#define GetProcessHeap() 0
#define HeapAlloc(h, f, n) malloc(n)
#define HeapFree(h, f, p) free(p)
static int cmF; static float cmW[12]; static int frameNo, busy, ltF = -999; static float ltDay; static Obj decl_, *bd = &decl_; static char lastLog[400];
static void Log(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(lastLog, sizeof lastLog, f, a); va_end(a); }
static float sinf_(float x) { return sinf(x); } static float sq(float x) { return sqrtf(x); } static float ab(float x) { return fabsf(x); } static int fl(float x) { return (int)floorf(x); }
static void unit(DWORD c, float *o) { for (int i = 0; i < 3; i++) o[i] = ((int)(c >> 8*i & 255) - 127)*.00787402f; }
static void wpos(const float *W, const float *q, float *o) { for (int i = 0; i < 3; i++) o[i] = W[4*i]*q[0] + W[4*i+1]*q[1] + W[4*i+2]*q[2] + W[4*i+3]; }
static int vbFits(Obj *v, UINT o, UINT n) { return o <= (UINT)v->size && n <= v->size - o; }
#define MS 1000
static unsigned long long clock_; static unsigned long long tsc(void) { return clock_; }
static int mainPass = 1; static int inMain(Dev *d) { (void)d; return mainPass; }
static DWORD samples(Obj *p) { (void)p; return 3; } static Obj hostPS, lastPS, otherPS, sunPS, darkPS, darkWall, softPS; static DWORD psHash(Obj *p) { return p == &hostPS ? 0x90aab900u : p == &darkWall ? 0x7bccb436u : p == &lastPS ? 0xc1463849u : 7; }
/* Как в игре: 90aab900 и sunPS читают всё солнце, darkWall и darkPS только свет помещения, у otherPS нет ни того ни другого. В шейдере есть и таблица имён, её читать не надо. */
static HRESULT IDirect3DPixelShader9_GetFunction(Obj *p, void *o, UINT *z) {
    static const BYTE dark[] = { 12, 16, 17, 24, 25, 26, 27, 28, 29, 87, 88, 89 }, sun[] = { 52, 53, 64, 65, 74, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 115 }; DWORD *a = o; UINT n = 0; int lit = p == &hostPS || p == &sunPS, in = lit || p == &darkPS || p == &darkWall; a[n++] = 0xFFFF0300; a[n++] = 0x0002FFFE; a[n++] = 0x42415443; a[n++] = 0xFFFF;
    #define TEX(i) a[n++] = 0x0200001F, a[n++] = 0x90000000, a[n++] = 0xA00F0800 | (i)
    TEX(0); TEX(1); if (in) TEX(12); if (lit) { TEX(6); TEX(14); TEX(15); }
    for (UINT i = 0; in && i < sizeof dark; i++) a[n++] = 0x02000001, a[n++] = 0x800F0000, a[n++] = 0xA0E40000 | dark[i]; for (UINT i = 0; lit && i < sizeof sun; i++) a[n++] = 0x02000001, a[n++] = 0x800F0000, a[n++] = 0xA0E40000 | sun[i];
    a[n++] = 0xFFFF; CHECK(n*4 <= *z); *z = 4*n; return 0; }
typedef struct { Obj *ps, *sh; int fr; } Sps; static Sps Su[4096]; static int suL; static Obj *suPass; static Obj *sunOf(struct Dev *d, Obj *p) { (void)d; return p == &hostPS ? &softPS : p; } static void EnterCriticalSection(int *l) { CHECK(!*l); *l = 1; } static void LeaveCriticalSection(int *l) { CHECK(*l); *l = 0; }
static int coloured = 1; static int matchVS(Dev *d, UINT z, DWORD k) { (void)d; return coloured ? z == 1680 && k == 0x4d76bef0u : z == 1668 && k == 0x3ca97557u; }
static DWORD HdKey(void *x) { return ((Obj *)x)->key; }
/* Настоящие заголовки всех карт слоя в порядке prTex: сторона, высота, формат, мипы, размер файла. realMaps сверяет их с файлами на диске.
   broken: 1 — короткий, 2 — чужой заголовок, 3 — обрыв чтения, 4 — файла нет; bad — у какой карты, -1 — у всех. */
typedef struct { int Pitch; void *pBits; } D3DLOCKED_RECT; typedef Obj IDirect3DTexture9; typedef struct File *HANDLE; struct File { DWORD at; };
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
enum { GENERIC_READ = 1, FILE_SHARE_READ = 1, OPEN_EXISTING = 3, MAX_PATH = 260, D3DFMT_DXT1 = 0x31545844, D3DFMT_DXT3 = 0x33545844, D3DFMT_DXT5 = 0x35545844 };
static const DWORD maps[][6] = {
    { 0x4e8ba9ea, 2048, 2048, D3DFMT_DXT5, 12, 5592452 }, { 0x22ed1b1d, 2048, 2048, D3DFMT_DXT1, 12, 2796236 }, { 0x59f46c5f, 1024, 1024, D3DFMT_DXT5, 11, 1398148 }, { 0x2ad49864, 1024, 1024, D3DFMT_DXT1, 11, 699084 },
    { 0x60ce713b, 512, 512, D3DFMT_DXT1, 10, 174796 }, { 0x9fa29af2, 2048, 2048, D3DFMT_DXT1, 12, 2796236 }, { 0x1bb4e1c3, 1024, 1024, D3DFMT_DXT1, 11, 699084 }, { 0x570e5e63, 1024, 1024, D3DFMT_DXT1, 11, 699084 },
    { 0x3c525312, 512, 512, D3DFMT_DXT1, 10, 174796 }, { 0xb702a80c, 1024, 1024, D3DFMT_DXT1, 11, 699084 }, { 0x5309fd24, 512, 512, D3DFMT_DXT1, 10, 174796 }, { 0x0973bfdc, 512, 512, D3DFMT_DXT1, 10, 174796 },
    { 0x8480020e, 512, 512, D3DFMT_DXT1, 10, 174796 }, { 0xaa762694, 2048, 2048, D3DFMT_DXT5, 12, 5592452 }, { 0xa2398d5f, 1024, 1024, D3DFMT_DXT1, 11, 699084 }, { 0xd4c240b2, 1024, 1024, D3DFMT_DXT5, 11, 1398148 },
    { 0x11c86c9c, 1024, 1024, D3DFMT_DXT1, 11, 699084 }, { 0x75edb025, 1024, 1024, D3DFMT_DXT5, 11, 1398148 }, { 0xf7ea57be, 512, 1024, D3DFMT_DXT1, 11, 349564 }, { 0x401fef72, 1024, 1024, D3DFMT_DXT1, 11, 699084 } };
enum { NMAPS = sizeof maps/sizeof *maps };
static const char *dir = "C:\\game\\"; static int files, broken, bad = -1, opened, readMax, readNow; static BYTE wants(DWORD i) { return (BYTE)(i*7 + (i >> 9)); }
static int fault(int k) { return bad < 0 || bad == opened ? broken == k : 0; }
static DWORD level(const DWORD *m, DWORD l, DWORD *line) { DWORD w = m[1] >> l, h = m[2] >> l; if (!w) w = 1; if (!h) h = 1; *line = (w + 3)/4*(m[3] == D3DFMT_DXT1 ? 8 : 16); return *line*((h + 3)/4); }
static HANDLE CreateFileA(const char *p, DWORD a, DWORD b, void *c, DWORD e, DWORD f, void *g) { (void)a; (void)b; (void)c; (void)e; (void)f; (void)g; CHECK(strlen(p) == 8 + 19 && !strcmp(p + 23, ".tex")); DWORD k = (DWORD)strtoul(p + 15, 0, 16); for (opened = 0; opened < NMAPS && maps[opened][0] != k; opened++) {} CHECK(opened < NMAPS); if (fault(4)) return INVALID_HANDLE_VALUE; files++; return calloc(1, sizeof(struct File)); }
static int CloseHandle(HANDLE h) { files--; free(h); return 1; } static DWORD GetFileSize(HANDLE h, void *p) { (void)h; (void)p; return maps[opened][5] - fault(1); }
static int ReadFile(HANDLE h, void *o, DWORD n, DWORD *g, void *p) { (void)p; const DWORD *m = maps[opened], H[5] = { fault(2) ? 7 : 0x31304448, m[1], m[2], m[3], m[4] }; readNow += n; if (fault(3) && h->at > 20) { *g = 0; return 1; } CHECK(h->at + n <= m[5]); for (DWORD i = 0; i < n; i++) ((BYTE *)o)[i] = h->at + i < 20 ? ((const BYTE *)H)[h->at + i] : wants(h->at + i); h->at += n; *g = n; return 1; }
static int IDirect3DDevice9_CreateTexture(Dev *d, UINT w, UINT h, UINT m, DWORD u, DWORD f, int p, Obj **o, void *s) { const DWORD *q = maps[opened]; (void)d; (void)u; (void)s; CHECK(w == q[1] && h == q[2] && m == q[4] && f == q[3] && p == 1); *o = mk(q[5] - 20); (*o)->key = opened; return 0; }
static int IDirect3DTexture9_LockRect(Obj *o, DWORD l, D3DLOCKED_RECT *k, void *r, DWORD f) { (void)r; (void)f; DWORD at = 0, line; for (DWORD i = 0; i < l; i++) at += level(maps[o->key], i, &line); level(maps[o->key], l, &line); k->Pitch = line; k->pBits = o->data + at; return 0; }
static void IDirect3DTexture9_UnlockRect(Obj *o, DWORD l) { (void)o; (void)l; }
typedef struct { struct { float world[12]; } id; float scale; } SwOld;
static int swPass(Dev *d, SwOld *o) { memcpy(o->id.world, d->s.vc[8], 48); const float *w = o->id.world; o->scale = sqrtf(w[0]*w[0] + w[1]*w[1] + w[2]*w[2]); return 1; }
static float seen[4096][3]; static int nseen; static Obj *drawn_; static DWORD srgb_;
static HRESULT baseU(Dev *d, int t, UINT n, const void *v, UINT z);
static HRESULT base0(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    (void)t; (void)mi; CHECK(busy && !b && d->s.st == sizeof(V) && d->s.dc == bd && nv*sizeof(V) == (UINT)d->s.vb->size && (s + 3*n)*2 <= (UINT)d->s.ib->size && d->s.tx[0] && d->s.tx[1]);
    float q = d->s.pc[128][0]; CHECK((q == .5f || q == .72f || q == .6f) && d->s.pc[128][1] == q && d->s.pc[128][2] == q && d->s.pc[128][3] == 1);      /* 2*карта*c128: яркость как у вещей игры */
    if (set(d)) return -1;
    /* Точка сетки обязана попасть в одно место экрана через обе матрицы. Камера: P = W, масштаб 1. */
    const V *v = (const V *)d->s.vb->data + nv/2; for (int i = 0; i < 3; i++) { float a = 0, c = 0; for (int k = 0; k < 3; k++) { a += d->s.vc[i][k]*v->p[k]/262136; c += d->s.vc[8+i][k]*v->p[k]/262136; } a += d->s.vc[i][3]; c += d->s.vc[8+i][3] - d->s.pc[12][i]; CHECK(fabsf(a - c) < .002f); if (nseen < 4096) seen[nseen][i] = d->s.vc[8+i][3]; }
    if (nseen < 4096) nseen++;
    d->s.tx[1]->cut |= d->s.rs[D3DRS_ALPHATESTENABLE] ? 2 : 1; d->draws++; d->tris += n; drawn_ = d->s.ps; srgb_ = d->s.sm[1][D3DSAMP_SRGBTEXTURE]; CHECK(!d->s.b[15]); if (d->s.ps != &hostPS) d->glows++; return 0; }
#include "props_d9.h"
static HRESULT baseU(Dev *d, int t, UINT n, const void *v, UINT z) {      /* пятна: места от глаза, цвет не прибавляется, глубина не пишется */
    const V *q = v; const DWORD *k = d->s.rs; (void)t; CHECK(busy && z == sizeof(V) && n == (UINT)pr.nsh/3 && n <= 2*PR_ACTIVE && d->s.ps == pr.ps[0] && d->s.vs == pr.vs && d->s.dc == bd && !d->s.b[15]);
    CHECK(k[D3DRS_ZENABLE] && k[D3DRS_ZFUNC] == D3DCMP_LESSEQUAL && !k[D3DRS_ZWRITEENABLE] && k[D3DRS_ALPHABLENDENABLE] && k[D3DRS_SRCBLEND] == D3DBLEND_ZERO && k[D3DRS_DESTBLEND] == D3DBLEND_INVSRCALPHA && k[D3DRS_COLORWRITEENABLE] == 7 && !k[D3DRS_COLORWRITEENABLE1]);
    d->s.vb = 0; d->s.st = 0; if (set(d)) return -1;      /* настоящий вызов сбрасывает поток */
    for (UINT i = 0; i < 3*n; i++) { float w[3], a = 0; for (int r = 0; r < 3; r++) { w[r] = d->s.vc[8+r][3]; a = d->s.vc[r][3]; for (int c = 0; c < 3; c++) { w[r] += d->s.vc[8+r][c]*q[i].p[c]/262136; a += d->s.vc[r][c]*q[i].p[c]/262136; } CHECK(fabsf(a - (w[r] - d->s.pc[12][r])) < .002f); } CHECK(w[2] > 4.8f && w[2] < 6.5f && (q[i].c >> 24) < 240); }
    d->shades++; return 0; }

static Dev D = { .lpVtbl = &vtbl }; static Obj ground_, stone_, vs_, dc_;
typedef struct { short p[4]; DWORD n; } G;
static struct { Obj *vb, *ib; int key; } M[40];
#define WX 640.f
#define WY (-160.f)
static float host[12];
static void quadMesh(int i, float p[4][3], DWORD n, Obj *t) {      /* в осях камня: повёрнут на 90°, масштаб 2 */
    M[i].vb = mk(4*sizeof(G)); M[i].ib = mk(12); M[i].key = t->key; for (int k = 0; k < 4; k++) { G *g = (G *)M[i].vb->data + k; float q[3]; for (int c = 0; c < 3; c++) { q[c] = 0; for (int r = 0; r < 3; r++) q[c] += host[4*r+c]*(p[k][r] - host[4*r+3])/4; g->p[c] = (short)lrintf(q[c]/(3.81481e-6f*600)); } g->p[3] = 600; g->n = n; }
    const WORD x[6] = { 0, 1, 2, 0, 2, 3 }; memcpy(M[i].ib->data, x, 12); }
static void bind(int i) {
    D.s.vb = M[i].vb; D.s.ib = M[i].ib; D.s.of = 0; D.s.st = sizeof(G); D.s.dc = &dc_; D.s.vs = &vs_; D.s.ps = &hostPS; D.s.sm[1][D3DSAMP_SRGBTEXTURE] = 1; D.s.tx[0] = &stone_; D.s.tx[1] = i ? &stone_ : &ground_; }
static int ending = 1;      /* чем кончается кадр: 0 ничем, 1 лужа, 2 последнее рисование прохода */
static void frame(void) {
    if (readNow > readMax) readMax = readNow; readNow = 0; frameNo++; cmF = frameNo; cmW[11] = 1; for (int i = 0; i < 3; i++)      /* всё в кадре */ { bind(i); for (int k = 0; k < 3; k++) for (int c = 0; c < 4; c++) D.s.vc[k][c] = host[4*k+c] - (c == 3 ? D.s.pc[12][k] : 0); D.s.vc[3][3] = 100;
        prNote(&D, 0, 0, 4, 0, 2); if (i == 1) { State a = D.s; D.calls = D.draws = D.tris = D.glows = D.shades = 0; prDraw(&D, D3DPT_TRIANGLELIST); CHECK(!busy);
            if (ending) { DWORD zw = D.s.rs[D3DRS_ZWRITEENABLE]; prContact(&D, 0); CHECK(!D.shades); if (ending == 1) prContact(&D, 1); else { D.s.rs[D3DRS_ZWRITEENABLE] = 0; D.s.ps = &otherPS; prContact(&D, 0); CHECK(!D.shades); D.s.ps = &lastPS; prContact(&D, 0); D.s.rs[D3DRS_ZWRITEENABLE] = zw; D.s.ps = &hostPS; } int once = D.shades; prContact(&D, 1); CHECK(D.shades == once && !busy); } if (!D.fail) CHECK(!memcmp(&a, &D.s, sizeof a)); else if (D.calls >= D.fail) CHECK(pr.error); int same_ = memcmp(&a, &D.s, sizeof a) == 0; if (D.fail && pr.error && !same_) CHECK(strstr(lastLog, "restore") && !strstr(lastLog, "restore 0")); } } }
static void scene(void) {
    for (int k = 0; k < 140; k++) for (int c = 0; c < 4; c++) D.s.pc[k][c] = .01f*k + .001f*c; for (int k = 0; k < 32; k++) for (int c = 0; c < 4; c++) D.s.vc[k][c] = k + .1f*c;
    const float w[12] = { 0, -2, 0, WX + 3, 2, 0, 0, WY + 20, 0, 0, 2, 6 }; memcpy(host, w, sizeof w); memcpy(D.s.vc[8], w, sizeof w);
    D.s.pc[12][0] = WX + 6; D.s.pc[12][1] = WY + 20; D.s.pc[12][2] = 6.7f; D.s.rs[D3DRS_ZWRITEENABLE] = 1; D.s.rs[D3DRS_CULLMODE] = 3; D.s.rs[D3DRS_COLORWRITEENABLE] = 15; D.s.b[15] = 0; for (int i = 0; i < 4; i++) D.s.sm[i][0] = D.s.sm[i][1] = 3;
    ground_.key = 0x55b92664; stone_.key = 0x11111111;
    float g[4][3] = { { WX - 1, WY, 5 }, { WX + 14, WY, 5 }, { WX + 14, WY + 40, 5 }, { WX - 1, WY + 40, 5 } }, s[4][3] = { { WX + .5f, WY, 4.8f }, { WX + .5f, WY + 40, 4.8f }, { WX + .5f, WY + 40, 12 }, { WX + .5f, WY, 12 } };
    quadMesh(0, g, 0x00FF7F7F, &ground_); quadMesh(1, s, 0x007F007F, &stone_);
    float top[4][3] = { { WX - 8, WY, 12 }, { WX + .5f, WY, 12 }, { WX + .5f, WY + 40, 12 }, { WX - 8, WY + 40, 12 } }; quadMesh(2, top, 0x00FF7F7F, &stone_); }      /* местная -y = мировая +x */
/* Одна улица, сетки приходят в разном порядке и с разной задержкой, камера идёт по-разному. Набор и форма висящего одни и те же, показанное на глазах не исчезает и не меняется: поправка ждёт, пока отвернутся. */
static void order(void) {
    enum { N = 30, RUNS = 5 }; static const int mix[RUNS] = { 1, 7, 11, 13, 17 }; static struct { PrSpot s; int nv; V v[PR_MAXV]; } K[RUNS][PR_ACTIVE]; static PrSpot was[PR_ACTIVE]; int n[RUNS] = {0}; scene(); int b = 3; env[0] = "0"; env[1] = 0; lamps = 0;
    { float g[4][3] = { { WX - 1, WY, 5 }, { WX + 14, WY, 5 }, { WX + 14, WY + 40, 5 }, { WX - 1, WY + 40, 5 } }; quadMesh(b++, g, 0x00FF7F7F, &ground_); }
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) { float y = WY + 5*i, x = WX + .5f + (k == 1 ? .03f : k == 2 ? .012f*(i % 3) : 0), z = k ? 7.4f + 2.3f*(k - 1) : 4.8f, s[4][3] = { { x, y, z }, { x, y + 5, z }, { x, y + 5, z + (k ? 2.3f : 2.6f) }, { x, y, z + (k ? 2.3f : 2.6f) } }; quadMesh(b++, s, 0x007F007F, &stone_); }      /* кладка в три ряда, ряды чуть выступают */
    for (int k = 0; k < 2; k++) { float y = WY + 13 + 14*k, s[4][3] = { { WX + .5f, y, 4.8f }, { WX + 3.5f, y, 4.8f }, { WX + 3.5f, y, 12 }, { WX + .5f, y, 12 } }; quadMesh(b++, s, 0x00007F7F, &stone_); }      /* простенки: во внутреннем углу спорят две стены */
    { float x = WX + .5f, o = x + .14f, u = WY + 40, p[3][4][3] = { { { o, WY, 8.6f }, { o, u, 8.6f }, { o, u, 8.75f }, { o, WY, 8.75f } }, { { x, WY, 8.75f }, { o, WY, 8.75f }, { o, u, 8.75f }, { x, u, 8.75f } }, { { x, WY, 8.6f }, { o, WY, 8.6f }, { o, u, 8.6f }, { x, u, 8.6f } } }; for (int k = 0; k < 3; k++) quadMesh(b++, p[k], k ? 0x00FF7F7F : 0x007F007F, &stone_); }      /* карниз: через него ложится ткань */
    CHECK(b == 3 + N); for (int r = 0; r < RUNS; r++) { cloth = "1"; int shown = 0, seen[PR_ACTIVE] = {0}; frameNo += 777*r + 5; for (int f = 0; f < 9000; f++) { readNow = 0; frameNo++; cmF = frameNo; memset(cmW, 0, sizeof cmW); int away = f >= 6500 && f < 6600; cmW[11] = away ? -99 : 1; float w = f < 6000 ? 1 - f/6000.f : 0; D.s.pc[12][0] = WX + 6 + 3*w*(r & 1); D.s.pc[12][1] = WY + 20 + (r & 1 ? -16 : 16)*w*(r > 0); D.s.pc[12][2] = 6.7f;
            for (int j = 0; j < N; j++) { int i = r & 1 ? N - 1 - j : (j*mix[r] + r) % N; if (f < (i*37*(r + 3) % 11)*60*(r > 0)) continue; bind(3 + i); D.s.tx[1] = i ? &stone_ : &ground_; for (int k = 0; k < 3; k++) for (int c = 0; c < 4; c++) D.s.vc[k][c] = host[4*k+c] - (c == 3 ? D.s.pc[12][k] : 0); D.s.vc[3][3] = 100; prNote(&D, 0, 0, 4, 0, 2); }
            bind(4); for (int k = 0; k < 3; k++) for (int c = 0; c < 4; c++) D.s.vc[k][c] = host[4*k+c] - (c == 3 ? D.s.pc[12][k] : 0); D.s.vc[3][3] = 100; prDraw(&D, D3DPT_TRIANGLELIST);
            for (int i = 0; i < PR_ACTIVE; i++) { const PrItem *q = &prItem[i]; float far_ = fabsf(was[i].p[1] - D.s.pc[12][1]); if (seen[i] && far_ < 20 && !away) CHECK(q->used && !q->dead && !memcmp(&q->spot, &was[i], sizeof was[i])); seen[i] = q->used && !q->dead; if (seen[i]) { was[i] = q->spot; shown = 1; } } }
        CHECK(shown); for (int i = 0; i < PR_ACTIVE; i++) if (prItem[i].used && fabsf(prItem[i].spot.p[1] - WY - 20) < 14) { K[r][n[r]].s = prItem[i].spot; K[r][n[r]].nv = prItem[i].own.nv; if (prItem[i].own.v) memcpy(K[r][n[r]].v, prItem[i].own.v->data, prItem[i].own.nv*sizeof(V)); n[r]++; } prRelease(); }
    for (int r = 1; r < RUNS; r++) { CHECK(n[r] == n[0]); for (int i = 0; i < n[0]; i++) { int hit = 0; for (int j = 0; j < n[r]; j++) hit |= !memcmp(&K[0][i].s, &K[r][j].s, sizeof(PrSpot)) && K[0][i].nv == K[r][j].nv && !memcmp(K[0][i].v, K[r][j].v, K[0][i].nv*sizeof(V)); CHECK(hit); } }
    printf("street in %d mesh orders: the same %d hanging items\n", RUNS, n[0]); int hung[2] = {0}; for (int i = 0; i < n[0]; i++) hung[K[0][i].s.kind == PR_DRAPE]++; CHECK(hung[0] > 3 && hung[1]);
    cloth = 0; for (int f = 0; f < 3000; f++) { readNow = 0; frameNo++; cmF = frameNo; cmW[11] = 1; for (int i = 0; i < N; i++) { bind(3 + i); D.s.tx[1] = i ? &stone_ : &ground_; prNote(&D, 0, 0, 4, 0, 2); } bind(4); prDraw(&D, D3DPT_TRIANGLELIST); }      /* без ACB_CLOTH=1 ткани нет, плющ на месте */
    { int k[2] = {0}; for (int i = 0; i < PR_ACTIVE; i++) if (prItem[i].used) k[prItem[i].spot.kind == PR_DRAPE]++; CHECK(k[0] > 3 && !k[1]); } prRelease(); lamps = "1"; env[0] = env[1] = 0; scene(); }
static int refs(void) { return M[0].vb->refs + M[0].ib->refs + M[1].vb->refs + M[1].ib->refs + M[2].vb->refs + M[2].ib->refs + vs_.refs + dc_.refs + stone_.refs + ground_.refs + hostPS.refs + lastPS.refs + otherPS.refs + sunPS.refs + darkPS.refs + darkWall.refs + softPS.refs; }
/* Файлы на диске: сперва карты сборки (PROPS_MAPS), потом установленные. Чего нет, о том говорим вслух. */
static void realMaps(void) {
    char base[2][700]; const char *e = getenv("PROPS_MAPS"), *home = getenv("HOME"); snprintf(base[0], 700, "%s", e ? e : ""); snprintf(base[1], 700, "%s/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_hd", home ? home : "");
    for (int b = 0; b < 2; b++) { int n = 0; for (int i = 0; i < NMAPS; i++) { char p[800]; DWORD h[5]; snprintf(p, sizeof p, "%s/%08x.tex", base[b], maps[i][0]); FILE *f = base[b][0] ? fopen(p, "rb") : 0; if (!f) continue; n++;
            CHECK(fread(h, 4, 5, f) == 5 && h[0] == 0x31304448); for (int k = 1; k < 5; k++) if (h[k] != maps[i][k]) { printf("map %08x: header %d is %u, the table says %u\n", maps[i][0], k, h[k], maps[i][k]); CHECK(0); } fseek(f, 0, SEEK_END); CHECK(ftell(f) == (long)maps[i][5]); fclose(f); }
        printf("real maps, %s: %d of %d compared\n", b ? "installed" : "PROPS_MAPS", n, NMAPS); } }
/* Кадр из нескольких рисований игры разными шейдерами: сколько раз и чем нарисован слой. */
static int crowd(Obj *const *p, int n) {
    int times = 0; readNow = 0; frameNo++; for (int i = 0; i < n; i++) { bind(1); D.s.ps = p[i]; if (p[i] != &hostPS && p[i] != &darkWall) D.s.sm[1][D3DSAMP_SRGBTEXTURE] = 0; for (int k = 0; k < 3; k++) for (int c = 0; c < 4; c++) D.s.vc[k][c] = host[4*k+c] - (c == 3 ? D.s.pc[12][k] : 0); D.s.vc[3][3] = 100;
        State a = D.s; D.draws = 0; prDraw(&D, D3DPT_TRIANGLELIST); times += D.draws > 0; CHECK(!busy && !pr.error && !memcmp(&a, &D.s, sizeof a)); } return times; }
/* Туннель: стен 90aab900 в кадре нет, а предметы рядом стоят. Каждый кадр они обязаны быть нарисованы, и ровно один раз. */
static void tunnel(void) {
    Obj *many[200]; for (int i = 0; i < 200; i++) many[i] = &darkPS; Su[700].ps = &hostPS; Su[2900].ps = &darkWall; Su[2901].ps = &otherPS; for (int i = 0; i < 4000; i++) frame(); CHECK(pr.drawn >= 4);      /* шейдер стены без солнца найден заранее, на улице */
    CHECK(crowd(many, 200) == 1 && drawn_ == &darkWall && srgb_ == 1);      /* первый же кадр без улицы */
    for (int i = 0; i < 50; i++) CHECK(crowd(many, 3) == 1 && drawn_ == &darkWall); CHECK(crowd((Obj *[]){ &darkWall }, 1) == 1 && drawn_ == &darkWall);
    /* выход на улицу: сперва попадается вещь из туннеля, со второго кадра ждём солнца */
    Obj *mix[] = { &otherPS, &darkPS, &sunPS, &sunPS, &hostPS }; CHECK(crowd(mix, 5) == 1); CHECK(crowd(mix, 5) == 1 && drawn_ == &hostPS); suPass = &hostPS; CHECK(crowd(mix, 5) == 1 && drawn_ == &hostPS); suPass = 0;
    for (int i = 0; i < 3; i++) CHECK(crowd(mix + 3, 1) == (i > 0)); CHECK(drawn_ == &hostPS); suPass = &sunPS; CHECK(crowd(mix + 3, 1) == 1 && drawn_ == &softPS); suPass = 0;      /* стена другого материала: шейдер свой, тень мягкая */
    CHECK(!crowd(mix, 1)); mainPass = 0; CHECK(!crowd(many, 200)); mainPass = 1; prRelease(); memset(Su, 0, sizeof Su); }
/* Свет неба предметов — всегда от стены, даже когда кадр ведёт другой материал с другими числами. Нет стены 2 секунды — берём, что есть. */
static void sky(void) {
    Obj *sun[] = { &sunPS }, *wall[] = { &hostPS }; float (*c)[4] = D.s.pc; float old = c[24][0]; for (int i = 0; i < 1500; i++) frame();
    for (int i = 0; i < 300; i++) { c[24][0] = .5f; crowd(wall, 1); } CHECK(fabsf(pr.amb[0] - .5f) < .001f);
    for (int i = 0; i < 300; i++) { c[24][0] = i % 60 < 30 ? .9f : .5f; crowd(i % 60 < 30 ? sun : wall, 1); CHECK(fabsf(pr.amb[0] - .5f) < .001f); }
    for (int i = 0; i < 400; i++) { c[24][0] = .9f; crowd(sun, 1); } CHECK(fabsf(pr.amb[0] - .9f) < .001f);
    for (int i = 0; i < 200; i++) { frameNo++; for (int k = 0; k < 2; k++) { bind(1); D.s.ps = k ? &hostPS : &sunPS; c[24][0] = k ? .5f : .9f; for (int q = 0; q < 3; q++) for (int e = 0; e < 4; e++) D.s.vc[q][e] = host[4*q+e] - (e == 3 ? c[12][q] : 0); D.s.vc[3][3] = 100; prDraw(&D, D3DPT_TRIANGLELIST); } } CHECK(fabsf(pr.amb[0] - .5f) < .001f);      /* стена идёт в кадре после того, кто его ведёт */
    c[24][0] = old; D.s.ps = &hostPS; prRelease(); }
/* Пока слой помнит ответ о шейдере, адрес не может достаться другому. Просроченных не держим. */
static void pins(void) {
    static Obj brief; int r = brief.refs; crowd((Obj *[]){ &brief, &hostPS }, 2); CHECK(brief.refs == r + 1); for (int i = 0; i < 200; i++) { crowd((Obj *[]){ &hostPS }, 1); CHECK(brief.refs == r + 1); }
    for (int i = 0; i < 200; i++) crowd((Obj *[]){ &hostPS }, 1); CHECK(brief.refs == r); crowd((Obj *[]){ &brief, &hostPS }, 2); prRelease(); CHECK(brief.refs == r); D.s.ps = &hostPS; }
/* Пока отбор треугольников растянут на кадры, из памяти может уйти другая сетка. Отобрать надо то же, что без перерыва. */
static void resume(void) {
    static PrFace f[2000]; int n[2]; PrSlot s = { { 10, 10, 9 }, { 1, 0, 0 }, 9, 0, 1, 1, 1 }; frameNo += 5000; for (int i = 0; i < 2000; i++) { float y = 9 + (i % 40)*.05f, z = .1f + (i/40)*.05f; f[i] = (PrFace){ .p = { 10, y, z, 10, y + .05f, z, 10, y, z + .05f }, .n = { 1, 0, 0 } }; }
    for (int cut = 0; cut < 2; cut++) { pr.f = f; pr.nf = 2000; memset(prRec, 0, sizeof prRec); for (int k = 0; k < 3; k++) { PrRec *e = &prRec[5 + k]; e->id = k + 1; e->st = 1; e->seen = frameNo; e->at = k ? 100 + 900*(k - 1) : 0; e->n = k ? 900 : 100; e->read = frameNo - 1000; for (int j = 0; j < 3; j++) { e->lo[j] = j == 2 ? 0 : 9; e->hi[j] = 12; } }
        pr.late = 0; if (!cut) prRec[5].st = 2; prList(); prStart(&s, 1, 0, -1, 0); prSlice = 1; prEnd = 0; clock_ = 1; int r = prGather(); CHECK(r == PR_MORE); if (cut) prRec[5].st = 2; for (int i = 0; i < 100 && r == PR_MORE; i++) { prList(); r = prGather(); } CHECK(!r); n[cut] = prJob.n; }
    clock_ = 0; prSlice = 0; pr.f = 0; pr.nf = 0; memset(prRec, 0, sizeof prRec); memset(&prJob, 0, sizeof prJob); CHECK(n[0] > 1000 && n[0] == n[1]); }
int main(void) {
    CHECK(NMAPS == PR_TEX); for (int i = 0; i < PR_TEX; i++) CHECK(prTex[i] == maps[i][0]); realMaps();
    scene(); int r0 = refs();
    env[0] = env[1] = "0"; for (int i = 0; i < 300; i++) frame(); CHECK(!pr.nf && !D.draws && !pr.vs); prRelease(); CHECK(refs() == r0);
    /* без ACB_PROPS=1 уличных предметов нет: сквозь них можно пройти, владелец их отверг */
    bare = 1; env[0] = 0; env[1] = "0"; for (int i = 0; i < 300; i++) frame(); CHECK(!pr.nf && !D.draws && !pr.vs); prRelease(); CHECK(refs() == r0); bare = 0;
    /* без ACB_LANTERNS=1 фонарей нет, ткань и плющ остаются */
    for (int k = 0; k < 2; k++) { int n[2] = {0}; lamps = k ? "1" : 0; env[0] = "0"; env[1] = 0; for (int i = 0; i < 1500; i++) frame(); for (int i = 0; i < PR_ACTIVE; i++) if (prItem[i].used) n[prItem[i].spot.kind == PR_LANTERN]++; CHECK(n[0] && !n[1] == !k); prRelease(); } CHECK(refs() == r0); env[1] = "0";
    /* выключатели независимы */
    env[0] = 0; for (int i = 0; i < 1500; i++) frame(); CHECK(pr.drawn >= 4 && !pr.hungDrawn && D.shades == 1); prRelease();
    env[0] = "0"; env[1] = 0; for (int i = 0; i < 1500; i++) frame(); CHECK(pr.hungDrawn >= 1 && pr.hungDrawn == pr.drawn && !D.shades); prRelease(); CHECK(refs() == r0); env[0] = 0; order(); r0 = refs(); resume(); sky(); pins(); CHECK(refs() == r0);
    for (int i = 0; i < 4000; i++) frame();
    printf("mock street: %d active, %d drawn (%d hanging), %d triangles, %d draw calls, %d shadow batch\n", pr.count, pr.drawn, pr.hungDrawn, pr.tris, D.draws + D.shades, D.shades);
    CHECK(pr.count >= 4 && pr.drawn >= 4 && !pr.error && pr.drawn <= PR_ACTIVE && D.draws + D.shades <= PR_CALLS && D.shades == 1 && pr.calls == D.draws + D.shades && pr.tris <= PR_ACTIVE*PR_MAXT);
    CHECK(!files && readMax <= PR_CHUNK && pr.tex == PR_TEX); for (int i = 0; i < PR_TEX; i++) for (int k = 0; k < pr.t[i]->size; k++) CHECK((BYTE)pr.t[i]->data[k] == wants(20 + k));      /* кусками, но байт в байт */
    PrItem keep[PR_ACTIVE]; memcpy(keep, prItem, sizeof keep); int n = pr.count;
    { int put = pr.put; for (int i = 0; i < 1500; i++) frame(); CHECK(pr.put == put && pr.count == n); }      /* стоим: ничего не появляется и не пропадает */
    /* камера ходит: места те же самые */
    for (int i = 0; i < 2000; i++) { D.s.pc[12][1] = WY + 20 + 12*sinf(i*.01f); D.s.pc[12][0] = WX + 6 + 3*sinf(i*.017f); frame(); }
    for (int i = 0; i < PR_ACTIVE; i++) if (keep[i].used) { int hit = 0; for (int j = 0; j < PR_ACTIVE; j++) hit |= prItem[j].used && !memcmp(&prItem[j].spot, &keep[i].spot, sizeof(PrSpot)); CHECK(hit); }
    CHECK(pr.count >= n);
    for (int i = 0; i < PR_TEX; i++) CHECK(!pr.t[i]->cut || pr.t[i]->cut == (i == 13 ? 2 : 1)); CHECK(pr.t[13]->cut);      /* по альфе режется только плющ */
    /* камера отвернулась, а рядом ходят люди: у каждого своя матрица каждый кадр. Прочитанная земля должна пережить этот поток. */
    { int soil = 0, now = 0, got = pr.got; for (int i = 0; i < PR_MESHES; i++) soil += prRec[i].st == 1 && prRec[i].n && prRec[i].flag & PR_FGROUND; CHECK(soil);
      for (int i = 0; i < 400; i++) { frameNo++; bind(1); for (int j = 0; j < 300; j++) { D.s.vc[8][3] = WX + 5 + .001f*j; D.s.vc[9][3] = WY + .01f*i; prNote(&D, 0, 0, 4, 0, 2); } } memcpy(D.s.vc[8], host, sizeof host);
      for (int i = 0; i < PR_MESHES; i++) now += prRec[i].st == 1 && prRec[i].n && prRec[i].flag & PR_FGROUND; CHECK(now == soil && !pr.lost); frame(); CHECK(pr.got == got); }
    /* полупрозрачная земля годится, полупрозрачная стена нет */
    for (int k = 0; k < 2; k++) { memset(prRec, 0, sizeof prRec); int skip = pr.skip[PR_XBLEND]; for (int i = 0; i < 60; i++) { frameNo++; bind(k); D.s.rs[D3DRS_ALPHABLENDENABLE] = 1; prNote(&D, 0, 0, 4, 0, 2); D.s.rs[D3DRS_ALPHABLENDENABLE] = 0; } int live = 0; for (int i = 0; i < PR_MESHES; i++) live += prRec[i].st == 1 && prRec[i].n; CHECK(live == !k && pr.skip[PR_XBLEND] == skip + k); }
    memset(prRec, 0, sizeof prRec); pr.nf = 0; for (int i = 0; i < 300; i++) frame();
    /* ночь: без солнца 60 кадров стекло разгорается, днём гаснет */
    CHECK(pr.night > .9f); for (int i = 0; i < 300; i++) { ltF = frameNo; ltDay = 1.2f; frame(); } CHECK(pr.night < .01f); ltF = -999;
    /* без луж хватает последнего рисования прохода, без обоих тени пропадают молча */
    ending = 2; frame(); CHECK(D.shades == 1); ending = 0; frame(); CHECK(!D.shades); { int m_ = pr.shLost; frame(); CHECK(pr.shLost == m_ + 1 || frameNo % 600 == 0); } ending = 1; frame(); CHECK(D.shades == 1);
    /* второй проход и камень без цвета вершин */
    mainPass = 0; frame(); CHECK(!D.draws); mainPass = 1; coloured = 0; frame(); CHECK(D.draws && pr.drawn); coloured = 1;
    /* уход далеко: всё снято, возвращение: те же места */
    D.s.pc[12][0] = WX + 400; for (int i = 0; i < 5; i++) frame(); CHECK(!pr.count && !D.draws); D.s.pc[12][0] = WX + 6; D.s.pc[12][1] = WY + 20; for (int i = 0; i < 4000; i++) frame();
    { int gone = 0; for (int i = 0; i < PR_ACTIVE; i++) if (keep[i].used) { int hit = 0; for (int j = 0; j < PR_ACTIVE; j++) hit |= prItem[j].used && fabsf(prItem[j].spot.p[0] - keep[i].spot.p[0]) + fabsf(prItem[j].spot.p[1] - keep[i].spot.p[1]) < .004f && prItem[j].spot.kind == keep[i].spot.kind; CHECK(hit || keep[i].spot.kind < PR_KINDS); gone += !hit; } CHECK(gone < 5); }      /* у уличных запас у стены зависит от того, какая группа встала первой */
    /* отказ каждого по очереди изменяющего вызова */
    int calls; D.fail = 0; frame(); calls = D.calls; CHECK(calls > 90); for (int k = 1; k <= calls; k++) { bind(1); State a = D.s; D.fail = k; frame(); CHECK(pr.error); D.fail = 0; pr.error = 0; D.s = a; frame(); CHECK(pr.drawn && !pr.error); }
    prForget(1); CHECK(refs() == r0 + 2);      /* держим шейдер вершин и шейдер стены */
    prRelease(); /* одна плохая карта снимает только свои предметы: корзину, а не слой. Причины: обрыв, чужой файл, короткий, нет файла */
    for (broken = 1; broken < 5; broken++) { bad = 18; for (int i = 0; i < 2500; i++) frame(); CHECK(!pr.error && !files && !prL.t && pr.tex == PR_TEX && !pr.t[18] && pr.t[19] && pr.drawn >= 4 && pr.hungDrawn); for (int i = 0; i < PR_ACTIVE; i++) CHECK(!prItem[i].used || prItem[i].spot.kind != PR_BASKET); prRelease(); }
    tunnel(); CHECK(refs() == r0);
    broken = 4; bad = -1; for (int i = 0; i < 1500; i++) frame(); CHECK(!pr.error && !files && !pr.count && !D.draws); prRelease();      /* нет ни одной карты: пусто, но без сбоя */
    broken = 0; for (int i = 0; i < 2; i++) frame(); CHECK(files == 1); prRelease(); CHECK(!files);      /* испорченная карта выключает слой, выход посреди чтения закрывает файл */
    CHECK(refs() == r0 && !pr.count && !pr.vs); printf("failures injected into %d calls, props draw OK\n", calls); return 0;
}
