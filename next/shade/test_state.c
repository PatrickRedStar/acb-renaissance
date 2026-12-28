#include <math.h>
#include <stdio.h>
typedef unsigned DWORD; static const char *env;
static DWORD GetEnvironmentVariableA(const char *n, char *v, DWORD s) { (void)n; (void)s; if (!env) return 0; v[0] = env[0]; v[1] = 0; return 1; }
#define Log(...) ((void)0)
static float sq(float x) { return sqrtf(x); }
#include "shade_state.h"
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(int c, char **v) {
    env = c > 1 ? v[1] : 0; CHECK(shOn() == !env);
    float a = 0; for (int f = 1; f < 900; f++) { float d = shDay(f, f < 450 ? f : 449, 1.4f); CHECK(d >= 0 && d <= 1 && fabsf(d - a) < .021f && d == shDay(f, f, 0)); a = d; if (f == 449) CHECK(d > .99f); } CHECK(a < .01f);
    float w[12] = { 1, 0, 0, 5, 0, .6f, 1.6f, 5, 0, -.8f, .6f, 5 }, k[5][4] = { { 0 } }, u[4];
    shConst(k, u, 1, w, 1440); CHECK(fabsf(u[0]) < 1e-6f && fabsf(u[1] + SH_UP*1.6f/sqrtf(.36f + 2.56f)) < 1e-5f && k[3][0] == SH_S && k[3][1] == SH_L);
    shConst(k, u, 0, 0, 1440); CHECK(!u[0] && !u[1] && !u[2] && !u[3] && k[3][0] == SH_NS && k[3][1] == SH_NL); return 0;
}
