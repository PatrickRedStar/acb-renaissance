#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { printf("failed %d: %s\n", __LINE__, #x); exit(1); } } while (0)
typedef unsigned DWORD;
static int frameNo, logs; static const char *mode;
static void Log(const char *f, ...) { (void)f; logs++; }
static DWORD GetEnvironmentVariableA(const char *n, char *o, DWORD z) { CHECK(!strcmp(n, "ACB_GRADE")); if (!strcmp(mode, "unset") || strlen(mode) >= z) return 0; strcpy(o, mode); return (DWORD)strlen(o); }
#include "grade_state.h"
static float skS(float a, float b, float x) { x = (x - a)/(b - a); if (x < 0) x = 0; if (x > 1) x = 1; return x*x*(3 - 2*x); }
static int indoors;
static float settle(int seen, float hour) { skF[0] = seen; if (!indoors) smF = frameNo; skTod[0] = hour/24; float a = gdForce(); for (int i = 0; i < 900; i++) { frameNo++; if (!indoors) smF = frameNo; float b = gdForce(); CHECK(b - a < .009f && a - b < .009f && b >= 0 && b <= GD_K); CHECK(gdForce() == b); a = b; } return a; }
static float dusk(float hour) { skF[0] = 9; skTod[0] = hour/24; for (int i = 0; i < 900; i++) { frameNo++; if (!indoors) smF = frameNo; float b = gdNight(); CHECK(b >= 0 && b <= GD_NIGHT); } return gdNight(); }
int main(int argc, char **argv) {
    CHECK(argc == 2); mode = argv[1]; int on = strcmp(mode, "0") != 0;
    CHECK(settle(-99, 12) == 0);
    float noon = settle(0, 12); CHECK(on ? noon > .99f*GD_K : noon == 0);
    CHECK(on ? settle(9, 19) > .99f*GD_K : 1);
    CHECK(settle(9, 21) == 0 && settle(9, 0) == 0 && settle(9, 5) == 0);
    CHECK(dusk(12) == 0 && dusk(19) == 0 && (on ? dusk(23) > .99f*GD_NIGHT && dusk(3) > .99f*GD_NIGHT : dusk(23) == 0));
    CHECK(on ? settle(9, 12) > .99f*GD_K : 1); indoors = 1; CHECK(settle(9, 12) == 0 && dusk(23) == 0);
    skTod[0] = 0.f/0.f; CHECK(gdDay(1, 0, skTod[0]) == 0 && gdDay(1, 0, 2) == 0);
    float dark[4] = { 2, .1f, .2f, 1 }, flash[4] = { -3, -.1f, .9f, 4 }, c[4] = { 7, 7, 7, 7 };      /* the dark story version stays, a burning one is held to 1 */
    CHECK(!gdFlash(dark, c) && c[3] == 7); CHECK(gdFlash(flash, c) == on); CHECK(on ? c[0] == -3 && c[1] == -.1f && c[2] == .9f && c[3] == 1 : c[3] == 7); logs -= on;
    CHECK(logs == 1 + 2*on); return 0;
}
