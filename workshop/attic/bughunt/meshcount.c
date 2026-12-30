#include <stdio.h>
#include <string.h>
#include <math.h>
typedef unsigned int DWORD; typedef unsigned short WORD; typedef unsigned char BYTE;
typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;
static float sinf_(float x) { float k = x*.15915494f; int i = (int)k; if (i > k) i--; x = (k - i)*2 - 1; float a = x < 0 ? -x : x, y = 4*x*(1 - a); return -(.225f*(y*(y < 0 ? -y : y) - y) + y); }
static float sq(float x) { return sqrtf(x); } static float ab(float x) { return x < 0 ? -x : x; }
static int fl(float x) { int i = (int)x; return i > x ? i - 1 : i; }
static unsigned long long tsc(void) { return 0; }
#include "props_mesh.h"
#include "props_place.h"
#include "props_hang.h"
#define GUARD 4096
static V prV[PR_MAXV+GUARD]; static WORD prI[3*(PR_MAXT+GUARD)]; static float prN[PR_MAXV+GUARD][3];
int main(void) {
    for (int k = 0; k < 2*PR_DRAPE; k++) { PrMesh m = { prV, prI, prN, 0, 0, 0 }; if (k/2 < PR_KINDS) prBuild(&m, k/2, k & 1); else prBuildHung(&m, k/2, k & 1);
        printf("kind %d coarse %d nv %d (max %d) nt %d (max %d) solid %d %s\n", k/2, k&1, m.nv, PR_MAXV, m.nt, PR_MAXT, m.solid, m.nv > PR_MAXV || m.nt > PR_MAXT ? "OVERFLOW" : ""); }
    /* ivy worst case over forms and seeds with a flat wall profile */
    static PrLine col[PR_COLS]; int maxv = 0, maxt = 0;
    for (int c = 0; c < PR_COLS; c++) { col[c].n = 0; for (int i = 0; i < 60; i++) prAdd(&col[c], 0, .1f + .05f*i); }
    for (int form = 0; form < 6; form++) for (unsigned s = 1; s < 20000; s++) { PrMesh m = { prV, prI, prN, 0, 0, 0 }; prIvy(&m, form, s*2654435761u, col, 0); if (m.nv > maxv) maxv = m.nv; if (m.nt > maxt) maxt = m.nt; }
    printf("ivy max nv %d nt %d\n", maxv, maxt);
    { PrMesh m = { prV, prI, prN, 0, 0, 0 }; prDrape(&m, 12345, &col[0], 0, 3, 2.9f, .2f, .1f, .8f, .46f); printf("drape nv %d nt %d\n", m.nv, m.nt); }
    return 0; }
