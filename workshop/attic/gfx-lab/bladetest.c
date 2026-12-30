/* bladetest.c — травинки у края дороги тем же кодом, что в игре (blade.h), без Windows: печатает место, рост, наклон, цвет. bladetest 0|1: 0 — прежняя форма */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
typedef unsigned DWORD; static DWORD rs = 12345; static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFF)*(1.f/16777216.f); } static float sinf_(float x) { return sinf(x); }
#include "blade.h"
int main(int c, char **v) { int nw = atoi(v[1]); float HG_ = atof(v[2]), D = atof(v[3]); int n = 0; for (int i = 0; i < (int)(6*9*D); i++) { float x = rnd()*6 - 2.2f, y = rnd()*9 + .8f, w = .15f*sinf(y*.7f), g = .5f + (-x + w)*1.1f, cl; g = g < 0 ? 0 : g > 1 ? 1 : g; cl = .5f + .27f*sinf_(x*1.7f + 1.3f*sinf_(y*.9f)) + .23f*sinf_(y*2.3f + 1.7f*sinf_(x*1.1f));
        if (nw) g = edgeG(g, x, y); if ((g - .42f)*3.2f < rnd()) continue; if (cl < .35f && rnd() > .45f + 1.5f*cl) continue; Bld b; if (nw) blade(&b, x, y, g, cl, HG_, .38f, .8f); else { b.h = HG_*(.45f + .75f*rnd())*(.55f + .45f*g)*(.6f + .75f*cl); b.ln = b.h*(.15f + .5f*rnd()); b.br = .78f + .22f*rnd(); b.root = .38f; b.mid = .8f; b.dry = 0; }
        printf("%.3f %.3f %.4f %.4f %.3f %.3f %.3f %d %.3f %.3f\n", x, y, b.h, b.ln, b.br, b.root, b.mid, b.dry, rnd()*6.2832f, rnd()*6.2832f); n++; } fprintf(stderr, "травинок %d\n", n); return 0; }
