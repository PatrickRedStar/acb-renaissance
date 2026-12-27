/* ---- листва и ветки у самой камеры: в игре лист в полуметре от глаза закрывает пол-экрана мутной кляксой (кадры 27.12 17:09, 17:15). Теперь они растворяются: шейдеру игры добавляем отсев точек по расстоянию до глаза, узор меняется от кадра к кадру, и сглаживание по времени превращает его в плавную прозрачность.
   Подмена стоит на самом последнем вызове (fadeDraw вместо base), поэтому свои кроны, кусты и дальние деревья растворяются тоже, а искать шейдеры по ключу никому не мешает ---- */
#ifndef FDN
#define FDN .65f      /* ближе — ничего, м */
#endif
#ifndef FDF
#define FDF 1.65f     /* дальше — как было */
#endif
#ifndef FHR
#define FHR .75f      /* между камерой и героем листва прозрачна: радиус просвета у героя, м */
#endif
#ifndef FHK
#define FHK .22f      /* сколько листвы там остаётся */
#endif
#define FHZ .8f       /* ближе этого к герою ветки целы, м */
#ifndef FADETEST
static DIP base0; static int fdOn;
#endif
#if defined(FADETEST) || defined(NOCLOTH)
static float hrP[3]; static int hrF = -99;
#endif
static float fdE[3], fdH[4] = { 0, 0, 0, 1 }, fdC[4] = { 1, 0, 0, 1 }; static int fdLast = -99; static float fdFar = FDF;      /* глаз, кадр последнего растворения; место героя hrP — из cloth.h */
static void fadeCone(int f) {   /* fdH: от героя к глазу и -(путь до веток, что остаются); fdC: край просвета по тангенсу^2, доля */
    float v[3], l = 0; for (int i = 0; i < 3; i++) { v[i] = fdE[i] - hrP[i]; l += v[i]*v[i]; } l = sq(l);
    int valid = f == hrF;
#ifndef FADETEST
    /* Если куст пришёл раньше плаща, используем предыдущий кадр только при плавном движении камеры. */
    if (f - hrF == 1 && cmF == f && taF == f - 1) {
        float d2 = 0, front = 0;
        for (int j = 0; j < 3; j++) {
            const float *row = taM + 4*j;
            float x = (row[0]*fdE[0] + row[1]*fdE[1] + row[2]*fdE[2] + row[3])*(j < 2 ? aoT[j] : 1);
            d2 += x*x; front += cmW[8+j]*taM[8+j];
        }
        valid = d2 < .25f && front > .95f;
    }
    if (cmF != f || !(cmW[8]*v[0] + cmW[9]*v[1] + cmW[10]*v[2] < -.5f*l)) valid = 0;
#endif
    if (!valid || !(l > FHZ + .6f && l < 9)) { fdH[0] = fdH[1] = fdH[2] = 0; fdH[3] = 1; fdC[0] = 1; fdC[1] = 0; fdC[2] = 0; fdC[3] = 1; return; }
    float a = FHR/l*(FHR/l), b = 2*a; for (int i = 0; i < 3; i++) fdH[i] = v[i]/l; fdH[3] = -(l - FHZ - 1.f/3); fdC[0] = 1/(b - a); fdC[1] = -a*fdC[0]; fdC[2] = 1 - FHK; fdC[3] = FHK; }
