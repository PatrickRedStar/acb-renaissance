/* pottest IN OUT — горшки без игры: IN: nv,n,mi, точки 24, поток 4, индексы; OUT: nv,n, точки, поток, индексы */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <emmintrin.h>
#include "pots.h"
int main(int c, char **a) { FILE *f = fopen(a[1], "rb"); int h[3]; fread(h, 4, 3, f); int nv = h[0], n = h[1]; PotV *v = malloc(nv*24); unsigned *l = malloc(nv*4); unsigned short *ix = malloc(n*6); fread(v, 24, nv, f); fread(l, 4, nv, f); fread(ix, 6, n, f); int mv = n*PK_*2 + 6*n*(PS_ + 1), mi = n*PS_*PS_*6 + 18*n*PS_; PotV *o = malloc(mv*24); unsigned *lo = malloc(mv*4); unsigned short *oi = malloc(mi*2);
  PtE *E = malloc(3*n*sizeof *E); int *w = malloc(nv*4), *hd = malloc(nv*4), on = 0; PtW *W = malloc(sizeof *W); clock_t t = clock(); int m = pot_make(v, l, ix, h[2], nv, n, o, lo, oi, E, w, hd, W, &on); double ms = (clock() - t)*1000./CLOCKS_PER_SEC; int bad = m <= 0 || on > mv || on > 65535 || m*3 > mi; for (int i = 0; i < 3*m; i++) bad |= oi[i] >= on;
  int op = 0, rg = 0; for (int i = 0; i < 3*n; i++) op += E[i].open, rg += E[i].ring; printf("было %d, стало %d треугольников, %d точек (предел %d), открытых рёбер %d, ободков %d, %.2f мс -> %s\n", n, m, on, mv, op, rg, ms, bad ? "провал" : "дожили"); f = fopen(a[2], "wb"); int g[2] = { on, m }; fwrite(g, 4, 2, f); fwrite(o, 24, on, f); fwrite(lo, 4, on, f); fwrite(oi, 6, m, f); fclose(f); return bad; }
