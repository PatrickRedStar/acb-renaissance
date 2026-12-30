/* capetest СЕТКА.bin ВЫХОД.bin D eps air flut — прогон ткани по захвату из игры; печатает время шага и растяжение */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cape.h"
static Cloth C;
int main(int n, char **a) {
    FILE *f = fopen(a[1], "rb"), *o = fopen(a[2], "wb"); int h[4]; fread(h, 4, 4, f); int nv = h[0], nt = h[1], fr = h[2], ne = h[3]; unsigned short *ix = malloc(nt*6), *ln = malloc(ne*2 + 2); unsigned char *ge = malloc(nv); fread(ix, 6, nt, f); fread(ge, 1, nv, f); fread(ln, 2, ne, f); float *p = malloc(nv*12); ClPar k = { atof(a[3]), atof(a[4]), atof(a[5]), atof(a[6]), n > 7 ? atoi(a[7]) : 0, n > 8 ? atof(a[8]) : 0 }; double T = 0, mx = 0, st = 0, sm = 0; int bad = 0;
    for (int i = 0; i < fr; i++) { fread(p, 12, nv, f); if (!i) { if (!cl_make(&C, (void *)p, 12, nv, ix, 0, nt, ge, ln, ne, k)) { puts("провал: сетка"); return 1; } int H[4] = { C.np, C.nft, fr, C.nc }; fwrite(H, 4, 4, o); fwrite(C.ft, 6, C.nft, o); }
        struct timespec x, y; clock_gettime(CLOCK_MONOTONIC, &x); cl_target(&C, (void *)p, 12); cl_step(&C, 1/60.f, 1); clock_gettime(CLOCK_MONOTONIC, &y); double t = (y.tv_sec - x.tv_sec)*1e3 + (y.tv_nsec - x.tv_nsec)*1e-6; T += t; if (t > mx) mx = t; for (int e = 0; e < C.ne*3; e += 3) { float d = 0; for (int j = 0; j < 3; j++) { float v = C.x[C.c[e].a][j] - C.x[C.c[e].b][j]; d += v*v; if (!(v*v < 1e6f)) bad++; } double s = cl_sq(d)/C.c[e].l; if (s > sm) sm = s; st += s; } fwrite(C.y, 12, C.np, o); }
    printf("частиц %d, связей %d, шаг %.3f мс (худший %.3f), растяжение среднее %.3f, худшее %.2f, сломано %d -> %s\n", C.np, C.nc, T/fr, mx, st/fr/C.ne, sm, bad, bad ? "провал" : "дожили"); return bad != 0;
}
