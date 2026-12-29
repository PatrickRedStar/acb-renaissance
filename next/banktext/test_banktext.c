/* CPU: the label is narrowed about its left edge, constants come back, everything else is drawn untouched. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint32_t DWORD, UINT; typedef int32_t HRESULT; typedef uint8_t BYTE; typedef uint16_t WORD; typedef int D3DPRIMITIVETYPE;
typedef struct { int refs; UINT size; BYTE *data; } IDirect3DVertexBuffer9, IDirect3DVertexDeclaration9;
typedef struct { WORD Stream, Offset; BYTE Type, Method, Usage, UsageIndex; } D3DVERTEXELEMENT9;
enum { MAXD3DDECLLENGTH = 64, D3DPT_TRIANGLELIST = 4, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096,
       D3DDECLTYPE_FLOAT2 = 1, D3DDECLTYPE_FLOAT4 = 3, D3DDECLTYPE_SHORT2N = 9, D3DDECLTYPE_SHORT4N = 10, D3DDECLTYPE_FLOAT16_2 = 15, D3DDECLTYPE_FLOAT16_4 = 16, D3DDECLUSAGE_POSITION = 0, D3DDECLUSAGE_TEXCOORD = 5 };
typedef struct { DWORD X, Y, Width, Height; float MinZ, MaxZ; } D3DVIEWPORT9;
typedef struct { float c[16], seen[16]; IDirect3DVertexBuffer9 vb; IDirect3DVertexDeclaration9 dc; UINT of, st; int draws, sets, type; } Dev;
static const char *env; static int frameNo;
static DWORD GetEnvironmentVariableA(const char *n, char *o, DWORD z) { CHECK(!strcmp(n, "ACB_BANKTEXT")); if (!env || strlen(env) >= z) return 0; strcpy(o, env); return (DWORD)strlen(o); }
static char line[256]; static int logs;
static void Log(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(line, sizeof line, f, a); va_end(a); logs++; }
static HRESULT baseDP(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) { (void)t; (void)s; (void)n; d->draws++; memcpy(d->seen, d->c, 64); return 0; }
static HRESULT IDirect3DDevice9_GetVertexDeclaration(Dev *d, IDirect3DVertexDeclaration9 **c) { *c = &d->dc; d->dc.refs++; return 0; }
static int gtype, guv = 16;
static HRESULT IDirect3DVertexDeclaration9_GetDeclaration(IDirect3DVertexDeclaration9 *c, D3DVERTEXELEMENT9 *e, UINT *n) { (void)c;
    D3DVERTEXELEMENT9 k[3] = { { 0, 0, 2, 0, 0, 0 }, { 0, (WORD)guv, (BYTE)gtype, 0, 5, 0 }, { 0xFF, 0, 17, 0, 0, 0 } }; memcpy(e, k, sizeof k); *n = 3; return 0; }
static void IDirect3DVertexDeclaration9_Release(IDirect3DVertexDeclaration9 *c) { c->refs--; }
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int i, IDirect3DVertexBuffer9 **b, UINT *o, UINT *s) { (void)i; *b = &d->vb; d->vb.refs++; *o = d->of; *s = d->st; return 0; }
static void IDirect3DVertexBuffer9_Release(IDirect3DVertexBuffer9 *b) { b->refs--; }
static int vbFits(IDirect3DVertexBuffer9 *b, UINT o, UINT n) { return o <= b->size && n <= b->size - o; }
static HRESULT IDirect3DVertexBuffer9_Lock(IDirect3DVertexBuffer9 *b, UINT o, UINT n, void **p, DWORD f) { CHECK(vbFits(b, o, n) && f & D3DLOCK_READONLY); *p = b->data + o; return 0; }
static void IDirect3DVertexBuffer9_Unlock(IDirect3DVertexBuffer9 *b) { (void)b; }
static HRESULT IDirect3DDevice9_GetVertexShaderConstantF(Dev *d, int r, float *v, int n) { CHECK(!r && n == 4); memcpy(v, d->c, 64); return 0; }
static HRESULT IDirect3DDevice9_SetVertexShaderConstantF(Dev *d, int r, const float *v, int n) { CHECK(!r && n == 4); d->sets++; memcpy(d->c, v, 64); return 0; }
static HRESULT IDirect3DDevice9_GetViewport(Dev *d, D3DVIEWPORT9 *v) { (void)d; v->Width = 2560; return 0; }
#include "banktext.h"

enum { OF = 48, S = 6 };
static WORD half(float f) { union { float f; DWORD i; } c = { f }; return c.i ? (WORD)((c.i + 0x1000)/8192 - 0x1c000) : 0; }
static void put(BYTE *q, float u, float v) {
    if (gtype == 9 || gtype == 10) { ((int16_t *)q)[0] = (int16_t)lrintf(u*32767); ((int16_t *)q)[1] = (int16_t)lrintf(v*32767); }
    else if (gtype > 10) { ((WORD *)q)[0] = half(u); ((WORD *)q)[1] = half(v); }
    else { ((float *)q)[0] = u; ((float *)q)[1] = v; } }
static float right;
static UINT fill(Dev *d, int space, int change, float left) {   /* returns triangles */
    UINT g = 0; float pen = left; memset(d->vb.data, 0, d->vb.size);
    for (int i = 0; i < BT_N; i++) {
        if (btS[i] < 0 && !space) { pen += 15; continue; }
        const short z[4] = { 508, 993, 511, 996 }, *r = btS[i] < 0 ? z : btG[(int)btS[i == change ? 1 : i]]; float w = (float)(r[2] - r[0]);
        static const int qx[6] = { 0, 1, 0, 0, 1, 1 }, qy[6] = { 0, 0, 1, 1, 0, 1 };
        for (int j = 0; j < 6; j++) { BYTE *q = d->vb.data + OF + (S + 6*g + j)*d->st; float *v = (float *)q; v[0] = pen + w*qx[j]; v[1] = 36.f*qy[j]; put(q + guv, r[2*qx[j]]/512.f, r[1 + 2*qy[j]]/1024.f); }
        g++; pen += w; }
    right = pen; return 2*g;
}
static float at(const float *c, float x) { return c[0]*x + c[3]; }
int main(int argc, char **argv) {
    env = argc > 1 ? argv[1] : 0; Dev d = { 0 }; d.vb.size = 8192; d.vb.data = calloc(1, d.vb.size); d.of = OF;
    const float c[16] = { .001f, 0, 0, -.5f, 0, -.002f, 0, .5f, 0, 0, 1, 0, 0, 0, 0, 1 }; memcpy(d.c, c, 64);
    int off = env && !strcmp(env, "0"), all = env && !strcmp(env, "2"), hits = 0;
    static const int lay[][3] = { { 24, 9, 28 }, { 24, 9, 32 }, { 16, 1, 24 }, { 12, 10, 20 }, { 12, 15, 16 }, { 12, 16, 20 } };   /* uv offset, type, stride; the first came from the game */
    for (int k = 0; k < 6; k++) for (int space = 0; space < 2; space++) {
        guv = lay[k][0]; gtype = lay[k][1]; d.st = lay[k][2];
        UINT n = fill(&d, space, -1, 100); CHECK(!btDraw(&d, 4, S, n)); CHECK(!memcmp(d.c, c, 64));
        if (off) { CHECK(!memcmp(d.seen, c, 64)); continue; }
        hits++;
        CHECK(fabsf(at(d.seen, 100) - at(c, 100)) < 1e-6f); CHECK(fabsf((at(d.seen, 800) - at(d.seen, 100)) - BT_K*(at(c, 800) - at(c, 100))) < 1e-6f);
        CHECK(!memcmp(d.seen + 4, c + 4, 48));
        if (hits == 1) { int w, z, u; const char *q = strstr(line, "uv="); CHECK(!strncmp(line, "BANKTEXT draw=1", 15) && q && sscanf(q, "uv=24/9 stride=%d width=%d now=%d", &u, &w, &z) == 3);
            CHECK(u == 28 && abs(w - (int)((right - 100)*1.28f)) < 2 && abs(z - (int)(w*BT_K)) < 2); }
        else CHECK(logs == 3); }                                       /* on, font, draw: once each */
    CHECK(d.sets == 2*hits && d.draws == 12);
    guv = 24; gtype = 9; d.st = 28; int sets = d.sets, draws = d.draws; UINT n;
    for (int g = 0; g < BT_N; g++) if (btS[g] >= 0 && btS[g] != 1) { n = fill(&d, g & 1, g, 100); btDraw(&d, 4, S, n); draws++; }   /* any one other letter */
    if (all) { CHECK(d.sets > sets); sets = d.sets; } else CHECK(d.sets == sets);
    n = fill(&d, 1, -1, 100); btDraw(&d, 5, S, n); btDraw(&d, 4, S, n - 1); btDraw(&d, 4, 280, n); draws += 3;   /* strip, odd, past the buffer */
    if (!all) { btDraw(&d, 4, S, n - 4); btDraw(&d, 4, S + 1, n); draws += 2; }                              /* shorter, shifted */
    *(float *)(d.vb.data + OF + S*d.st) = NAN; btDraw(&d, 4, S, n);
    n = fill(&d, 1, -1, 100); for (UINT i = 0; i < 3*n; i++) { int16_t *q = (int16_t *)(d.vb.data + OF + (S + i)*d.st + guv); q[0] /= 16; q[1] /= 16; }
    btDraw(&d, 4, S, n);                                               /* street mesh scale of the same layout */
    n = fill(&d, 1, -1, 100); gtype = 5; logs = 0; btDraw(&d, 4, S, n); btDraw(&d, 4, S, n); CHECK(logs == !off);   /* unknown layout is told once */
    CHECK(d.sets == sets && d.draws == draws + 4 && !d.vb.refs && !d.dc.refs && !memcmp(d.c, c, 64));
    free(d.vb.data); return 0;
}
