/* CPU: замена горшка на подставном устройстве. Что бы ни отказало, горшок нарисован ровно один раз: гладкий или игры. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint32_t DWORD, UINT; typedef int32_t INT, HRESULT; typedef uint8_t BYTE; typedef uint16_t WORD;
typedef struct { int size; BYTE *data; } Obj; typedef Obj IDirect3DVertexBuffer9, IDirect3DIndexBuffer9, IDirect3DVertexDeclaration9;
typedef struct { WORD Stream, Offset; BYTE Type, Method, Usage, UsageIndex; } D3DVERTEXELEMENT9;
enum { MAXD3DDECLLENGTH = 64, D3DPT_TRIANGLELIST = 4, D3DPOOL_MANAGED = 1, D3DFMT_INDEX16 = 101, D3DUSAGE_WRITEONLY = 8, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096, D3DRS_ZENABLE = 0, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DCMP_LESS = 2, D3DCMP_EQUAL, D3DCMP_LESSEQUAL };
typedef struct Dev { Obj *v[2], *i, *dc; UINT o[2], s[2]; DWORD rs[3]; int fail, calls, smooth; } Dev;
static int step(Dev *d) { return ++d->calls == d->fail ? -1 : 0; }
static int IDirect3DDevice9_GetStreamSource(Dev *d, int k, Obj **v, UINT *o, UINT *s) { *v = d->v[k]; *o = d->o[k]; *s = d->s[k]; return 0; }
static int IDirect3DDevice9_SetStreamSource(Dev *d, int k, Obj *v, UINT o, UINT s) { if (step(d)) return -1; d->v[k] = v; d->o[k] = o; d->s[k] = s; return 0; }
static int IDirect3DDevice9_GetIndices(Dev *d, Obj **v) { *v = d->i; return 0; }
static int IDirect3DDevice9_SetIndices(Dev *d, Obj *v) { if (step(d)) return -1; d->i = v; return 0; }
static int IDirect3DDevice9_GetVertexDeclaration(Dev *d, Obj **v) { *v = d->dc; return 0; }
static int IDirect3DDevice9_GetRenderState(Dev *d, int k, DWORD *v) { *v = d->rs[k]; return 0; }
static Obj *mk(int n) { Obj *o = calloc(1, sizeof *o); o->size = n; o->data = calloc(1, n + 1); return o; }
static int noMemory; static int make(UINT n, Obj **o) { if (noMemory) return -1; *o = mk(n); return 0; }
#define IDirect3DDevice9_CreateVertexBuffer(d, n, u, f, p, o, h) make(n, o)
#define IDirect3DDevice9_CreateIndexBuffer(d, n, u, f, p, o, h) make(n, o)
static int lockB(Obj *o, UINT at, UINT n, void **p) { CHECK(at + n <= (UINT)o->size); *p = o->data + at; return 0; }
#define IDirect3DVertexBuffer9_Lock(o, a, n, p, f) lockB(o, a, n, p)
#define IDirect3DIndexBuffer9_Lock(o, a, n, p, f) lockB(o, a, n, p)
#define IDirect3DVertexBuffer9_Unlock(o) (void)(o)
#define IDirect3DIndexBuffer9_Unlock(o) (void)(o)
#define IDirect3DVertexBuffer9_Release(o) (void)(o)
#define IDirect3DIndexBuffer9_Release(o) (void)(o)
#define IDirect3DVertexDeclaration9_Release(o) (void)(o)
#define KEEP(x) (void)(x)
#define UNKEEP(x) (void)(x)
static int otherDecl; static int IDirect3DVertexDeclaration9_GetDeclaration(Obj *o, D3DVERTEXELEMENT9 *e, UINT *n) { (void)o; const D3DVERTEXELEMENT9 k[7] = { { 0, 0, 7, 0, 0, 0 }, { 0, 8, 5, 0, 3, 0 }, { 0, 12, 5, 0, 6, 0 }, { 0, 16, 4, 0, 10, 0 }, { 0, 20, 9, 0, 5, 0 }, { 1, 0, 4, 0, 5, 4 }, { 0xFF, 0, 17, 0, 0, 0 } }; memcpy(e, k + otherDecl, sizeof k - otherDecl*sizeof *k); *n = 7 - otherDecl; return 0; }
#define GetProcessHeap() 0
#define HeapAlloc(h, f, n) malloc(n)
#define HeapFree(h, f, p) free(p)
static const char *env; static DWORD ms = 5; static char lastLog[300]; static DWORD GetTickCount(void) { return ms; }
static DWORD GetEnvironmentVariableA(const char *n, char *o, DWORD z) { CHECK(!strcmp(n, "ACB_POTS")); if (!env || strlen(env) >= z) return 0; strcpy(o, env); return (DWORD)strlen(o); }
static void Log(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(lastLog, sizeof lastLog, f, a); va_end(a); }
static int frameNo = 200, busy, mainPass = 1; static float away = 5; static int inMain(Dev *d) { (void)d; return mainPass; } static float distOf(Dev *d) { (void)d; return away; }
static DWORD sumOf(BYTE *a, UINT nv, UINT st) { DWORD h = nv; for (UINT j = 0; j < nv; j += 1 + nv/16) h = h*31 + *(DWORD *)(a + j*st) + ((DWORD *)(a + j*st))[1]; return h; }
static HRESULT base(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) { (void)t; (void)b; (void)mi; (void)nv; (void)s; CHECK(n > 100 && busy); if (step(d)) return -1; d->smooth++; return 0; }
#include "pots_game.h"
enum { SIDE = 10, ROW = 4, NV = SIDE*ROW, NT = SIDE*(ROW - 1)*2 };
static Dev D; static Obj *V0[2], *V1[2], *IB, dc[2];
static void mesh(int k) { V0[k] = mk(NV*24); V1[k] = mk(NV*4); PotV *v = (PotV *)V0[k]->data; static const float R[ROW] = { .12f, .2f, .18f, .08f };
    for (int r = 0; r < ROW; r++) for (int i = 0; i < SIDE; i++, v++) { float a = i*6.2831853f/SIDE, q[3] = { cosf(a)*R[r], sinf(a)*R[r], r*.14f + .3f*k }; for (int c = 0; c < 3; c++) v->p[c] = (short)lrintf(q[c]/(3.81481e-6f*8000)); v->p[3] = 8000; v->n[0] = (BYTE)(127 + 126*cosf(a)); v->n[1] = (BYTE)(127 + 126*sinf(a)); v->n[2] = 127; v->t[2] = 254; v->t[0] = v->t[1] = 127; memset(v->c, 200, 4); v->uv[0] = (short)(i*200); v->uv[1] = (short)(r*300); } }
static void bind(int k) { D.v[0] = V0[k]; D.v[1] = V1[k]; D.i = IB; D.dc = &dc[otherDecl]; D.o[0] = D.o[1] = 0; D.s[0] = 24; D.s[1] = 4; }
/* Один горшок: 1 гладкий, 0 игры. Пусто или дважды быть не может, состояние возвращено. */
static int one(int k) { bind(k); Dev a = D; HRESULT r = 0; D.calls = D.smooth = 0; int was = pot(&D, 0, 0, NV, 0, NT, &r); CHECK(D.smooth == was && !r == (was || !D.fail || D.calls < D.fail) && !busy); if (!D.fail) CHECK(!memcmp(a.v, D.v, sizeof a.v) && a.i == D.i); return was; }
int main(int argc, char **argv) {
    (void)argv; IB = mk(NT*6); WORD *x = (WORD *)IB->data; for (int r = 0; r + 1 < ROW; r++) for (int i = 0; i < SIDE; i++) { int a = r*SIDE + i, b = r*SIDE + (i + 1)%SIDE; *x++ = a; *x++ = b; *x++ = a + SIDE; *x++ = b; *x++ = b + SIDE; *x++ = a + SIDE; }
    mesh(0); mesh(1); D.rs[D3DRS_ZENABLE] = D.rs[D3DRS_ZWRITEENABLE] = 1; D.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
    if (argc > 1) { env = "0"; for (int i = 0; i < 9; i++, frameNo++) CHECK(!one(0)); CHECK(!strcmp(lastLog, "POTS on=0")); puts("pots off OK"); return 0; }
    CHECK(one(0)); CHECK(!one(1)); frameNo++; CHECK(one(0) && one(1));      /* за кадр строится одна сетка, вторую пока рисует игра */
    away = 40; CHECK(!one(0)); away = 5; mainPass = 0; CHECK(!one(0)); mainPass = 1; otherDecl = 1; CHECK(!one(0)); otherDecl = 0;
    /* цвет после прохода глубины: гладкая сетка не прошла бы проверку на равенство */
    D.rs[D3DRS_ZFUNC] = D3DCMP_EQUAL; CHECK(!one(0)); D.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; D.rs[D3DRS_ZWRITEENABLE] = 0; CHECK(!one(0)); D.rs[D3DRS_ZWRITEENABLE] = 1; CHECK(one(0));
    for (int k = 1; k <= 4; k++) { D.fail = k; CHECK(!one(0)); } D.fail = 0; CHECK(one(0));      /* отказ любого вызова до рисования и самого рисования */
    /* игра положила в тот же буфер другое: проверка очередная, но место в кадре занято другим горшком. Старую сетку долго не держим. */
    frameNo += 200; CHECK(one(0) && one(1)); frameNo += 300; CHECK(one(0)); CHECK(!one(1)); frameNo++; CHECK(one(1));
    noMemory = 1; mesh(0); frameNo++; CHECK(!one(0)); noMemory = 0;
    ms += 10000; one(1); int seen, done, w[5], a, b; CHECK(sscanf(lastLog, "POTS frame=%d frames=%d seen=%d replaced=%d far=%d decl=%d state=%d mesh=%d fail=%d", &a, &b, &seen, &done, w, w + 1, w + 2, w + 3, w + 4) == 9);
    CHECK(seen == done + w[0] + w[1] + w[2] + w[3] + w[4] && w[0] == 1 && w[1] == 1 && w[2] == 2 && w[3] == 3 && w[4] == 4); puts(lastLog); puts("pots OK"); return 0; }
