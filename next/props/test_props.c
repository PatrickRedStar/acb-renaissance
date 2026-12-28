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
static unsigned long long tsc(void) { return 0; }
static float sq(float x) { return sqrtf(x); }
static float ab(float x) { return fabsf(x); }
static int fl(float x) { return (int)floorf(x); }
#include "props_mesh.h"
#include "props_place.h"
#include "props_hang.h"
/* В игре отбор делает prGather по кускам, здесь сразу. */
static int prStreet(const PrFace *f, int nf, const PrSlot *s, PrSpot *o) { for (int i = 0; i < nf; i++) prReach(f + i, s, prSpan[i]); return prStreetIn(f, nf, s, o); }
static int prHang(const PrFace *all, int na, const PrSlot *s, PrSpot *o, PrMesh *m) {
    static PrFace f[PR_NEAR_FACES]; PrWall q = { all, na, s->x, s->n, { -s->n[1], s->n[0] } }; int nf = 0; float z = -1e9f, p[3], d; if (prHungKind(s) < 0) return PR_RARE;
    for (int j = 0; j < 3 && z < -1e8f; j++) for (int i = 0; i < na; i++) if (all[i].flag & PR_FGROUND && ab(all[i].n[2]) > .94f) { prOnWall(&q, 0, prOut[j], s->top, p); if (prRay(all + i, 1, p, prDown, 14, &d) >= 0 && s->top - d > z) z = s->top - d; }
    if (z < -1e8f) return PR_NODATA; for (int i = 0; i < na; i++) if (prPick(all + i, s, z, 1)) { prReach(all + i, s, prSpan[nf]); f[nf++] = all[i]; }
    return prHangIn(f, nf, s, z, o, m); }
#define CNT(a) (int)(sizeof(a)/sizeof *(a))

