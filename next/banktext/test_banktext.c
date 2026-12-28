/* CPU: the label is narrowed about its left edge, constants come back, everything else is drawn untouched. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint32_t DWORD, UINT; typedef int32_t HRESULT; typedef uint8_t BYTE; typedef uint16_t WORD; typedef int D3DPRIMITIVETYPE;
typedef struct { int refs; UINT size; BYTE *data; } IDirect3DVertexBuffer9, IDirect3DVertexDeclaration9;
typedef struct { WORD Stream, Offset; BYTE Type, Method, Usage, UsageIndex; } D3DVERTEXELEMENT9;
enum { MAXD3DDECLLENGTH = 64, D3DPT_TRIANGLELIST = 4, D3DLOCK_READONLY = 16, D3DLOCK_NOOVERWRITE = 4096,
       D3DDECLTYPE_FLOAT2 = 1, D3DDECLTYPE_FLOAT4 = 3, D3DDECLUSAGE_POSITION = 0, D3DDECLUSAGE_TEXCOORD = 5 };
typedef struct { float c[16], seen[16]; IDirect3DVertexBuffer9 vb; IDirect3DVertexDeclaration9 dc; UINT of, st; int draws, sets, type; } Dev;
static const char *env; static int frameNo;
static DWORD GetEnvironmentVariableA(const char *n, char *o, DWORD z) { CHECK(!strcmp(n, "ACB_BANKTEXT")); if (!env || strlen(env) >= z) return 0; strcpy(o, env); return (DWORD)strlen(o); }
static void Log(const char *f, ...) { (void)f; }
static HRESULT baseDP(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) { (void)t; (void)s; (void)n; d->draws++; memcpy(d->seen, d->c, 64); return 0; }
static HRESULT IDirect3DDevice9_GetVertexDeclaration(Dev *d, IDirect3DVertexDeclaration9 **c) { *c = &d->dc; d->dc.refs++; return 0; }
static int gtype;
static HRESULT IDirect3DVertexDeclaration9_GetDeclaration(IDirect3DVertexDeclaration9 *c, D3DVERTEXELEMENT9 *e, UINT *n) { (void)c;
    D3DVERTEXELEMENT9 k[3] = { { 0, 0, 2, 0, 0, 0 }, { 0, 16, (BYTE)gtype, 0, 5, 0 }, { 0xFF, 0, 17, 0, 0, 0 } }; memcpy(e, k, sizeof k); *n = 3; return 0; }
static void IDirect3DVertexDeclaration9_Release(IDirect3DVertexDeclaration9 *c) { c->refs--; }
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int i, IDirect3DVertexBuffer9 **b, UINT *o, UINT *s) { (void)i; *b = &d->vb; d->vb.refs++; *o = d->of; *s = d->st; return 0; }
static void IDirect3DVertexBuffer9_Release(IDirect3DVertexBuffer9 *b) { b->refs--; }
static int vbFits(IDirect3DVertexBuffer9 *b, UINT o, UINT n) { return o <= b->size && n <= b->size - o; }
static HRESULT IDirect3DVertexBuffer9_Lock(IDirect3DVertexBuffer9 *b, UINT o, UINT n, void **p, DWORD f) { CHECK(vbFits(b, o, n) && f & D3DLOCK_READONLY); *p = b->data + o; return 0; }
static void IDirect3DVertexBuffer9_Unlock(IDirect3DVertexBuffer9 *b) { (void)b; }
static HRESULT IDirect3DDevice9_GetVertexShaderConstantF(Dev *d, int r, float *v, int n) { CHECK(!r && n == 4); memcpy(v, d->c, 64); return 0; }
static HRESULT IDirect3DDevice9_SetVertexShaderConstantF(Dev *d, int r, const float *v, int n) { CHECK(!r && n == 4); d->sets++; memcpy(d->c, v, 64); return 0; }
#include "banktext.h"

enum { ST = 24, OF = 48, S = 6 };
static UINT fill(Dev *d, int space, int change, float left) {   /* returns triangles */
    UINT g = 0; float pen = left; memset(d->vb.data, 0, d->vb.size);
    for (int i = 0; i < BT_N; i++) {
        if (btS[i] < 0 && !space) { pen += 15; continue; }
        const short z[4] = { 508, 993, 511, 996 }, *r = btS[i] < 0 ? z : btG[(int)btS[i == change ? 1 : i]]; float w = (float)(r[2] - r[0]);
        static const int qx[6] = { 0, 1, 0, 0, 1, 1 }, qy[6] = { 0, 0, 1, 1, 0, 1 };
        for (int j = 0; j < 6; j++) { float *v = (float *)(d->vb.data + OF + (S + 6*g + j)*ST); v[0] = pen + w*qx[j]; v[1] = 36.f*qy[j]; v[4] = r[2*qx[j]]/512.f; v[5] = r[1 + 2*qy[j]]/1024.f; }
        g++; pen += w; }
    return 2*g;
}
static float at(const float *c, float x) { return c[0]*x + c[3]; }
int main(int argc, char **argv) {
    env = argc > 1 ? argv[1] : 0; Dev d = { 0 }; d.vb.size = 8192; d.vb.data = calloc(1, d.vb.size); d.of = OF; d.st = ST; gtype = 1;
    const float c[16] = { .001f, 0, 0, -.5f, 0, -.002f, 0, .5f, 0, 0, 1, 0, 0, 0, 0, 1 }; memcpy(d.c, c, 64);
    int off = env && !strcmp(env, "0");
    for (int space = 0; space < 2; space++) {
        UINT n = fill(&d, space, -1, 100); CHECK(!btDraw(&d, 4, S, n)); CHECK(!memcmp(d.c, c, 64));
        if (off) { CHECK(!memcmp(d.seen, c, 64)); continue; }
        CHECK(fabsf(at(d.seen, 100) - at(c, 100)) < 1e-6f); CHECK(fabsf((at(d.seen, 800) - at(d.seen, 100)) - BT_K*(at(c, 800) - at(c, 100))) < 1e-6f);
        CHECK(!memcmp(d.seen + 4, c + 4, 48)); }
    int sets = d.sets, draws = d.draws; CHECK(sets == (off ? 0 : 4) && draws == 2);
    UINT n = fill(&d, 1, 7, 100); btDraw(&d, 4, S, n);                 /* one other letter */
    n = fill(&d, 1, -1, 100); btDraw(&d, 5, S, n); btDraw(&d, 4, S, n - 4); btDraw(&d, 4, S + 1, n);   /* strip, shorter, shifted */
    btDraw(&d, 4, 300, n);                                             /* past the buffer */
    *(float *)(d.vb.data + OF + S*ST) = NAN; btDraw(&d, 4, S, n);
    n = fill(&d, 1, -1, 100); gtype = 16; btDraw(&d, 4, S, n);         /* another vertex layout */
    CHECK(d.sets == sets && d.draws == draws + 7 && !d.vb.refs && !d.dc.refs && !memcmp(d.c, c, 64));
    free(d.vb.data); return 0;
}
