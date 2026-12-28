/* CPU: сетки (замкнутость, нормали, размеры) и правила размещения. Без игры и D3D. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint32_t DWORD;
typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;
static float sinf_(float x) { float k = x*.15915494f; int i = (int)k; if ((float)i > k) i--; x = (k - i)*2 - 1; float a = x < 0 ? -x : x, y = 4*x*(1 - a); return -(.225f*(y*(y < 0 ? -y : y) - y) + y); }      /* как в blades.c */
static float sq(float x) { return sqrtf(x); }
static float ab(float x) { return fabsf(x); }
static int fl(float x) { return (int)floorf(x); }
#include "props_mesh.h"
#include "props_place.h"
#define CNT(a) (int)(sizeof(a)/sizeof *(a))

static V v[PR_MAXV]; static unsigned short ix[3*PR_MAXT]; static float nn[PR_MAXV][3];
static void dir(DWORD d, float *o) { for (int k = 0; k < 3; k++) o[k] = ((int)(d >> 8*k & 255) - 127)/127.f; }
static int same(int a, int b) { return v[a].p[0] == v[b].p[0] && v[a].p[1] == v[b].p[1] && v[a].p[2] == v[b].p[2]; }
static void meshes(void) {
    for (int kind = 0; kind < PR_KINDS; kind++) for (int coarse = 0; coarse < 2; coarse++) {
        PrMesh m = { v, ix, nn, 0, 0, 0 }; prBuild(&m, kind, coarse);
        CHECK(m.nv <= PR_MAXV && m.nt <= (coarse ? 260 : PR_MAXT) && m.solid > 0 && m.solid <= m.nt);
        float lo[3] = { 9, 9, 9 }, hi[3] = { -9, -9, -9 }, vol = 0, r = 0;
        for (int i = 0; i < m.nv; i++) { float n[3], t[3], q = 0; dir(v[i].n, n); dir(v[i].t, t);
            for (int k = 0; k < 3; k++) { q = v[i].p[k]/PR_SC; CHECK(isfinite(q)); lo[k] = fminf(lo[k], q); hi[k] = fmaxf(hi[k], q); }
            CHECK(fabsf(prDot(n, n) - 1) < .05f && fabsf(prDot(t, t) - 1) < .05f && fabsf(prDot(n, t)) < .06f);
            r = fmaxf(r, hypotf(v[i].p[0], v[i].p[1])/PR_SC); }
        float side = kind == PR_CRATE ? fmaxf(hi[0], hi[1])*1.12f : r;      /* ящик повёрнут не больше чем на 7° */
        printf("prop %d%s: %d vertices, %d triangles, radius %.3f, height %.3f\n", kind, coarse ? " far" : "", m.nv, m.nt, side, hi[2]);
        CHECK(fabsf(lo[2]) < .002f && side <= prSize[kind].r + .001f && hi[2] <= prSize[kind].h + .001f && hi[2] > prSize[kind].h*.75f);
        for (int t = 0; t < m.nt; t++) { float e[3], f[3], g[3], s = 0; int a = ix[3*t], b = ix[3*t+1], c = ix[3*t+2]; CHECK(a < m.nv && b < m.nv && c < m.nv);
            for (int k = 0; k < 3; k++) { e[k] = (v[b].p[k] - v[a].p[k])/PR_SC; f[k] = (v[c].p[k] - v[a].p[k])/PR_SC; } prCross(g, e, f); CHECK(prUnit(g));
            if (t >= m.solid) continue;
            for (int k = 0; k < 3; k++) { float n[3]; dir(v[ix[3*t+k]].n, n); s += prDot(n, g); CHECK(prDot(n, g) > .3f); } CHECK(s > 1.8f);
            float h[3]; prCross(h, v[b].p, v[c].p); vol += prDot(v[a].p, h)/(6*PR_SC*PR_SC*PR_SC);
            /* замкнутость: у каждого ребра столько же встречных */
            for (int k = 0; k < 3; k++) { int x = ix[3*t+k], y = ix[3*t+(k+1)%3], bal = 0; for (int u = 0; u < 3*m.solid; u++) { int p = ix[u], q = ix[u - u%3 + (u+1)%3]; bal += same(p, x) && same(q, y); bal -= same(p, y) && same(q, x); } CHECK(!bal); }
            /* развёртка не зеркальна: иначе рельеф вывернут */
            const short *A = (const short *)&v[a].uv, *B = (const short *)&v[b].uv, *C = (const short *)&v[c].uv; float D = (float)(B[0]-A[0])*(C[1]-A[1]) - (float)(C[0]-A[0])*(B[1]-A[1]); CHECK(D < 0); }
        CHECK(vol > .002f);
    }
}