static V v[PR_MAXV]; static unsigned short ix[3*PR_MAXT]; static float nn[PR_MAXV][3];
static void dir(DWORD d, float *o) { for (int k = 0; k < 3; k++) o[k] = ((int)(d >> 8*k & 255) - 127)/127.f; }
static int same(int a, int b) { return v[a].p[0] == v[b].p[0] && v[a].p[1] == v[b].p[1] && v[a].p[2] == v[b].p[2]; }
static void meshes(void) {
    for (int kind = 0; kind < PR_DRAPE; kind++) for (int coarse = 0; coarse < 2; coarse++) {
        PrMesh m = { v, ix, nn, 0, 0, 0 }; int hung = kind >= PR_KINDS; if (hung) prBuildHung(&m, kind, coarse); else prBuild(&m, kind, coarse);
        CHECK(m.nv > 0 && m.nv <= PR_MAXV && m.nt <= (coarse ? 260 : PR_MAXT) && m.solid > 0 && m.solid <= m.nt);
        float lo[3] = { 9, 9, 9 }, hi[3] = { -9, -9, -9 }, vol = 0, r = 0;
        for (int i = 0; i < m.nv; i++) { float n[3], t[3], q = 0; dir(v[i].n, n); dir(v[i].t, t);
            for (int k = 0; k < 3; k++) { q = v[i].p[k]/PR_SC; CHECK(isfinite(q)); lo[k] = fminf(lo[k], q); hi[k] = fmaxf(hi[k], q); }
            CHECK(fabsf(prDot(n, n) - 1) < .05f && fabsf(prDot(t, t) - 1) < .05f && fabsf(prDot(n, t)) < .06f);
            r = fmaxf(r, hypotf(v[i].p[0], v[i].p[1])/PR_SC); }
        float side = kind == PR_CRATE ? fmaxf(hi[0], hi[1])*1.12f : r;      /* ящик повёрнут не больше чем на 7° */
        printf("prop %d%s: %d vertices, %d triangles, radius %.3f, height %.3f\n", kind, coarse ? " far" : "", m.nv, m.nt, side, hi[2]);
        if (hung) printf("    along %.3f %.3f, out %.3f, up %.3f, down %.3f\n", lo[0], hi[0], -lo[1], hi[2], -lo[2]);
        if (hung) CHECK(lo[0] >= -prHung[kind - PR_KINDS].s && hi[0] <= prHung[kind - PR_KINDS].s && hi[1] <= .001f && lo[1] >= -prHung[kind - PR_KINDS].o && hi[2] <= prHung[kind - PR_KINDS].up && lo[2] >= -prHung[kind - PR_KINDS].down && lo[2] < -.7f*prHung[kind - PR_KINDS].down);
        if (!hung) CHECK(fabsf(lo[2]) < .002f && side <= prSize[kind].r + .001f && hi[2] <= prSize[kind].h + .001f && hi[2] > prSize[kind].h*.75f);
        for (int t = 0; t < m.nt; t++) { float e[3], f[3], g[3], s = 0; int a = ix[3*t], b = ix[3*t+1], c = ix[3*t+2]; CHECK(a < m.nv && b < m.nv && c < m.nv);
            for (int k = 0; k < 3; k++) { e[k] = (v[b].p[k] - v[a].p[k])/PR_SC; f[k] = (v[c].p[k] - v[a].p[k])/PR_SC; } prCross(g, e, f); CHECK(prUnit(g));
            if (t >= m.solid) continue;
            for (int k = 0; k < 3; k++) { float n[3]; dir(v[ix[3*t+k]].n, n); s += prDot(n, g); CHECK(prDot(n, g) > (hung ? .05f : .3f)); } CHECK(s > (hung ? 1.3f : 1.8f));      /* прут тоньше сантиметра сглажен весь */
            float h[3]; prCross(h, v[b].p, v[c].p); vol += prDot(v[a].p, h)/(6*PR_SC*PR_SC*PR_SC);
            /* замкнутость: у каждого ребра столько же встречных */
            for (int k = 0; k < 3; k++) { int x = ix[3*t+k], y = ix[3*t+(k+1)%3], bal = 0; for (int u = 0; u < 3*m.solid; u++) { int p = ix[u], q = ix[u - u%3 + (u+1)%3]; bal += same(p, x) && same(q, y); bal -= same(p, y) && same(q, x); } CHECK(!bal); }
            /* развёртка не зеркальна: иначе рельеф вывернут */
            const short *A = (const short *)&v[a].uv, *B = (const short *)&v[b].uv, *C = (const short *)&v[c].uv; float D = (float)(B[0]-A[0])*(C[1]-A[1]) - (float)(C[0]-A[0])*(B[1]-A[1]); CHECK(D < 0); }
        CHECK(vol > (hung ? .00005f : .002f));
        if (kind < PR_ROPE) for (float z = .60f; z < hi[2]; z += .01f) { float a[2] = { 9, 9 }, b[2] = { -9, -9 }; int flat = 0;      /* выше 60 см нет ровной площадки шире 15 см: на предмет нельзя встать */
            for (int t = 0; t < m.nt; t++) { float e[3], f[3], g[3], top = -9, low = 9; const unsigned short *x = ix + 3*t; for (int k = 0; k < 3; k++) { e[k] = v[x[1]].p[k] - v[x[0]].p[k]; f[k] = v[x[2]].p[k] - v[x[0]].p[k]; float q = v[x[k]].p[2]/PR_SC; top = fmaxf(top, q); low = fminf(low, q); } prCross(g, e, f); if (!prUnit(g) || g[2] < .9f || low < z - .005f || top > z + .015f) continue; flat = 1; for (int k = 0; k < 3; k++) for (int q = 0; q < 2; q++) { a[q] = fminf(a[q], v[x[k]].p[q]/PR_SC); b[q] = fmaxf(b[q], v[x[k]].p[q]/PR_SC); } }
            CHECK(!flat || kind == PR_PLANT || fminf(b[0] - a[0], b[1] - a[1]) < .15f); }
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
        for (int i = 0; i < n; i++) { PrSpot o; const PrSlot *w = s + (back ? n - 1 - i : i); int r = prSeldom(w) ? PR_RARE : prPlace(F, nf, w, prKind(w, 0), &o), dup = 0; if (why) why[r]++; if (r) continue; for (int k = 0; k < m; k++) dup |= hypotf(S[k].p[0] - o.p[0], S[k].p[1] - o.p[1]) < .3f; if (!dup) S[m++] = o; CHECK(m < CNT(S)); } }
    return m;
}
/* Кучка: сосед стоит на той же улице, не входит в главный предмет, не дальше 1,3 м от стены и не у двери. */
static void mates(void) {
    int put = 0; for (int door = 0; door < 2; door++) { street(); if (door) for (int i = 0; i < 8; i++) wallX(OX + .5f, OY + 8*i + 2, OY + 8*i + 3.2f, 5, 7.2f, PR_FDOOR); PrSlot s[100];
        for (int j = 0; j < 4; j++) { const PrFace *f = F + j; if (f->flag) continue; int n = prSlots(f, s, 100); for (int i = 0; i < n; i++) { PrSpot a, b; if (prPlace(F, nf, s + i, prKind(s + i, 0), &a)) continue;
            for (int k = 0; k < PR_MATES; k++) { if (prMate(F, nf, s + i, &a, k, &b)) continue; put++; float R = prSize[a.kind].r, r = prSize[b.kind].r; CHECK(hypotf(a.p[0] - b.p[0], a.p[1] - b.p[1]) >= R + r - .001f && b.p[0] - OX - .5f >= r && b.p[0] - OX - .5f < 1.3f && fabsf(b.p[2] - 5) < .01f && b.kind < PR_KINDS);
                for (int q = 0; door && q < 8; q++) CHECK(b.p[1] + r < OY + 8*q + 2 || b.p[1] - r > OY + 8*q + 3.2f); } } } }
    printf("mates: %d places\n", put); CHECK(put > 100); }
