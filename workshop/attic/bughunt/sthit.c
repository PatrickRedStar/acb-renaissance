/* cost of the per-frame visibility probe in straws.h (STO triangles a frame) on a synthetic stack */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
typedef unsigned char BYTE; typedef unsigned short WORD; typedef unsigned int UINT;
static float sq(float x) { return sqrtf(x); }
static void nrm3(float *v) { float l = sq(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); l = l > 1e-6f ? 1/l : 0; v[0] *= l; v[1] *= l; v[2] *= l; }
static void crs(float *o, const float *a, const float *b) { o[0] = a[1]*b[2] - a[2]*b[1]; o[1] = a[2]*b[0] - a[0]*b[2]; o[2] = a[0]*b[1] - a[1]*b[0]; }
static float dt3(const float *a, const float *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
#define VP(q, c) (((short *)(a + (q)*32))[c]*(10/32767.f))
#define VN(q, c) (a[(q)*32 + 8 + (c)] - 127.f)
static int stHit(const BYTE *a, const WORD *x, UINT mi, UINT n, UINT self, const float *o, const float *r) {
    for (UINT j = 0; j < n; j++) { if (j == self) continue; UINT v[3] = { x[3*j] - mi, x[3*j+1] - mi, x[3*j+2] - mi }; float A[3], e[3], g[3], p[3], t[3], q[3]; for (int i = 0; i < 3; i++) { A[i] = VP(v[0], i); t[i] = o[i] - A[i]; } if (dt3(t, t) > 4) continue; for (int i = 0; i < 3; i++) { e[i] = VP(v[1], i) - A[i]; g[i] = VP(v[2], i) - A[i]; }
        crs(p, r, g); float D = dt3(e, p); if (D < 1e-7f && D > -1e-7f) continue; D = 1/D; float u = dt3(t, p)*D; if (u < 0 || u > 1) continue; crs(q, t, e); float w = dt3(r, q)*D; if (w < 0 || u + w > 1) continue; float l = dt3(g, q)*D; if (l > .03f && l < 1.5f) return 1; }
    return 0; }
int main(void) { enum { N = 1536, NV = N*3 }; static BYTE buf[NV*32]; static WORD ix[N*3]; BYTE *a = buf; srand(1);
    /* cards on a dome of radius 1.2 m: most triangles are open to the outside, as on a haystack's surface */
    for (int j = 0; j < N; j++) { float th = 6.2832f*rand()/RAND_MAX, ph = 1.5f*rand()/RAND_MAX, R = 1.2f, c[3] = { R*cosf(th)*cosf(ph), R*sinf(th)*cosf(ph), R*sinf(ph) }; for (int k = 0; k < 3; k++) { int v = 3*j + k; short *p = (short *)(buf + v*32); for (int i = 0; i < 3; i++) { p[i] = (short)((c[i] + .25f*(rand()/(float)RAND_MAX - .5f))*3276.7f); buf[v*32 + 8 + i] = (BYTE)(c[i]/R*127 + 127); } ix[v] = v; } }
    struct timespec t0, t1; int open = 0; double worst = 0, total = 0; int frames = 0;
    for (int seen = 0; seen < N; frames++) { clock_gettime(CLOCK_MONOTONIC, &t0);
        for (int c = 0; c < 40 && seen < N; c++, seen++) { UINT j = seen, v[3] = { ix[3*j], ix[3*j+1], ix[3*j+2] }; int o = 0; static const float Z[3] = { 0, 0, 1 };
            for (int q = 0; q < 3; q++) { float P[3], Nn[3]; for (int i = 0; i < 3; i++) { P[i] = .2f*(VP(v[0], i) + VP(v[1], i) + VP(v[2], i)) + .4f*VP(v[q], i); Nn[i] = VN(v[0], i) + VN(v[1], i) + VN(v[2], i); } nrm3(Nn); o += !stHit(a, ix, 0, N, j, P, Nn) || (Nn[2] > -.3f && !stHit(a, ix, 0, N, j, P, Z)); } open += o; }
        clock_gettime(CLOCK_MONOTONIC, &t1); double ms = (t1.tv_sec - t0.tv_sec)*1e3 + (t1.tv_nsec - t0.tv_nsec)*1e-6; total += ms; if (ms > worst) worst = ms; }
    printf("triangles %d: %d frames of probing, mean %.2f ms a frame, worst %.2f ms (open score %d)\n", N, frames, total/frames, worst, open); return 0; }
