/* littest.c — скат яркости из lit.h на настоящих шейдерах игры, без Windows и видеокарты: littest ПАПКА_ИСХОДНЫХ ПАПКА_ИТОГА. Собрать: gcc -w -o /tmp/littest gfx/littest.c */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
typedef unsigned DWORD, UINT; typedef int HRESULT; typedef void Dev;
#define WINAPI
#include "lit.h"
int main(int c, char **v) { static DWORD a[65536], o[70000]; DIR *d = opendir(v[1]); struct dirent *e; int all = 0, hit = 0; char p[900]; while ((e = readdir(d))) { if (!strstr(e->d_name, ".ps")) continue; snprintf(p, sizeof p, "%s/%s", v[1], e->d_name); FILE *f = fopen(p, "rb"); UINT n = fread(a, 4, 65536, f); fclose(f); all++;
        UINT first = 0; for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } if (op != 0x1F && op != 0x51) { first = i; break; } i += 1 + (a[i] >> 24 & 15); }
        UINT T = 0; for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (op != 0x51 && op != 0x30) for (UINT q = 1; q <= l; q++) if (!(a[i+q] & 0x70001800) && (a[i+q] & 0x7FF) >= T) T = (a[i+q] & 0x7FF) + 1; i += 1 + l; }
        UINT lf, ls[3]; DWORD lm; int r = first ? litFind(a, n, first, &lf, ls, &lm) : -1; if (r < 0 || T > 30) continue; hit++; memcpy(o, a, first*4); UINT m = litDef(o, first); for (UINT i = first; i < n;) { if (a[i] == 0xFFFF) { o[m++] = a[i]; break; } DWORD op = a[i] & 0xFFFF; UINT l = op == 0xFFFE ? a[i] >> 16 & 0x7FFF : a[i] >> 24 & 15; if (i == lf) m = litOut(o, m, r, T, T + 1, lm); for (UINT q = 0; q <= l; q++) o[m++] = q == 1 && (i == ls[0] || i == ls[1] || i == ls[2]) ? a[i+q] & ~0x00100000u : a[i+q]; i += 1 + l; }
        snprintf(p, sizeof p, "%s/%s", v[2], e->d_name); f = fopen(p, "wb"); fwrite(o, 4, m, f); fclose(f); } printf("шейдеров %d, со скатом %d\n", all, hit); return 0; }