static void placement(void) {
    int why[PR_REASONS], kinds = 0; street(); int n = fill(0, why); printf("street 64 m: %d props\n", n); CHECK(n >= 8 && n <= 62);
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
    street(); wallX(OX + .3f, y - 1.4f, y - .5f, 5, 7.2f, PR_FDOOR); GONE(PR_DOORWAY);      /* дверь в нише */
    for (int k = 0; k < 2; k++) { street(); nf -= 2; float e = .65f; if (k) { wallX(OX + .5f, OY, y - e, 4.8f, 11, 0); wallX(OX + .5f, y - e + 1.5f + 1, OY + 64, 4.8f, 11, 0); wallX(OX + .5f, y - .5f, y + .4f, 4.8f, 11, 0); } else { wallX(OX + .5f, OY, y + e, 4.8f, 11, 0); wallX(OX + .5f, y + e + 1.6f, OY + 64, 4.8f, 11, 0); } GONE(PR_OPEN); }      /* проём без створки */
    for (float w = 1.2f; w < 3; w += .4f) { street(); float g = b.p[0] + w; quad(g, OY, 5, g, OY + 64, 5, g, OY + 64, 9, (float[3]){ -1, 0, 0 }, 0); int m = fill(0, why); if (w < 2.7f) { CHECK(why[PR_NARROW] + why[PR_STEP] + why[PR_VOLUME] > 0); for (int i = 0; i < m; i++) CHECK(g - S[i].p[0] > 2.3f); } }      /* узкий проход */
    street(); quad(OX + 1.3f, OY, 5.24f, OX + 12, OY, 5.24f, OX + 12, OY + 64, 5.24f, UP, PR_FGROUND); CHECK(!fill(0, why) && why[PR_STEP] > 0);      /* ступень */
    nf = 0; quad(OX - 1, OY, 5, OX + 12, OY, 5, OX + 12, OY + 64, 5 + 64*.25f, (float[3]){ 0, -.2425f, .9701f }, PR_FGROUND); wallX(OX + .5f, OY, OY + 64, 4.8f, 30, 0); CHECK(!fill(0, why) && why[PR_STEP] > 0);      /* пандус */
    street(); { float x = b.p[0], q = .15f; quad(x - q, y - q, 5.45f, x + q, y - q, 5.45f, x + q, y + q, 5.45f, UP, 0); } GONE(PR_VOLUME);      /* скамья игры */
    street(); quad(OX + .5f, OY, 6.6f, OX + 1.6f, OY, 6.6f, OX + 1.6f, OY + 64, 6.6f, UP, 0); CHECK(!fill(0, why));      /* низкий навес */
    street(); quad(OX + .7f, OY, 5, OX + .7f, OY + 64, 5, OX + .7f, OY + 64, 5.3f, PX, 0); for (int i = 0, m = fill(0, why); i < m; i++) CHECK(S[i].p[0] > OX + .728f + prSize[S[i].kind].r);      /* цоколь выступает: стоим перед ним */
    /* угол: предметы двух стен не пересекаются, плотнее, чем на прямой */
    int near_ = 0, all = 0; for (int k = 0; k < 40; k++) { nf = 0; float x = OX + k*8 + .5f, q = OY + k*24 + .7f; ground(x - 1, q - 1, x + 12, q + 12, 5); wallX(x, q, q + 12, 4.8f, 11, 0); wallY(q, x, x + 12, 4.8f, 11, 0); int m = fill(0, why); all += m; for (int i = 0; i < m; i++) { near_ += S[i].p[0] < x + 1.2f && S[i].p[1] < q + 1.2f; for (int j = 0; j < i; j++) CHECK(hypotf(S[i].p[0] - S[j].p[0], S[i].p[1] - S[j].p[1]) > .99f*(prSize[S[i].kind].r + prSize[S[j].kind].r)); } }
    printf("40 corners: %d props, %d in the corner itself\n", all, near_); CHECK(near_ >= 10);
}
static int whyH[PR_REASONS];
static int hang(int back) {
    int m = 0; memset(whyH, 0, sizeof whyH);
    for (int j = 0; j < nf; j++) { const PrFace *f = F + (back ? nf - 1 - j : j); if (f->flag) continue; PrSlot s[100]; int n = prSlots(f, s, 100);
        for (int i = 0; i < n; i++) { PrSpot o; int r = prHang(F, nf, s + (back ? n - 1 - i : i), &o, 0), dup = 0; whyH[r]++; if (r) continue; for (int k = 0; k < m; k++) dup |= hypotf(S[k].p[0] - o.p[0], S[k].p[1] - o.p[1]) < .3f && S[k].kind == o.kind; if (!dup) S[m++] = o; CHECK(m < CNT(S)); } }
    return m; }
