/* experiment: what does cape.h do with one bad frame of game points */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "cape.h"
#define W_ 10
#define H_ 20
static Cloth C;
static float P[W_*H_][6];
static unsigned short IX[2*(W_-1)*(H_-1)*3];
static unsigned char GEO[W_*H_];
static void pose(float t, float ox) { for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) { float *p = P[y*W_ + x]; p[0] = ox + x*.07f; p[1] = .02f*sinf(t*2 + y*.3f)*y/H_; p[2] = 1.6f - y*.07f; p[3] = 0; p[4] = 1; p[5] = 0; } }
static int run(int mode, ClPar k, const char *name) {
    int n = 0; for (int y = 0; y < H_-1; y++) for (int x = 0; x < W_-1; x++) { int a = y*W_ + x; IX[n++] = a; IX[n++] = a+1; IX[n++] = a+W_; IX[n++] = a+1; IX[n++] = a+W_+1; IX[n++] = a+W_; }
    for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) GEO[y*W_+x] = y*7;
    pose(0, 0); if (!cl_make(&C, (unsigned char *)P, 24, W_*H_, IX, 0, n/3, GEO, 0, 0, k)) { printf("make failed\n"); return 1; }
    cl_target(&C, (unsigned char *)P, 24);
    int badFrames = 0, lastBad = -1; float worst = 0;
    for (int f = 0; f < 700; f++) { pose(f/60.f, 0);
        if (f == 200) { if (mode == 1) P[10*W_ + 5][0] = NAN; if (mode == 2) for (int i = 12*W_; i < 14*W_; i++) { P[i][0] += 3; P[i][1] += 2; } if (mode == 3) P[10*W_+5][0] = 1e30f; if (mode == 4) P[10*W_+5][0] = 1e15f; if (mode == 5) P[10*W_+5][0] = 5e4f; }
        cl_target(&C, (unsigned char *)P, 24); cl_step(&C, 1/60.f, 1);
        int nan = 0; float dev = 0; for (int i = 0; i < C.np; i++) for (int j = 0; j < 3; j++) { float d = C.y[i][j] - C.g0[i][j]; if (!(C.y[i][j] == C.y[i][j]) || fabsf(C.y[i][j]) > 1e6f) nan++; }
        /* deviation from the true game points of this frame */
        for (int i = 0; i < W_*H_; i++) if (C.rep[i] == i) { float d2 = 0; for (int j = 0; j < 3; j++) { float d = C.y[C.pt[i]][j] - P[i][j]; d2 += d*d; } if (d2 == d2 && d2 > dev) dev = d2; }
        dev = sqrtf(dev); int bad = nan || dev > .25f; if (f > 200 && bad) { badFrames++; lastBad = f; if (dev > worst) worst = dev; }
        if (f == 199 || f == 200 || f == 201 || f == 205 || f == 215 || f == 230 || f == 260 || f == 400 || f == 699) printf("  %s frame %d: non-finite coords %d of %d, max deviation from game points %.2f m\n", name, f, nan, C.np*3, dev); }
    printf("%s: frames after the bad one still wrong: %d (last at frame %d, bad frame was 200), worst %.2f m\n\n", name, badFrames, lastBad, worst); return 0; }
int main(void) { ClPar cape = { .12f, .035f, .6f, 1.f, 16, .12f }, skirt = { .13f, .012f, .55f, .45f };
    run(0, cape, "cape clean"); run(1, cape, "cape one NaN vertex for one frame"); run(3, cape, "cape one 1e30 vertex for one frame"); run(2, cape, "cape 20 stale vertices 3.6 m away for one frame");
    run(1, skirt, "skirt one NaN vertex for one frame"); run(2, skirt, "skirt 20 stale"); run(4, cape, "cape 1e15"); run(5, cape, "cape 5e4"); run(3, skirt, "skirt 1e30"); run(4, skirt, "skirt 1e15"); return 0; }
