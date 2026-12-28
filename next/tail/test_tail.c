/* CPU: растянутый хвост лошади. На экран попадает только целая поза этого же хвоста или ничего. Код tear.h и Draw — настоящий, после правки слоя. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
#define WINAPI
#define SUCCEEDED(h) ((h) >= 0)
#define __stdcall
typedef uint32_t UINT; typedef uintptr_t DWORD; typedef int32_t INT, HRESULT; typedef uint8_t BYTE; typedef int CRITICAL_SECTION, D3DPRIMITIVETYPE;
typedef struct Vb Vb; typedef struct { HRESULT (*Lock)(Vb *, UINT, UINT, void **, DWORD); } VbT; struct Vb { VbT *lpVtbl; BYTE *data; int refs; };
typedef Vb IDirect3DVertexBuffer9; typedef struct { int refs; } IDirect3DIndexBuffer9; typedef struct { DWORD key; } IDirect3DBaseTexture9; typedef struct { UINT Size; DWORD Usage; } D3DVERTEXBUFFER_DESC;
typedef struct { Vb *v; UINT o; IDirect3DIndexBuffer9 *ib; IDirect3DBaseTexture9 *t[3]; } Dev;
enum { D3D_OK = 0, D3DPT_TRIANGLELIST = 4, D3DUSAGE_DYNAMIC = 512, D3DUSAGE_WRITEONLY = 8, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096, PAGE_EXECUTE_READWRITE = 64 };
#define EnterCriticalSection(x) (void)(x)
#define LeaveCriticalSection(x) (void)(x)
#define VirtualProtect(a, n, p, o) (*(o) = 0, 1)
#define InterlockedCompareExchangePointer(s, a, b) (*(s) == (b) ? (*(s) = (a), (b)) : *(s))
static int frameNo, logs; static void Log(const char *f, ...) { if (!strncmp(f, "TAIL", 4)) logs++; }
static DWORD HdKey(void *t) { return ((IDirect3DBaseTexture9 *)t)->key; }
static HRESULT lock0(Vb *v, UINT o, UINT n, void **p, DWORD f) { (void)n; (void)f; *p = v->data + o; return 0; }
static void unref(int *n) { CHECK(*n > 0); --*n; }
#define IDirect3DVertexBuffer9_Lock(v, o, n, p, f) (v)->lpVtbl->Lock(v, o, n, p, f)
#define IDirect3DVertexBuffer9_Unlock(v) ((void)(v), 0)
#define IDirect3DVertexBuffer9_Release(v) unref(&(v)->refs)
#define IDirect3DIndexBuffer9_Release(v) unref(&(v)->refs)
#define IDirect3DBaseTexture9_Release(v) (void)(v)
#define IDirect3DVertexBuffer9_GetDesc(v, e) ((e)->Size = 0x400000, (e)->Usage = D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0)
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int k, Vb **v, UINT *o, UINT *s) { (void)k; *v = d->v; d->v->refs++; *o = d->o; *s = 24; return 0; }
static HRESULT IDirect3DDevice9_SetStreamSource(Dev *d, int k, Vb *v, UINT o, UINT s) { (void)k; CHECK(s == 24); d->v = v; d->o = o; return 0; }
static HRESULT IDirect3DDevice9_GetIndices(Dev *d, IDirect3DIndexBuffer9 **v) { *v = d->ib; d->ib->refs++; return 0; }
static HRESULT IDirect3DDevice9_GetTexture(Dev *d, int k, IDirect3DBaseTexture9 **t) { *t = d->t[k]; return 0; }
static int busy, fdOn, drawn; static float low, high;      /* что ушло на экран: края по x */
static HRESULT base0(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) { (void)d; (void)t; (void)b; (void)mi; (void)nv; (void)s; (void)n; CHECK(0); return 0; }
static HRESULT DrawX(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) { (void)t; (void)b; (void)mi; (void)s; (void)n; drawn++; low = 1e9f; high = -1e9f; for (UINT i = 0; i < nv; i++) { float x; memcpy(&x, d->v->data + d->o + 24*i, 4); if (x < low) low = x; if (x > high) high = x; } return 0; }
static HRESULT sunEnd(Dev *d) { (void)d; return 0; }
#include "tear.h"
#include "draw.h"
static VbT table = { lock0 }; static Vb vb[3]; static IDirect3DIndexBuffer9 ib[2]; static IDirect3DBaseTexture9 tail = { 0xe0db739e }, other = { 0x7d9c0059 };
static void next(void) { frameNo++; trNext(); }
/* хвост длиной span м у точки x; буферы игры меняются по кругу из трёх */
static void put(Dev *d, int slot, UINT nv, float x, float span) { d->v = &vb[frameNo % 3]; d->o = slot*8192; for (UINT i = 0; i < nv; i++) { float p[6] = { x + span*i/(nv - 1), .1f*(i & 3), 1.2f, 0, 0, 0 }; memcpy(d->v->data + d->o + 24*i, p, 24); } }
static int show(Dev *d, UINT nv, UINT n) { Vb *v = d->v; UINT o = d->o; drawn = 0; CHECK(!Draw(d, D3DPT_TRIANGLELIST, 0, 0, nv, 0, n)); CHECK(d->v == v && d->o == o); return drawn; }
static void reset(void) { for (int i = 0; i < 4; i++) next(); }
int main(void) {
    for (int i = 0; i < 3; i++) { vb[i].lpVtbl = &table; vb[i].data = aligned_alloc(16, 0x400000); }
    Dev d = { 0 }; d.ib = &ib[0]; d.t[0] = &tail; const float span[7] = { .9f, .9f, 4.33f, 4.27f, .9f, .9f, .9f };
    /* журнал: целый, 433 см, 427 см, целый; лошадь идёт 0.17 м за кадр. Все проходы кадра показывают одно и то же */
    reset(); for (int f = 0; f < 7; f++) { next(); put(&d, 0, 113, 10 + .17f*f, span[f]); for (int pass = 0; pass < 3; pass++) { d.t[0] = pass < 2 ? &tail : &other; d.t[2] = pass < 2 ? 0 : &tail; CHECK(show(&d, 113, 119) == 1); CHECK(high - low < 1.f && fabsf(low - (10 + .17f*f)) < .36f); } }
    d.t[0] = &tail; d.t[2] = 0; CHECK(logs == 2);
    /* лошадь только появилась, и третий плохой кадр подряд: целой позы нет, не рисуем */
    reset(); next(); put(&d, 0, 113, 30, 4.33f); CHECK(show(&d, 113, 119) == 0); CHECK(show(&d, 113, 119) == 0); next(); put(&d, 0, 113, 30, .9f); CHECK(show(&d, 113, 119) == 1);
    reset(); next(); put(&d, 0, 113, 10, .9f); show(&d, 113, 119); for (int f = 0; f < 3; f++) { next(); put(&d, 0, 113, 10, 3); CHECK(show(&d, 113, 119) == (f < 2)); }
    /* плавное растяжение, как в журнале сборки 13: одна поза в двух местах буфера. Длиннее 2 м не рисуем ни разу, целый хвост рисуем всегда */
    reset(); const float slow[11] = { .9f, 1.4f, 1.9f, 2.4f, 3.3f, 4.02f, 4.04f, 3.1f, 2.2f, 1.6f, .9f }; for (int f = 0; f < 11; f++) { next(); for (int copy = 0; copy < 2; copy++) { put(&d, copy, 113, 10 + .17f*f, slow[f]); int n = show(&d, 113, 119); CHECK(n == (slow[f] < 2 || f == 3 || f == 4)); CHECK(!n || high - low < 2); } }
    /* рядом вторая лошадь: чужой хвост не берём ни вплотную, ни когда свой пропал */
    reset(); next(); put(&d, 0, 113, 10, .9f); show(&d, 113, 119); put(&d, 1, 113, 10.5f, .9f); show(&d, 113, 119); next(); put(&d, 0, 113, 10, 4.33f); CHECK(show(&d, 113, 119) == 0); put(&d, 1, 113, 10.5f, .9f); CHECK(show(&d, 113, 119) == 1 && fabsf(low - 10.5f) < .01f);
    reset(); next(); put(&d, 0, 113, 10, .9f); show(&d, 113, 119); put(&d, 1, 113, 25, .9f); show(&d, 113, 119); next(); put(&d, 0, 113, 10, 4.33f); CHECK(show(&d, 113, 119) == 1 && high < 11); put(&d, 1, 113, 25, .9f); CHECK(show(&d, 113, 119) == 1 && low > 24.9f);
    /* верёвка и чужая ткань той же длины: как раньше, без нашего вмешательства */
    d.ib = &ib[1]; d.t[0] = &other; reset(); logs = 0; const float rope[6] = { 1, 3, 4.06f, 5.07f, 7.8f, 7.2f }; for (int f = 0; f < 6; f++) { next(); put(&d, 0, 162, 10, rope[f]); CHECK(show(&d, 162, 160) == 1 && fabsf(high - low - rope[f]) < .01f); } CHECK(!logs);
    trClear(); for (int i = 0; i < 3; i++) CHECK(!vb[i].refs); CHECK(!ib[0].refs && !ib[1].refs);
    CHECK(!fdOn); puts("horse tail OK: whole pose or nothing, never a neighbour's, ropes untouched"); return 0; }
