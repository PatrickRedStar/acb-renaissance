/* Проверка «над корнем лежит плита»: плита 1..2 м на высоте Z, участок без поворота и с поворотом на 90° и сдвигом. */
#define DllMain DM
#include "blades.c"
#undef DllMain
static HANDLE out; static int bad_; static void Pr(const char *f, ...) { char b[300]; DWORD w; va_list a; va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(out, b, n, &w, 0); }
static void slab(float z) { static float T[2][9]; float q[2][9] = { { 1, 1, z, 2, 1, z, 2, 2, z }, { 1, 1, z, 1, 2, z, 2, 2, z } }; memcpy(T, q, sizeof q); Tc = T; Cv[5].id = 9; Cv[5].st = 1; Cv[5].at = 0; Cv[5].n = 2; Cv[5].lo[0] = Cv[5].lo[1] = 1; Cv[5].hi[0] = Cv[5].hi[1] = 2; Cv[5].lo[2] = Cv[5].hi[2] = z; }
static void want(const char *n, int a, int b) { if (a != b) { bad_ = 1; Pr("ОШИБКА %s: %d вместо %d", n, a, b); } }
void start(void) { out = CreateFileA("out.txt", GENERIC_WRITE, 1, 0, 2, 0, 0); static Patch p; Cell c = { 1, 0, 0, 0 }; static const float I[12] = { 1,0,0,0, 0,1,0,0, 0,0,1,0 }, R[12] = { 0,-1,0,3, 1,0,0,0, 0,0,1,-5 };
    memcpy(p.W, I, 48); slab(.1f); coverCell(&c, &p); want("под плитой", covered(p.W, 1.5f, 1.4f, 0, .2f), 1); want("под второй половиной", covered(p.W, 1.2f, 1.8f, 0, .2f), 1); want("рядом", covered(p.W, .9f, 1.5f, 0, .2f), 0); want("травинка ниже плиты", covered(p.W, 1.5f, 1.5f, 0, .05f), 0); want("корень на плите", covered(p.W, 1.5f, 1.5f, .1f, .2f), 0);
    slab(-5 + .1f); memcpy(p.W, R, 48); coverCell(&c, &p); want("поворот: мир (1.5,1.5)", covered(p.W, 1.5f, 1.5f, 0, .2f), 1); want("поворот: мир (2.5,1.5)", covered(p.W, 1.5f, .5f, 0, .2f), 0);
    memcpy(p.W, I, 48); slab(2.f); coverCell(&c, &p); want("навес на 2 м", covered(p.W, 1.5f, 1.5f, 0, .2f), 0); Pr(bad_ ? "провал" : "дожили"); ExitProcess(bad_); }
