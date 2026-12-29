/* How much of its past the main sky keeps. k: constants of sky.h from c4, old: camera rows of the last frame, h: height of the target. */
#define SK_DEEP 1.9f      /* km above the eye: the wind is right for the middle of the cloud layer, up to half off at its rims */
static float skWd[2]; static int skMv;      /* wind of the last frame; last frame that was turned or drawn whole */
static void skHist(float k[16][4], float old[3][4], float h) {
    float m = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float x = ab(old[i][j] - k[i][j]); if (x > m) m = x; }
    if (m*.5f*h/sq(skD(k[2], k[2])) > .1f) skMv = frameNo;      /* a tenth of a pixel */
    for (int i = 11; i < 14; i++) k[i][2] += (k[i][0]*(k[10][0] - skWd[0]) + k[i][1]*(k[10][1] - skWd[1]))/SK_DEEP;
    /* A point is new every fourth frame: from a third on, the plain mean of all it has seen since the turn, a tenth at least. */
    float n = frameNo - skMv; k[14][0] = n < 8 ? SKKQ : n < 36 ? 4/(4 + n) : .1f; k[14][1] = n < 16 ? 1 - n/16 : 0; }
