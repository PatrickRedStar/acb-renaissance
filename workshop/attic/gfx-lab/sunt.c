/* врезка мягкой тени в шейдеры без игры: sunt ПАПКА шейдеры... -> ПАПКА/<fnv>.ps; тело sunCut берётся из sun.h при сборке (gfx/sunall.sh) */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
typedef uint32_t DWORD; typedef unsigned UINT; typedef unsigned char BYTE;
#define SUN_T(t) (((t) >> 28 & 7) | ((t) >> 8 & 0x18))
#include "sun_ps.h"
#include "sunt_body.h"
int main(int c, char **v) { static DWORD a[16384], o[8192]; int ok = 0, no = 0, old = 0; for (int f = 2; f < c; f++) { FILE *h = fopen(v[f], "rb"); if (!h) continue; UINT n = fread(a, 4, 16384, h), m; fclose(h); if ((m = sunCut(a, n, o, 8192))) { DWORD k = 2166136261u; for (UINT i = 0; i < m*4; i++) k = (k ^ ((BYTE *)o)[i])*16777619u; char p[512]; if (getenv("SAME")) snprintf(p, 512, "%s/%s", v[1], strrchr(v[f], '/') + 1); else snprintf(p, 512, "%s/%08x.ps", v[1], k);      /* SAME — под именем исходного, для сверки */ h = fopen(p, "wb"); fwrite(o, 4, m, h); fclose(h); ok++; } else { int s = 0; for (UINT i = 0; i + 3 < n; i++) if ((a[i] & 0xF000FFFF) == 0x5F && (a[i+3] & 0xF0001FFF) == 0xA000080F) s++; if (s == 4) no++; if (s > 4) { old++; if (getenv("LIST")) printf("%s\n", v[f]); } } } fprintf(stderr, "врезано %d, не вышло %d, уже с врезкой %d\n", ok, no, old); }