static int count(int n, int kind) { int c = 0; for (int i = 0; i < n; i++) c += S[i].kind == kind; return c; }
static void high(float top, float y0) { nf = 0; ground(OX - 1, y0, OX + 12, y0 + 64, 5); wallX(OX + .5f, y0, y0 + 64, 4.8f, top, 0); quad(OX - 9, y0, top, OX + .5f, y0, top, OX + .5f, y0 + 64, top, UP, 0); }
/* Место хвата: полоса на стене. Ничто висящее не ближе 30 см к ней по стене. */
static void keep(int n, float y0, float y1, float z0, float z1, float gap) {
    for (int i = 0; i < n; i++) { float s = prHung[S[i].kind - PR_KINDS].s + gap - .001f, u = prHung[S[i].kind - PR_KINDS].up + gap - .001f, d = prHung[S[i].kind - PR_KINDS].down + gap - .001f; if (S[i].kind >= PR_DRAPE) continue; CHECK(S[i].p[1] + s <= y0 || S[i].p[1] - s >= y1 || S[i].p[2] + u <= z0 || S[i].p[2] - d >= z1); } }
static void hanging(void) {
    int sum[PR_ALL] = {0}, ivy = 0, n; for (int k = 0; k < 60; k++) { high(11, OY + 64*k); n = hang(0); for (int i = 0; i < n; i++) { sum[S[i].kind]++; ivy += S[i].kind >= PR_IVY; if (S[i].kind < PR_DRAPE) CHECK(S[i].p[2] - prHung[S[i].kind - PR_KINDS].down >= 5 + 3); else CHECK(fabsf(S[i].p[2] - 5) < .002f); CHECK(fabsf(S[i].p[0] - OX - .5f) < .002f); } keep(n, -1e9f, 1e9f, 11, 11, PR_HOLD); }
    float per = 60*64.f; printf("60 walls of 64 m: lantern per %.0f m, linen per %.0f m, ivy per %.0f m\n", per/sum[PR_LANTERN], per/sum[PR_LINEN], per/ivy);
    CHECK(per/sum[PR_LANTERN] > 9 && per/sum[PR_LANTERN] < 26 && per/sum[PR_LINEN] > 40 && ivy > 60);
    high(11, OY); n = hang(0); static PrSpot a[400]; memcpy(a, S, sizeof a); CHECK(n >= 3 && hang(1) == n); for (int i = 0; i < n; i++) { int hit = 0; for (int j = 0; j < n; j++) hit |= !memcmp(&S[j], &a[i], sizeof *a); CHECK(hit); }
    /* помехи на каждой стене: карниз на разной высоте, камень 6 см, тонкая балка, ниша, окно */
    int left[5] = {0}; for (int k = 0; k < 40; k++) for (int what = 0; what < 5; what++) { float y0 = OY + 64*k, y = y0 + 9.3f + k, z = 6.2f + .13f*k; high(11, y0);
        if (!what) { quad(OX + .5f, y0, z, OX + .6f, y0, z, OX + .6f, y0 + 64, z, UP, 0); n = hang(0); keep(n, -1e9f, 1e9f, z, z, PR_HOLD); }
        else if (what == 1) { wallX(OX + .56f, y, y + .3f, z, z + .2f, 0); n = hang(0); keep(n, y, y + .3f, z, z + .2f, PR_HOLD); }
        else if (what == 2) { quad(OX + .5f, y, z, OX + 1.4f, y, z, OX + 1.4f, y + .1f, z, UP, 0); n = hang(0); keep(n, y, y + .1f, z, z, PR_HOLD); }
        else if (what == 3) { nf -= 4; wallX(OX + .5f, y0, y, 4.8f, 11, 0); wallX(OX + .5f, y + 1.2f, y0 + 64, 4.8f, 11, 0); wallX(OX + .3f, y, y + 1.2f, 4.8f, 11, 0); n = hang(0); for (int i = 0; i < n; i++) if (S[i].kind < PR_DRAPE && fabsf(S[i].p[0] - OX - .5f) < .01f) { float s = prHung[S[i].kind - PR_KINDS].s; CHECK(S[i].p[1] + s <= y - .299f || S[i].p[1] - s >= y + 1.499f); } }
        else { wallX(OX + .52f, y, y + 1, z, z + 1.4f, PR_FWINDOW); n = hang(0); keep(n, y, y + 1, z, z + 1.4f, PR_HOLD); }
        left[what] += n; }
    printf("40 walls with a hold: %d by a cornice, %d by a stone, %d by a beam, %d by a niche, %d by a window\n", left[0], left[1], left[2], left[3], left[4]); for (int i = 0; i < 5; i++) CHECK(left[i] > 40);
    high(7.5f, OY); n = hang(0); CHECK(!count(n, PR_LANTERN) && !count(n, PR_LINEN));      /* стена ниже фонаря */
    high(11, OY); F[0].flag = F[1].flag = 0; CHECK(!hang(0) && whyH[PR_NODATA] > 0);
    /* карниз 12 x 15 см: плющ и ткань лежат на нём, а не висят перед ним */
    int over = 0, cloth = 0, thin[2] = {0}; for (int k = 0; k < 60; k++) for (int low = 0; low < 2; low++) { float y0 = OY + 64*k, y1 = y0 + 64, z = low ? 6.3f : 8.2f; high(11, y0); quad(OX + .5f, y0, z, OX + .62f, y0, z, OX + .62f, y1, z, UP, 0); wallX(OX + .62f, y0, y1, z - .15f, z, 0); quad(OX + .5f, y0, z - .15f, OX + .62f, y0, z - .15f, OX + .62f, y1, z - .15f, UP, 0);
        for (int j = 2; j < 4; j++) { PrSlot s[100]; int m = prSlots(F + j, s, 100); for (int i = 0; i < m; i++) { PrSpot o; PrMesh q = { v, ix, nn, 0, 0, 0 }; if (prHang(F, nf, s + i, &o, &q) || o.kind < PR_DRAPE) continue; CHECK(q.nv > 100 && q.nv <= PR_MAXV && q.nt <= PR_MAXT); over += o.kind == PR_IVY; cloth += o.kind == PR_DRAPE; if (o.kind == PR_DRAPE) CHECK(fabsf(o.p[2] - z) < .01f);
            for (int e = 0; e < q.nv; e++) { float out = -v[e].p[1]/PR_SC, up = o.p[2] + v[e].p[2]/PR_SC, n[3], t[3]; dir(v[e].n, n); dir(v[e].t, t); CHECK(fabsf(prDot(n, n) - 1) < .06f && fabsf(prDot(n, t)) < .12f); int on = up < z - .01f && up > z - .14f; if (o.kind == PR_DRAPE) { if (on) CHECK(out > .12f && out < .15f); CHECK(out > -.001f && out < .16f); } else { CHECK(out < .34f && up < 8.1f); if (low) { thin[0] += up > z - .13f && up < z - .02f && out > .11f; thin[1] += up > z - .5f && up < z - .39f; } } } } } }
    printf("120 walls with a ledge: %d ivies, %d cloths, leaves on the ledge %d, same band below %d\n", over, cloth, thin[0], thin[1]); CHECK(over > 20 && cloth > 5 && thin[0] > 0 && thin[0]*2 < thin[1]);
    int creep = 0; for (int k = 0; k < 80; k++) { nf = 0; float x = OX + k*8 + .5f, q = OY + k*24 + .7f; ground(x - 12, q - 12, x + 12, q + 12, 5); wallX(x, q - 7, q, 4.8f, 10, 0); quad(x - 8, q - 7, 10, x, q - 7, 10, x, q, 10, UP, 0); quad(x - 8, q, 4.8f, x, q, 4.8f, x, q, 10, PY, 0); int m = hang(0); for (int i = 0; i < m; i++) if (S[i].kind == PR_IVY && fabsf(S[i].p[0] - x) < .01f && q - S[i].p[1] < .4f) { creep++; CHECK(S[i].p[1] + .3f <= q); } }
    printf("80 outer corners: %d with ivy\n", creep); CHECK(creep >= 3);
    /* бочка не стоит там, откуда лезут: выступ в 1..3 м над ней убирает её, выше не мешает */
    for (int k = 0; k < 3; k++) { street(); float z = k == 0 ? 6.6f : k == 1 ? 7.8f : 8.6f; quad(OX + .5f, OY, z, OX + .62f, OY, z, OX + .62f, OY + 64, z, UP, 0); PrSlot s[100]; int ok = 0, base = 0; for (int e = 2; e < 4; e++) { int m = prSlots(F + e, s, 100); for (int i = 0; i < m; i++) { PrSpot o; base += !prPlace(F, nf, s + i, PR_BARREL, &o); ok += !prStreet(F, nf, s + i, &o); } } CHECK(k == 0 || base > 0); CHECK(k == 2 ? ok > 0 : !ok); }
}
static void shadows(void) {      /* пятно лежит на земле с её наклоном и на экране там же, где без сдвига. Гасит не больше четверти света и не шире дна на ладонь */
    street(); nf = 0; quad(OX - 1, OY, 5, OX + 12, OY, 5, OX + 12, OY + 64, 5 + 64*.05f, (float[3]){ 0, -.05f, .9987f }, PR_FGROUND); wallX(OX + .5f, OY, OY + 64, 4.8f, 11, 0); int seen_ = 0;
    PrSlot s[100]; int n = prSlots(F + 2, s, 100); for (int i = 0; i < n; i++) { PrSpot o; if (prPlace(F, nf, s + i, prKind(s + i, 0), &o)) continue; seen_++; CHECK(fabsf(o.g[1] - .05f) < .004f && fabsf(o.g[0]) < .004f);
        const float eye[3] = { o.p[0] + 4, o.p[1] - 3, o.p[2] + 1.7f }; V q[12]; CHECK(prShadow(q, &o, eye, 1, .03f) == 6); { float w = 0; for (int k = 0; k < 6; k++) { CHECK((q[k].c >> 24) <= 64); for (int j = 0; j < 6; j++) { float t = (q[k].p[0] - q[j].p[0])/PR_SC; if (t > w) w = t; } } CHECK(w < 2*prSize[o.kind].r + .3f); }
        for (int k = 0; k < 6; k++) { float d[3] = { q[k].p[0]/PR_SC, q[k].p[1]/PR_SC, q[k].p[2]/PR_SC }, l = sqrtf(prDot(d, d)), full, h; full = -eye[2] + o.p[2]; float a = d[2] - (o.g[0]*d[0] + o.g[1]*d[1]), c = full + o.g[0]*(eye[0] - o.p[0]) + o.g[1]*(eye[1] - o.p[1]); h = c/a; CHECK(h > 1 && (h - 1)*l > .028f && (h - 1)*l < .09f); } }
    CHECK(seen_ > 2); }
static void snaps(void) {
    /* Стена из двух плоскостей в 3 см: место с любой из них попадает в одну точку на передней. Дальше 35 см перед стеной — не она. */
    street(); wallX(OX + .53f, OY, OY + 64, 6, 7, 0); { PrSlot a = { { OX + .5f, OY + 10, 11 }, { 1, 0, 0 }, 11, 4.8f, 1, 1, 1 }, b = a, c = a; b.x[0] = OX + .53f; c.x[0] = OX + 1; CHECK(prSnap(F, nf, &a, 5) && prSnap(F, nf, &b, 5) && !memcmp(a.x, b.x, 8) && fabsf(a.x[0] - OX - .53f) < .003f && !prSnap(F, nf, &c, 5)); } }
int main(void) { setbuf(stdout, 0); meshes(); placement(); mates(); hanging(); shadows(); snaps(); puts("props OK"); return 0; }
