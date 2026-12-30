/* fadetest.c — отсев листвы у камеры (fade.h) на настоящих шейдерах, без Windows: fadetest вход.ps выход.ps */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static float sq(float x) { return sqrtf(x); }
typedef unsigned DWORD, UINT; typedef int HRESULT, INT, BOOL; typedef void Dev, IDirect3DPixelShader9; typedef unsigned char BYTE;
#define WINAPI
#define FADETEST
static DWORD in[65536]; static UINT inN; static const char *outP; static int frameNo; static void Log(const char *f, ...) {}
static int gf(DWORD *a, UINT *z) { if (inN*4 > *z) return -1; memcpy(a, in, inN*4); *z = inN*4; return 0; } static int cp(const DWORD *o, void **r) { UINT n = 1; while (o[n] != 0xFFFF) n += (o[n] & 0xFFFF) == 0xFFFE ? 1 + (o[n] >> 16 & 0x7FFF) : 1 + (o[n] >> 24 & 15); FILE *f = fopen(outP, "wb"); fwrite(o, 4, n + 1, f); fclose(f); *r = (void *)1; return 0; }
#define IDirect3DPixelShader9_GetFunction(p, a, z) gf(a, z)
#define IDirect3DDevice9_CreatePixelShader(d, o, r) cp(o, (void **)(r))
#include "fade.h"
int main(int c, char **v) { if (c == 8) { for (int i = 0; i < 3; i++) { fdE[i] = atof(v[2+i]); hrP[i] = atof(v[5+i]); } hrF = v[1][0] == '+' ? 0 : -99; fadeCone(0); for (int i = 0; i < 4; i++) printf("%.9g ", fdC[i]); for (int i = 0; i < 4; i++) printf("%.9g ", fdH[i]); printf("%.9g %.9g\n", 1/(FDF - FDN), -FDN/(FDF - FDN)); return 0; }
    FILE *f = fopen(v[1], "rb"); inN = fread(in, 4, 65536, f); fclose(f); outP = v[2]; printf("%s\n", fadePS(0, (void *)1) ? "ок" : "не подходит"); return 0; }