static PrFace F[400]; static int nf;
static void quad(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, const float *n, int flag) {
    float p[4][3] = { { ax, ay, az }, { bx, by, bz }, { cx, cy, cz }, { ax + cx - bx, ay + cy - by, az + cz - bz } };
    static const int q[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    for (int j = 0; j < 2; j++) { PrFace *f = F + nf++; CHECK(nf <= CNT(F)); for (int k = 0; k < 3; k++) memcpy(f->p + 3*k, p[q[j][k]], 12); memcpy(f->n, n, 12); f->flag = flag; }
}
static const float UP[3] = { 0, 0, 1 }, PX[3] = { 1, 0, 0 }, PY[3] = { 0, 1, 0 };
static void ground(float x0, float y0, float x1, float y1, float z) { quad(x0, y0, z, x1, y0, z, x1, y1, z, UP, PR_FGROUND); }
static void wallX(float x, float y0, float y1, float z0, float z1, int flag) { quad(x, y0, z0, x, y1, z0, x, y1, z1, PX, flag); }
static void wallY(float y, float x0, float x1, float z0, float z1, int flag) { quad(x0, y, z0, x1, y, z0, x1, y, z1, PY, flag); }
#define OX 640.f
#define OY (-320.f)
static void street(void) { nf = 0; ground(OX - 1, OY, OX + 12, OY + 64, 5); wallX(OX + .5f, OY, OY + 64, 4.8f, 11, 0); }
static PrSpot S[400];
/* Все места стены; порядок треугольников и мест разный, результат обязан совпасть. */
static int fill(int back, int *why) {
    int m = 0; if (why) memset(why, 0, PR_REASONS*sizeof *why);
    for (int j = 0; j < nf; j++) { const PrFace *f = F + (back ? nf - 1 - j : j); if (f->flag) continue; PrSlot s[100]; int n = prSlots(f, s, 100);
        for (int i = 0; i < n; i++) { PrSpot o; int r = prPlace(F, nf, s + (back ? n - 1 - i : i), &o), dup = 0; if (why) why[r]++; if (r) continue; for (int k = 0; k < m; k++) dup |= hypotf(S[k].p[0] - o.p[0], S[k].p[1] - o.p[1]) < .3f; if (!dup) S[m++] = o; CHECK(m < CNT(S)); } }
    return m;
}
static void placement(void) {
    int why[PR_REASONS], kinds = 0; street(); int n = fill(0, why); printf("street 64 m: %d props\n", n); CHECK(n >= 8 && n <= 36);
    static PrSpot a[400]; memcpy(a, S, sizeof a);
    for (int i = 0; i < n; i++) { float r = prSize[a[i].kind].r; kinds |= 1 << a[i].kind; CHECK(fabsf(a[i].p[0] - (OX + .5f + r + .03f)) < .002f && fabsf(a[i].p[2] - 5) < .001f && fabsf(a[i].c*a[i].c + a[i].s*a[i].s - 1) < .01f); for (int j = 0; j < i; j++) CHECK(hypotf(a[i].p[0] - a[j].p[0], a[i].p[1] - a[j].p[1]) > r + prSize[a[j].kind].r); }
    CHECK(kinds == (1 << PR_KINDS) - 1);
    /* другой порядок обхода */
    CHECK(fill(1, 0) == n); for (int i = 0; i < n; i++) { int hit = 0; for (int j = 0; j < n; j++) hit |= hypotf(S[j].p[0] - a[i].p[0], S[j].p[1] - a[i].p[1]) < .002f && S[j].kind == a[i].kind && fabsf(S[j].c - a[i].c) < .001f; CHECK(hit); }
    PrSpot b = a[n/2]; float y = b.p[1];
    /* у каждого запрета своя помеха рядом с заведомо хорошим местом */
#define GONE(what) do { int m_ = fill(0, why); for (int i_ = 0; i_ < m_; i_++) CHECK(hypotf(S[i_].p[0] - b.p[0], S[i_].p[1] - y) > .3f); CHECK(why[what] > 0); } while (0)
    street(); nf -= 2; CHECK(!fill(0, why));      /* пол есть, стены нет */
    street(); memmove(F, F + 2, 2*sizeof *F); nf = 2; CHECK(!fill(0, why) && why[PR_NODATA] > 0);      /* стена без пола */
    street(); F[0].flag = F[1].flag = 0; CHECK(!fill(0, why) && why[PR_NODATA] > 0);      /* пол без признака земли: крыша, телега */
    street(); wallX(OX + .45f, y + .5f, y + 1.6f, 5, 7.2f, PR_FDOOR); GONE(PR_DOORWAY);
    street(); wallX(OX + .3f, y - 1.9f, y - 1.0f, 5, 7.2f, PR_FDOOR); GONE(PR_DOORWAY);      /* дверь в нише */
    for (int k = 0; k < 2; k++) { street(); nf -= 2; float e = k ? .8f : 1.0f; if (k) { wallX(OX + .5f, OY, y - e, 4.8f, 11, 0); wallX(OX + .5f, y - e + 1.5f + 1, OY + 64, 4.8f, 11, 0); wallX(OX + .5f, y - .5f, y + .4f, 4.8f, 11, 0); } else { wallX(OX + .5f, OY, y + e, 4.8f, 11, 0); wallX(OX + .5f, y + e + 1.6f, OY + 64, 4.8f, 11, 0); } GONE(PR_OPEN); }      /* проём без створки */
    for (float w = 1.2f; w < 3; w += .4f) { street(); float g = b.p[0] + w; quad(g, OY, 5, g, OY + 64, 5, g, OY + 64, 9, (float[3]){ -1, 0, 0 }, 0); int m = fill(0, why); if (w < 2.7f) { CHECK(why[PR_NARROW] + why[PR_STEP] + why[PR_VOLUME] > 0); for (int i = 0; i < m; i++) CHECK(g - S[i].p[0] > 2.3f); } }      /* узкий проход */
    street(); quad(OX + 1.3f, OY, 5.16f, OX + 12, OY, 5.16f, OX + 12, OY + 64, 5.16f, UP, PR_FGROUND); CHECK(!fill(0, why) && why[PR_STEP] > 0);      /* ступень */
    nf = 0; quad(OX - 1, OY, 5, OX + 12, OY, 5, OX + 12, OY + 64, 5 + 64*.25f, (float[3]){ 0, -.2425f, .9701f }, PR_FGROUND); wallX(OX + .5f, OY, OY + 64, 4.8f, 30, 0); CHECK(!fill(0, why) && why[PR_STEP] > 0);      /* пандус */
    street(); { float x = b.p[0], q = .15f; quad(x - q, y - q, 5.45f, x + q, y - q, 5.45f, x + q, y + q, 5.45f, UP, 0); } GONE(PR_VOLUME);      /* скамья игры */
    street(); quad(OX + .5f, OY, 6.6f, OX + 1.6f, OY, 6.6f, OX + 1.6f, OY + 64, 6.6f, UP, 0); CHECK(!fill(0, why));      /* низкий навес */
    street(); quad(OX + .7f, OY, 5, OX + .7f, OY + 64, 5, OX + .7f, OY + 64, 5.3f, PX, 0); for (int i = 0, m = fill(0, why); i < m; i++) CHECK(S[i].p[0] > OX + 1.0f);      /* цоколь выступает: стоим перед ним */
    /* угол: предметы двух стен не пересекаются, плотнее, чем на прямой */
    int near_ = 0, all = 0; for (int k = 0; k < 40; k++) { nf = 0; float x = OX + k*8 + .5f, q = OY + k*24 + .7f; ground(x - 1, q - 1, x + 12, q + 12, 5); wallX(x, q, q + 12, 4.8f, 11, 0); wallY(q, x, x + 12, 4.8f, 11, 0); int m = fill(0, why); all += m; for (int i = 0; i < m; i++) { near_ += S[i].p[0] < x + 1.2f && S[i].p[1] < q + 1.2f; for (int j = 0; j < i; j++) CHECK(hypotf(S[i].p[0] - S[j].p[0], S[i].p[1] - S[j].p[1]) > .99f*(prSize[S[i].kind].r + prSize[S[j].kind].r)); } }
    printf("40 corners: %d props, %d in the corner itself\n", all, near_); CHECK(near_ >= 10);
}
int main(void) { setbuf(stdout, 0); meshes(); placement(); puts("props OK"); return 0; }