static struct { IDirect3DPixelShader9 *ps, *sh; int fr; } Fd[64]; static int nfd, fdF = -9;
static IDirect3DPixelShader9 *fadePS(Dev *d, IDirect3DPixelShader9 *ps) {
    static DWORD a[4096], o[4200]; UINT sz = sizeof a, n, m, first = 0, T = 0, vp = 0, i = 1;
    int pos = -1, s0 = 0; IDirect3DPixelShader9 *r = 0;
    if (IDirect3DPixelShader9_GetFunction(ps, a, &sz) || sz > sizeof a || sz < 8 || sz % 4 || a[0] != 0xFFFF0300) return 0;
    n = sz/4;
    for (; i < n && a[i] != 0xFFFF;) {
        DWORD op = a[i] & 0xFFFF;
        if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; }
        UINT l = a[i] >> 24 & 15;
        if (i + l >= n) return 0;
        if (op == 0x1F) {
            if (l != 2 || first) return 0;
            DWORD reg = a[i+2] & 0x70001FFF;
            if (reg == 0x10001000) vp = i+2;
            if (reg == 0x20000800) s0 = 1;
        } else if (op != 0x30 && op != 0x2F) {
            if (op != 0x51 && !first) first = i;
            for (UINT q = 1; q <= l; q++) {
                DWORD type = a[i+q] & 0x70001800, reg = a[i+q] & 0x7FF;
                if (type == 0x20000000 && reg >= 206 && reg <= 211) return 0;
                if (op == 0x51) break;      /* дальше литералы def */
                if (!type && reg >= T) T = reg + 1;
            }
            if (op == 2 && l == 3 && pos < 0 && (a[i+2] & 0x7F001FFF) == 0x2000000C && (a[i+3] & 0x7F001800) == 0x11000000) pos = a[i+3] & 0x7FF;
        }
        i += 1 + l;
    }
    if (i >= n || !first || !s0 || pos < 0 || T > 30 || n + 140 > sizeof o/4) return 0;
    memcpy(o, a, first*4); m = first;
    if (vp) o[vp] |= 0x30000;      /* dp2add нужны обе координаты, даже если игра объявила одну */
    else { o[m++] = 0x0200001F; o[m++] = 0x80000000; o[m++] = 0x90031000; }
    static const float K[2][4] = { { .06711056f, .00583715f, 52.9829189f, 3 }, { .5f, .0675f, 0, 0 } }; for (int k = 0; k < 2; k++) { o[m++] = 0x05000051; o[m++] = 0xA00F0000 | (210 + k); memcpy(o + m, K[k], 16); m += 4; }      /* DEF c210–211. c209.w принадлежит SunSet. */
    #define F2(op, d, a) { o[m++] = 0x02000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = a; }
    #define F3(op, d, a, b) { o[m++] = 0x03000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = a; o[m++] = b; }
    #define F4(op, d, a, b, c) { o[m++] = 0x04000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = a; o[m++] = b; o[m++] = c; }
    #define FR(r, s) (0x80000000 | (DWORD)(s) << 16 | (r))
    #define FC(r, s) (0xA0000000 | (DWORD)(s) << 16 | (r))
    { enum { X = 0, Y = 0x55, Z = 0xAA, W = 0xFF, A = 0xE4, dX = 0x10000, dY = 0x20000, dZ = 0x40000, dW = 0x80000, SAT = 0x100000 }; const DWORD R = T, V = T + 1, NG = 0x01000000;
      F3(2, R | dX | dY | dZ, FC(12, A), 0x91E40000 | pos) F3(8, R | dW, FR(R, A), FR(R, A)) F3(8, V | dX, FR(R, A), FC(207, A)) F2(7, V | dY, FR(R, W)) F2(6, V | dY, FR(V, Y)) F4(4, R | dX, FR(V, Y), FC(206, X), FC(206, Y))      /* глаз - точка; V.x — путь вдоль взгляда на героя; R.x — доля листвы по расстоянию */
      F3(11, V | dX, FR(V, X), FC(211, Z)) /* за спиной конуса нет */
      F3(5, V | dZ, FR(V, X), FR(V, X)) F3(2, V | dY, FR(R, W), FR(V, Z) | NG) F3(11, V | dZ, FR(V, Z), FC(211, Y)) F2(6, V | dZ, FR(V, Z)) F3(5, V | dY, FR(V, Y), FR(V, Z)) F4(4, V | dY | SAT, FR(V, Y), FC(208, X), FC(208, Y))      /* V.y — далеко ли от линии «глаз — герой»: 0 на ней, 1 снаружи */
      F3(2, V | dX, FR(V, X), FC(207, W)) F3(5, V | dX | SAT, FR(V, X), FC(210, W)) F3(11, V | dX, FR(V, X), FR(V, Y)) F4(4, V | dX, FR(V, X), FC(208, Z), FC(208, W)) F3(10, R | dX, FR(R, X), FR(V, X))      /* за героем и сбоку листва цела */
      F3(2, V | dX | dY, 0x90E41000, FC(211, X)) F2(19, V | dZ | dW, FR(V, 0x44)) F3(2, V | dX | dY, FR(V, A), FR(V, 0xEE) | NG) F4(0x5A, R | dY, FR(V, A), FC(210, A), FC(206, Z)) F2(19, R | dY, FR(R, Y)) F3(5, R | dY, FR(R, Y), FC(210, Z)) F3(2, R | dY, FR(R, Y), FR(V, W)) F2(19, R | dY, FR(R, Y))      /* номер точки целиком, а доля V.w разводит 4 подвыборки по порогам ровно на четверть: сетка вчетверо бледнее */
      F3(2, R | 0xF0000, FR(R, X), FR(R, Y) | NG) o[m++] = 0x01000041; o[m++] = 0x800F0000 | R; }
    #undef F2
    #undef F3
    #undef F4
    #undef FR
    #undef FC
    memcpy(o + m, a + first, (n - first)*4); m += n - first; HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); static int lg; if (h || lg++ < 6) Log("листва у камеры: шейдер %x -> %x (%x), точка мира v%d, слов %d", ps, r, h, pos, m); return h ? 0 : r; }
