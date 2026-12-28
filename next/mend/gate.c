/* effects-2: after eagle vision the colour and depth copies are old. The reflection waits for a fresh pair, and in ordinary frames it never waits. */
#include "fake.h"
typedef struct { void *r[16]; } R; static R box, *aoR = &box, *ltR = &box, *pnR = &box; enum { lC, aZ }; static int wtBad, wtOff, aoF = -9, aoDone = -9, aoZf = -9, eagleFr = -99;
#include "cut.h"
int main(void) { for (int i = 0; i < 16; i++) box.r[i] = &box; int shown = 0, copy = -99;
    for (frameNo = 1; frameNo < 60; frameNo++) { int eagle = frameNo >= 20 && frameNo < 40; aoF = frameNo;
        int g = gate(); if (g) { CHECK(frameNo - copy <= 2); shown++; } if (frameNo > 3 && frameNo < 20) CHECK(g); if (frameNo > 44) CHECK(g);      /* wet() runs before this frame's own copy */
        if (eagle) eagleFr = frameNo; aoDone = frameNo; if (frameNo - eagleFr >= 3) aoZf = copy = frameNo; }      /* SRect stamps aoDone, ao() copies only outside eagle vision */
    CHECK(shown > 30); return 0; }
