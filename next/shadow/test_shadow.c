/* Выбор клеток карты теней и матрица «сетка -> клетка»: предмет должен попасть туда, куда за ним посмотрит шейдер (sun.hlsl). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char BYTE;
static float ab(float x) { return fabsf(x); }
typedef unsigned DWORD; typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;
static float sinf_(float x) { return sinf(x); }
static float sq(float x) { return sqrtf(x); }
static int fl(float x) { return (int)floorf(x); }
static unsigned long long tsc(void) { return 0; }
#pragma clang diagnostic ignored "-Wunused-function"      /* из слоя props нужны только сетки */
#include "../props/props_mesh.h"
#include "../props/props_place.h"
#include "../props/props_hang.h"
#include "shadow_math.h"
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
static const float W[4] = { 153.75f, 32, 14, 6.7f };
/* in_ и выбор клетки из sun.hlsl, w — радиус полутени */
static int pick(const ShSun *q, const float *x, float w) { int t = 0; for (int k = 1; k < 4; k++) { float m = 1e9f; for (int i = 0; i < 2; i++) { float u = x[i]*q->s[k][i] + q->o[k][i], e = (u < 1 - u ? u : 1 - u) - ab(q->s[k][i])*w; if (e < m) m = e; } if (m >= .0022f && .0117f >= ab(q->s[k][0])*w) t = k; } return t; }
/* Настоящие сетки в масштабе слоя: предмет внутри своего шара, а в клетке занимает не больше его. Без SH_PROP бочка накрывала всю карту */
static void meshes(const ShSun *q) {
    static V v[PR_MAXV]; static unsigned short ix[3*PR_MAXT]; static float nn[PR_MAXV][3]; const float at[12] = { 1,0,0,645, 0,1,0,-298, 0,0,1,6 };
    for (int kind = 0; kind < PR_DRAPE; kind++) for (int far_ = 0; far_ < 2; far_++) { PrMesh m = { v, ix, nn, 0, 0, 0 }; if (kind < PR_KINDS) prBuild(&m, kind, far_); else prBuildHung(&m, kind, far_); float mid, R = shBall(kind, &mid), big = 0;
        for (int i = 0; i < m.nv; i++) { float p[3]; for (int k = 0; k < 3; k++) p[k] = v[i].p[k]*SH_PROP; float r = sqrtf(p[0]*p[0] + p[1]*p[1] + (p[2] - mid)*(p[2] - mid)); if (r > big) big = r; CHECK(r <= R);
            for (int t = 0; t < 4; t++) { float M[16]; shRows(q, t, 4096, at, M); for (int k = 0; k < 2; k++) { const float *a = M + 4*k; CHECK(fabsf(a[0]*p[0] + a[1]*p[1] + a[2]*(p[2] - mid)) <= 2*R*fabsf(q->s[t][k])*1.001f); } } }
        CHECK(big > .1f); } }
int main(void) {
    float s[3] = { .62f, -.42f, .66f }, n = sqrtf(s[0]*s[0] + s[1]*s[1] + s[2]*s[2]), l[12] = {0}, c[22][4] = {{0}}; for (int i = 0; i < 3; i++) s[i] /= n;
    float h = sqrtf(s[0]*s[0] + s[1]*s[1]); l[0] = s[1]/h; l[1] = -s[0]/h; l[4] = s[1]*l[2] - s[2]*l[1]; l[5] = s[2]*l[0] - s[0]*l[2]; l[6] = s[0]*l[1] - s[1]*l[0]; memcpy(l + 8, s, 12);
    static const int S[4] = { 18, 19, 16, 14 }, O[4] = { 20, 21, 17, 15 }; const float eye[3] = { 643, -300, 7 };
    for (int k = 0; k < 4; k++) { float *a = c[S[k]], *b = c[O[k]]; a[0] = 1/W[k]; a[1] = -1/W[k]; a[2] = -1/400.f; for (int i = 0; i < 3; i++) { float x = l[4*i]*eye[0] + l[4*i+1]*eye[1] + l[4*i+2]*eye[2]; b[i] = .5f - x*a[i]; } }
    ShSun q; CHECK(shSun(&q, l, (const float (*)[4])c)); { float bad[22][4]; memcpy(bad, c, sizeof c); bad[14][2] = 1; CHECK(!shSun(&q, l, (const float (*)[4])bad)); CHECK(shSun(&q, l, (const float (*)[4])c)); }
    meshes(&q); int used[4] = {0}, draws = 0, none = 0; srand(1);
    for (int i = 0; i < 200000; i++) { float p[3], r = .7f + 1.1f*(i & 1), high = i & 1 ? 9 : 1.5f; for (int k = 0; k < 3; k++) p[k] = eye[k] + (rand()/(float)RAND_MAX - .5f)*(k < 2 ? 90 : 12);
        int m = shTiles(&q, p, r, high); if (!m) { none++; continue; } for (int k = 0; k < 4; k++) draws += m >> k & 1;
        for (int j = 0; j < 4; j++) { float v[3], x[3], g[2]; for (int k = 0; k < 3; k++) v[k] = p[k] + (rand()/(float)RAND_MAX - .5f)*1.1f*r; for (int k = 0; k < 3; k++) x[k] = l[4*k]*v[0] + l[4*k+1]*v[1] + l[4*k+2]*v[2];
            float w = 1.32f*.006f*high/s[2]*(rand()/(float)RAND_MAX); int t = pick(&q, x, w); if (t == 0 && (fabsf(x[0]*q.s[0][0] + q.o[0][0] - .5f) > .5f || fabsf(x[1]*q.s[0][1] + q.o[0][1] - .5f) > .5f)) continue;
            CHECK(m >> t & 1); used[t]++;
            /* точка сетки после матрицы попадает ровно в тексель, который выберет проба */
            float M[16], I[12] = { 1,0,0,p[0], 0,1,0,p[1], 0,0,1,p[2] }, a[3] = { v[0] - p[0], v[1] - p[1], v[2] - p[2] }; shRows(&q, t, 4096, I, M); for (int k = 0; k < 2; k++) g[k] = M[4*k]*a[0] + M[4*k+1]*a[1] + M[4*k+2]*a[2] + M[4*k+3];
            float px = (g[0] + 1)*2048 + .5f, py = (1 - g[1])*2048 + .5f; CHECK(fabsf(px - 4096*(x[0]*q.s[t][0] + q.o[t][0])) < .6f && fabsf(py - 4096*(x[1]*q.s[t][1] + q.o[t][1])) < .6f);
            CHECK(fabsf(M[8]*a[0] + M[9]*a[1] + M[10]*a[2] + M[11] - (x[2]*q.s[t][2] + q.o[t][2])) < 1e-4f); } }
    for (int k = 0; k < 4; k++) CHECK(used[k] > 100); CHECK(draws < 2*(200000 - none));
    printf("shadow cells OK: %d %d %d %d, draws per object %.2f\n", used[0], used[1], used[2], used[3], draws/(200000. - none)); return 0; }