#ifndef FADETEST
static HRESULT WINAPI fadeDraw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    if (!fdOn) return base0(d, t, b, mi, nv, s, n); IDirect3DPixelShader9 *ps = 0, *sh = 0; if (IDirect3DDevice9_GetPixelShader(d, &ps) || !ps) return base0(d, t, b, mi, nv, s, n); int i = 0; while (i < nfd && Fd[i].ps != ps) i++;
    if (i == nfd && fdF != frameNo) { if (nfd == 64) SWEEP(Fd, nfd, ps) if (nfd < 64) { fdF = frameNo; i = nfd++; KEEP(ps); Fd[i].ps = ps; Fd[i].fr = frameNo; Fd[i].sh = fadePS(d, ps); } } if (i < nfd && Fd[i].ps == ps && frameNo - Fd[i].fr > 30) sh = Fd[i].sh;      /* новый ждёт полсекунды: собирается в фоне */
    float old[12], c[12] = { 0 };
    if (sh) {
        if (fdLast != frameNo) fadeCone(frameNo);
        c[0] = 1/(FDF - FDN); c[1] = -FDN/(FDF - FDN); c[2] = (frameNo & 63)*.618034f; c[2] -= (int)c[2];
        memcpy(c + 4, fdH, 16); memcpy(c + 8, fdC, 16);
    }
    HRESULT r;
    if (!sh || IDirect3DDevice9_GetPixelShaderConstantF(d, 206, old, 3) || IDirect3DDevice9_SetPixelShaderConstantF(d, 206, c, 3))
        r = base0(d, t, b, mi, nv, s, n);
    else {
        HRESULT set = IDirect3DDevice9_SetPixelShader(d, sh);
        if (!set) { r = base0(d, t, b, mi, nv, s, n); if (!r) fdLast = frameNo; }
        HRESULT restore = IDirect3DDevice9_SetPixelShader(d, ps);
        HRESULT rc = IDirect3DDevice9_SetPixelShaderConstantF(d, 206, old, 3);
        if (set) r = restore ? restore : rc ? rc : base0(d, t, b, mi, nv, s, n);
        else if (!r) r = restore ? restore : rc;
    }
    IDirect3DPixelShader9_Release(ps); return r; }
#if !defined VEGDBG && !defined PLDUMP
#include "leaf_keys.h"
#endif
static BYTE fdk[4096]; static void fadeInit(void) { static const DWORD B[] = { 0x3d955f02, 0x4f2f56d7, 0x54785d11 }; for (UINT i = 0; i < sizeof LEAF/4; i++) fdk[LEAF[i] & 4095] = 1; for (int i = 0; i < 3; i++) fdk[B[i] & 4095] = 1; }
static int fadeKey(DWORD k) { if (!k || !fdk[k & 4095]) return 0; for (UINT i = 0; i < sizeof LEAF/4; i++) if (LEAF[i] == k) return 1; return k == 0x3d955f02 || k == 0x4f2f56d7 || k == 0x54785d11; }      /* листва и кора */
static int fadeNear(Dev *d) {   /* только основной проход и только рядом: у дерева место в стволе, крона до 12 м */
    IDirect3DSurface9 *rt = 0; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) IDirect3DSurface9_Release(rt); if (!rt || rt != aoRT || aoF != frameNo) return 0; float W[12], e[4]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3) || IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1)) return 0; float x = W[3] - e[0], y = W[7] - e[1], z = W[11] - e[2]; memcpy(fdE, e, 12); return x*x + y*y + z*z < 15*15; }
#endif
