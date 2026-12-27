/* ---- рельеф стен: та же идея, что у мостовой, но карта высоты у каждой кладки своя (ai_textures/walls_h.py), а у двухслойных стен высоты смешиваются тем же весом, что и картинки.
   Глубина карты задана в долях ширины текстуры, поэтому размер стены знать не нужно. c220: сдвиг за шаг u, v; 1/шагов; 0. c221: наименьший косинус, затухание, .5, 1. c222: масштаб второго слоя, глубины слоёв. c223: начало луча в шагах, сила щелей (минус — от среднего вокруг), мипы ---- */
#include "wall_keys.h"
#ifndef WDMAX
#define WDMAX .07f   /* предел глубины в долях ширины текстуры */
#endif
#ifndef WGAIN
#define WGAIN 1.8f    /* глубже, чем насчитано из родного рельефа */
#endif
#ifndef WFADE
#define WFADE 22.f    /* полная глубина до ~7 м, к 22 м пропадает */
#endif
#define WSV -1.f      /* бинормаль у игры смотрит против v: так сходится знак зелёного в картах рельефа (298 из 315) */
#define WMIP -1.2f
#ifndef WCAV
#define WCAV 1.f      /* тень в щелях */
#endif
#ifndef WUP
#define WUP .35f     /* доля осветления выступов: при полной (+37 %) белая скала и стена на солнце выгорали */
#endif
#ifndef WLOC
#define WLOC 6.f      /* у карт из родного рельефа (WK.c & 1) щель темнее того, что вокруг: среднее из мипа 16x16, знак c223.y. От общей высоты темнело целиком всякое широкое место чуть ниже соседних — пятна на колоннах и дверях. Кладке и мостовой это съедало объём, у них счёт от общей высоты */
#endif
#ifndef WLFT
#define WLFT .38f     /* свет, отражённый в глубине: щель, тень от солнца и свет неба перемножались, и на дне оставалось 14 % — белый камень в чёрных дырах */
#endif
#ifndef WSTEP
#define WSTEP 18
#endif
#define WBIS 4
#ifndef WSUN
#define WSUN 10       /* проб тени: от точки к солнцу, пока луч не выйдет из рельефа. 0 — без теней в щелях */
#endif
#ifndef WGRT
#define WGRT .85f     /* зерно камня вплотную (gfx_hd/grit.tex): картинка стены кончается на миллиметре, дальше была каша */
#endif
#ifndef WGRS
#define WGRS 7.f      /* повторов зерна на повтор картинки */
#endif
#ifndef WSHK
#define WSHK .5f     /* сила этой тени */
#endif
#ifndef WSKY
#define WSKY .40f     /* свет неба сверху по карте высот: верх выступа светлее, низ темнее. Работает и в тени, где солнца нет и стена была ровной заливкой */
#endif
#ifndef WMED
#define WMED .9f      /* зерно покрупнее для средних дистанций, освещено тем же небом */
#endif
#define WMID .42f     /* глубина ровного места: с неё щели темнеют, а выступы светлеют */
#define NWK (sizeof WK/sizeof *WK)
_Static_assert(sizeof *WK == 8, "WK");
typedef struct { DWORD key; int fr; IDirect3DTexture9 *t; } Wmp; static Wmp Wt_[64]; static int nwt, wtF = -1; static struct { DWORD magic; void *dev; Wmp *t; int *n; } wReg; static BYTE wkf[4096];
typedef struct { IDirect3DPixelShader9 *ps, *sh; int have, fr, lay, sun, pt, sl[3]; } Wsh; static Wsh Ws[512]; static int nws, wsF = -9, wOff;
static float lg2(float v) { union { float f; DWORD u; } q = { v }; return (float)q.u*(1.f/8388608.f) - 126.94f; }   /* с точностью до .06 */
static int wallKey(DWORD k) { if (!k || !wkf[k & 4095]) return -1; int a = 0, b = NWK - 1; while (a <= b) { int m = (a + b)/2; if (WK[m].k == k) return m; if (WK[m].k < k) a = m + 1; else b = m - 1; } return -1; }
static IDirect3DTexture9 *wallMap(Dev *d, DWORD k) {   /* не больше одной карты за кадр, в памяти 64 последних */
    Wmp *o = Wt_; for (int i = 0; i < nwt; i++) { if (Wt_[i].key == k) { Wt_[i].fr = frameNo; return Wt_[i].t; } if (Wt_[i].fr < o->fr) o = &Wt_[i]; } if (wtF == frameNo) return 0; if (nwt < 64) o = &Wt_[nwt++]; else if (frameNo - o->fr < 60) return 0; else if (o->t) IDirect3DTexture9_Release(o->t);
    wtF = frameNo; char q[] = "gfx_hd\\w_00000000.tex"; for (int i = 0; i < 8; i++) q[9+i] = "0123456789abcdef"[k >> (28 - 4*i) & 15]; o->key = k; o->fr = frameNo; o->t = load(d, q); return o->t; }
static float skyK(float a) { a /= .02f; return a > 1.4f ? (a > 3.5f ? .56f : 1.29f - .208f*a) : a >= 1 ? 1 : a < .1f ? .4f : .33f + .67f*a; }      /* мелкому рельефу — слабее, но не до нуля: штукатурка иначе плоская. Глубокому тоже слабее: у него уже есть сдвиг и тень в щелях, иначе швы чёрные */
static int wallSlots(DWORD used, int *sl) { static const BYTE F[] = { 14, 15, 7, 6, 5, 4, 10, 9, 8, 11 };      /* 13 занят картой мягкости теней */ int n = 0; sl[2] = -1; for (UINT i = 0; i < sizeof F && n < 3; i++) if (!(used >> F[i] & 1)) sl[n++] = F[i]; return n >= 2;      /* третий — под зерно, если есть */ }
static int wallScan(const DWORD *a, UINT n, UINT *first, UINT *T, int *in, DWORD *mk, int *pos) {   /* что за шейдер: 1 однослойный (рельеф s1), 2 — картинка s0, 4 двухслойный; 0 не подходит */
    int us = -1, r3 = -1, r3s = 4, two = 0; DWORD m = 0, m3 = 0; *first = *T = 0; *pos = -1; for (int i = 0; i < 16; i++) in[i] = -1, mk[i] = 0;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (i + l >= n || (op == 0x1F && l != 2) || ((op == 2 || op == 5) && l < 3)) return 0;
        if (op == 0x41 && (m || m3)) return 0;      /* отсечение после чтения материала может зависеть от альфы. Ранний TEXKILL по вершине остаётся */
        if (op != 0x1F && op != 0x30 && op != 0x2F) for (UINT q = 1; q <= l; q++) {
            DWORD v = a[i+q], reg = v & 2047;
            if ((v & 0x70001800) == 0x20000000 && reg >= 212 && reg <= 223) return 0;
            if (op == 0x51) break;      /* за номером DEF идут числа */
        }
        if (op == 0x1F) { DWORD u = a[i+1], v = a[i+2]; if ((v & 0x70001800) == 0x10000000 && (u & 31) == 5) { in[u >> 16 & 15] = v & 0x7FF; mk[u >> 16 & 15] = v >> 16 & 15; } if ((v & 0x70001800) == 0x20000800) mk[15] |= 1u << (v & 15); }      /* mk[15] — занятые слоты картинок */
        else if (op != 0x51 && op != 0x30 && op != 0x2F) { if (!*first) *first = i; for (UINT q = 1; q <= l; q++) if (!(a[i+q] & 0x70001800) && (a[i+q] & 0x7FF) >= *T) *T = (a[i+q] & 0x7FF) + 1;
            if (op == 2 && *pos < 0 && (a[i+2] & 0x7F0018FF) == 0x2000000C && (a[i+3] & 0x7F001800) == 0x11000000) *pos = a[i+3] & 0x7FF;
            if (op == 5 && in[0] >= 0 && (a[i+2] & 0x700018FF) == 0x20000080 && (a[i+3] & 0x7F001FFF) == (0x10000000 | (DWORD)in[0])) r3 = a[i+1] & 0x7FF, r3s = (a[i+1] >> 16 & 3) == 3 ? 4 : (a[i+1] >> 16 & 15) == 9 ? 12 : (a[i+1] >> 16 & 15) == 6 ? 9 : 14;      /* координаты второго слоя лежат в xy или в zw */
            if (op == 0x42 && l == 3) { UINT s = a[i+3] & 0x7FF, sw = a[i+2] >> 16 & 15; if (s < 4) { if (sw == 4 && (a[i+2] & 0x7F001FFF) == (0x10000000 | (DWORD)in[0])) m |= 1u << s; else if (r3 >= 0 && sw == (UINT)r3s && (a[i+2] & 0x7F001FFF) == (DWORD)r3) m3 |= 1u << s; } } }
        i += 1 + l; }
    for (int i = 0; i < 12; i++) if (*pos >= 0 && in[i] == *pos) us = i; if (!*first || in[0] < 0 || us < 1 || in[us+1] < 0 || in[us+2] < 0 || in[us+3] < 0 || *T + 7 > 32) return 0; int sl[3]; if (!wallSlots(mk[15], sl)) return 0;
    two = us == 2 && mk[1] == 1 && (m & 4) && (m3 & 8); return two ? 4 : (m & 2) ? 1 : (m & 1) ? 2 : 0;
}
static IDirect3DPixelShader9 *wallPS(Dev *d, IDirect3DPixelShader9 *ps, int have, int lay, int sun) {   /* have: 1 — высота первого слоя (s13), 2 — второго (s12) */
    static DWORD a[8192], o[12288]; UINT sz = sizeof a, n, m, first, T; int in[16], pos, us = -1; DWORD mk[16]; IDirect3DPixelShader9 *r = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0; n = sz/4; if (!wallScan(a, n, &first, &T, in, mk, &pos)) return 0; for (int i = 0; i < 12; i++) if (in[i] == pos) us = i; int sl[3]; wallSlots(mk[15], sl); int gt = WGRT > 0 && sl[2] >= 0;
    DWORD A = T, S = T + 1, B = T + 2, W = T + 3, C = T + 4, E = T + 5, NR = T + 6, cs = 0x20000000 | 219, cg = 0x20000000 | 218, uv = 0x10000000 | in[0], P = 0x10000000 | pos, c0 = 0x20000000 | 220, c1 = c0 + 1, c2 = c0 + 2, c3 = c0 + 3, NEG = 0x01000000, SAT = 0x00100000;
    UINT lf, ls[3]; DWORD lm; int lr = litFind(a, n, first, &lf, ls, &lm); memcpy(o, a, first*4); m = first; if (lr >= 0) m = litDef(o, m); for (int i = 0; i < 2; i++) if (have >> i & 1) { o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F0800 | sl[i]; } if (gt) { o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F0800 | sl[2]; }
    static const float SK[3][4] = { { 1.6f/1024, .3f, .8f, .56f }, { 5.f/1024, 1.8f, .95f, 1.3f }, { 15.f/1024, 3.2f, .55f, .0035f } }; for (int i = 0; i < 3; i++) { o[m++] = 0x05000051; o[m++] = 0xA00F0000 | (214 + i); memcpy(o + m, SK[i], 16); m += 4; } { static const float g3[4] = { .31f, WUP, WLFT, WLOC }; o[m++] = 0x05000051; o[m++] = 0xA00F0000 | 213; memcpy(o + m, g3, 16); m += 4; }      /* w: пределы затенения снизу и сверху, сдвиг по зерну */
    OP3(2, B | mX | mY | mZ, SW(0x2000000C, XYZW), SW(P | NEG, XYZW)) OP3(8, S | mX, SW(B, XYZW), SW(0x10000000 | in[us+1], XYZW)) OP3(8, S | mY, SW(B, XYZW), SW(0x10000000 | in[us+2], XYZW)) OP3(8, S | mZ, SW(B, XYZW), SW(0x10000000 | in[us+3], XYZW))
    OP3(8, B | mW, SW(B, XYZW), SW(B, XYZW)) OP2(7, B | mW, SW(B, WW)) OP3(5, S | mX | mY | mZ, SW(S, XYZW), SW(B, WW)) OP3(11, S | mZ, SW(S, ZZ), SW(c1, XX)) OP2(6, S | mZ, SW(S, ZZ))
    if (gt) OP4(4, NR | mX | SAT, SW(B, WW), SW(cg, YY), SW(cg, ZZ))      /* близость: 1/расстояние */ if (gt) OP4(4, NR | mZ | SAT, SW(B, WW), SW(0x20000000 | 217, ZZ), SW(0x20000000 | 217, WW))
    OP4(4, B | mZ | SAT, SW(B, WW), SW(c1, YY), SW(c1 | NEG, ZZ)) OP3(5, S | mX | mY, SW(S, XYZW), SW(S, ZZ)) OP3(5, S | mX | mY, SW(S, XYZW), SW(c0 | NEG, XYZW)) OP3(5, S | mX | mY, SW(S, XYZW), SW(B, ZZ)) OP2(1, S | mZ | mW, SW(c0, XYZW))
    if (lay == 4 && have == 3) { DWORD c129 = 0x20000000 | 129, c130 = c129 + 1;      /* вес второго слоя — точно как в игре: вершина плюс разница альф */
        OP3(0x42, C | 0xF0000, SW(uv, XYZW), 0xA0E40802) OP3(5, W | mX | mY, SW(uv, XYZW), SW(c2, XYZW)) OP3(0x42, W | 0xF0000, SW(W, XYZW), 0xA0E40803) OP3(2, C | mW, SW(W, WW), SW(C | NEG, WW)) OP4(4, C | mW, SW(C, WW), SW(c1, ZZ), SW(c130, XX)) OP3(5, C | mW, SW(C, WW), SW(c129, XX))
        OP3(2, B | mX, SW(0x10000000 | in[1], XX), SW(c1 | NEG, ZZ)) OP3(2, B | mY, SW(c1, WW), SW(c129, XX)) OP4(4, C | mW, SW(B, XX), SW(B, YY), SW(C, WW)) OP3(2, W | mW | SAT, SW(C, WW), SW(c1, ZZ)) OP3(2, W | mX, SW(c1, WW), SW(W | NEG, WW)) OP3(5, W | mX, SW(W, XX), SW(c2, ZZ)) OP3(5, W | mY, SW(W, WW), SW(c2, WW)) } else { OP2(1, W | mX, SW(c2, ZZ)) OP2(1, W | mY, SW(c2, WW)) }      /* карта есть только у одного слоя (мох на скале, трава на плитах) — она одна на обоих: взвешенная глубина оставляла мох на поверхности, а камень под ним уходил внутрь, и мох висел */
    OP3(2, W | mZ, SW(W, XX), SW(W, YY)) OP3(5, B | mZ, SW(B, ZZ), SW(W, ZZ)) OP2(1, W | mW, SW(B, ZZ)) OP4(4, A | mX | mY, SW(S, XYZW), SW(c3, XX), SW(uv, XYZW)) OP2(1, A | mZ, SW(c0, WW)) /* мип карты по тому, сколько её точек в пикселе: без этого вдали рябит */
    OP2(0x5B, C | mX | mY, SW(uv, XYZW)) OP2(0x5C, C | mZ | mW, SW(uv, 0x44)) OP3(5, C | 0xF0000, SW(C, XYZW), SW(C, XYZW)) OP3(2, C | mX, SW(C, XX), SW(C, YY)) OP3(2, C | mY, SW(C, ZZ), SW(C, WW)) OP3(11, C | mX, SW(C, XX), SW(C, YY)) OP2(15, C | mX, SW(C, XX)) OP4(4, A | mW, SW(C, XX), SW(c1, ZZ), SW(c3, ZZ)) OP4(4, C | mZ | mW, SW(C, XX), SW(c1, ZZ), SW(c3, WW))
    o[m++] = 0x02000029 | 1 << 16; o[m++] = SW(B, ZZ); o[m++] = SW(c0, WW);      /* вдали и на гладком не считаем */
    for (int q = 0; q < WSTEP + WBIS; q++) { if (q >= WSTEP) OP3(5, S | mX | mY | mZ, SW(S, XYZW), SW(c1, ZZ)) OP2(1, B | mW, SW(W, ZZ))
        if (have & 1) { OP3(0x5F, B | mX, SW(A, XYZW), 0xA0E40800 | sl[0]) OP4(4, B | mW, SW(B | NEG, XX), SW(W, XX), SW(B, WW)) } if (have & 2) { OP3(5, C | mX | mY, SW(A, XYZW), SW(c2, XYZW)) OP3(0x5F, B | mX, SW(C, XYZW), 0xA0E40800 | sl[1]) OP4(4, B | mW, SW(B | NEG, XX), SW(W, YY), SW(B, WW)) }
        OP3(2, B | mW, SW(A, ZZ), SW(B | NEG, WW)) OP4(0x58, B | mX | mY | mZ, SW(B, WW), q < WSTEP ? SW(c0, WW) : SW(S | NEG, XYZW), SW(S, XYZW)) OP3(2, A | mX | mY | mZ, SW(A, XYZW), SW(B, XYZW)) }
    if (WSUN && sun) {      /* тень в щелях: из найденной точки (A.xy, глубина A.z) поднимаемся к солнцу c52; если рельеф где-то выше луча — точка в тени. c219: шагов рельефа на шаг луча, 1/шагов, резкость, сила */
        DWORD L = 0x20000000 | 52; OP3(8, S | mX, SW(L, XYZW), SW(0x10000000 | in[us+1], XYZW)) OP3(8, S | mY, SW(L, XYZW), SW(0x10000000 | in[us+2], XYZW)) OP3(8, S | mZ, SW(L, XYZW), SW(0x10000000 | in[us+3], XYZW)) OP3(11, B | mW, SW(S, ZZ), SW(c1, XX)) OP2(6, B | mW, SW(B, WW)) OP3(5, S | mX | mY, SW(S, XYZW), SW(B, WW)) OP3(5, S | mX | mY, SW(S, XYZW), SW(c0, XYZW)) OP3(5, B | mW, SW(A, ZZ), SW(cs, XX)) OP3(5, S | mX | mY, SW(S, XYZW), SW(B, WW)) OP3(5, S | mZ, SW(A, ZZ), SW(cs, YY)) OP2(1, E | 0xF0000, SW(A, XYZW))
        for (int q = 0; q < WSUN; q++) { OP3(2, E | mX | mY, SW(E, XYZW), SW(S, XYZW)) OP3(2, E | mZ, SW(E, ZZ), SW(S | NEG, ZZ)) OP2(1, B | mW, SW(W, ZZ))
            if (have & 1) { OP3(0x5F, B | mX, SW(E, XYZW), 0xA0E40800 | sl[0]) OP4(4, B | mW, SW(B | NEG, XX), SW(W, XX), SW(B, WW)) } if (have & 2) { OP3(5, C | mX | mY, SW(E, XYZW), SW(c2, XYZW)) OP3(0x5F, B | mX, SW(C, XYZW), 0xA0E40800 | sl[1]) OP4(4, B | mW, SW(B | NEG, XX), SW(W, YY), SW(B, WW)) }
            OP3(2, B | mX, SW(E, ZZ), SW(B | NEG, WW)) OP3(11, S | mW, SW(S, WW), SW(B, XX)) }
        OP3(5, S | mW | SAT, SW(S, WW), SW(cs, ZZ)) }
    o[m++] = 0x0000002B;
    { DWORD k = 0x20000000 | 217; OP2(1, S | mX, SW(0x10000000 | in[us+1], ZZ)) OP3(5, S | mY, SW(0x10000000 | in[us+2], ZZ), SW((c1 | (WSV < 0 ? NEG : 0)), WW)) OP2(1, NR | mY, SW(c0, WW)) OP2(1, B | mW, SW(W, ZZ))      /* верх мира на картинке; у пола он нулевой, и пол не трогаем */
      for (int j = 0; j < 2; j++) if (have >> j & 1) { DWORD Q = j ? C : A; if (j) OP3(5, C | mX | mY, SW(A, XYZW), SW(c2, XYZW)) OP2(1, S | mZ, SW(c0, WW))
          OP2(1, E | mX | mY, SW(Q, XYZW)) OP3(11, E | mW, SW(Q, WW), SW(0x20000000 | 213, WW)) OP3(0x5F, B | mX, SW(E, XYZW), 0xA0E40800 | sl[j]) OP4(4, B | mW, SW(B | NEG, XX), j ? SW(W, YY) : SW(W, XX), SW(B, WW))
          for (int q = 0; q < 3; q++) { DWORD g = 0x20000000 | (214 + q); OP3(11, E | mW, SW(Q, WW), SW(g, YY)) for (int h = 0; h < 2; h++) { OP4(4, E | mX | mY, SW(h ? S : S | NEG, XYZW), SW(g, XX), SW(Q, XYZW)) OP3(0x5F, B | mX, SW(E, XYZW), 0xA0E40800 | sl[j]) OP4(4, S | mZ, SW(h ? B | NEG : B, XX), SW(g, ZZ), SW(S, ZZ)) } }
          OP3(5, S | mZ, SW(S, ZZ), j ? SW(W, YY) : SW(W, XX)) OP4(4, NR | mY, SW(S, ZZ), j ? SW(k, YY) : SW(k, XX), SW(NR, YY)) }
      if (gt) for (int h = 0; h < 2; h++) { OP3(5, E | mX | mY, SW(A, XYZW), SW(cg, XX)) OP3(5, E | mX | mY, SW(E, XYZW), SW(0x20000000 | 213, XX)) OP4(4, E | mX | mY, SW(h ? S : S | NEG, XYZW), SW(0x20000000 | 216, WW), SW(E, XYZW)) OP3(0x42, E | 0xF0000, SW(E, XYZW), 0xA0E40800 | sl[2]) OP3(5, E | mX, SW(E, XX), SW(NR, ZZ)) OP3(2, NR | mY, SW(NR, YY), SW(h ? E | NEG : E, XX)) }
      OP3(2, NR | mY, SW(NR, YY), SW(c1, WW)) OP3(11, NR | mY, SW(NR, YY), SW(0x20000000 | 214, WW)) OP3(10, NR | mY, SW(NR, YY), SW(0x20000000 | 215, WW)) }
    OP3(2, W | mX, SW(c1, XX), SW(c0 | NEG, ZZ)) OP4(0x58, W | mX, SW(c3, YY), SW(W, XX), SW(B, WW)) OP3(2, W | mX, SW(W, XX), SW(A | NEG, ZZ)) OP3(5, W | mX, SW(W, XX), SW(W, WW)) OP3(5, W | mX, SW(W, XX), SW(c3 | 0x0B000000, YY)) OP3(11, E | mX, SW(W, XX), SW(c0, WW)) OP3(10, W | mX, SW(W, XX), SW(c0, WW)) OP4(4, W | mX, SW(E, XX), SW(0x20000000 | 213, YY), SW(W, XX)) OP3(2, W | mX, SW(W, XX), SW(c1, WW))      /* щели темнее, выступы чуть светлее */ OP3(5, W | mX, SW(W, XX), SW(NR, YY))
    if (WSUN && sun) { OP3(5, S | mW, SW(S, WW), SW(W, WW)) OP4(4, S | mW, SW(S | NEG, WW), SW(cs, WW), SW(c1, WW)) OP3(5, W | mX, SW(W, XX), SW(S, WW)) }
    if (gt) { OP3(5, E | mX | mY, SW(A, XYZW), SW(cg, XX)) OP3(0x42, E | 0xF0000, SW(E, XYZW), 0xA0E40800 | sl[2]) OP3(2, E | mX, SW(E, XX), SW(c1 | NEG, ZZ)) OP3(5, E | mX, SW(E, XX), SW(NR, XX)) OP4(4, E | mX, SW(E, XX), SW(cg, WW), SW(c1, WW)) OP3(5, W | mX, SW(W, XX), SW(E, XX)) }
    OP3(2, E | mX | SAT, SW(c1, WW), SW(W | NEG, XX)) OP3(5, E | mX, SW(E, XX), SW(E, XX)) OP4(4, W | mX, SW(E, XX), SW(0x20000000 | 213, ZZ), SW(W, XX))      /* .14 -> .42, .5 -> .6, .9 -> .9 */
    if (mk[0] & 12) OP2(1, A | mZ | mW, SW(uv, XYZW))
    for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (lr >= 0 && i == lf) m = litOut(o, m, lr, C, E, lm); o[m++] = a[i]; for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (q > 1 && (w & 0x70001FFF) == uv) w = (w & ~0x70001FFFu) | A; if (q == 1 && lr >= 0 && (i == ls[0] || i == ls[1] || i == ls[2])) w &= ~SAT; o[m++] = w; }
        if (op == 0x42 && l == 3 && (a[i+1] >> 16 & 7) == 7 && !(a[i+1] & 0x70001800)) { UINT s = a[i+3] & 0x7FF; if ((a[i+3] & 0x70001800) == 0x20000800 && (lay == 4 ? s == 2 || s == 3 : s == (lay == 1 ? 1u : 0u))) { DWORD D = a[i+1] & 0x7FF; OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(W, XX)) } } i += 1 + l; }
    o[m++] = 0xFFFF; HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); if (h) r = 0; static int lg; if (h || lg++ < 12) Log("стены: шейдер %x -> %x (%x), слоёв %d, высоты %d, скат %d, слов %d", ps, r, h, lay == 4 ? 2 : 1, have, lr >= 0, m); return r;
}
static Wsh *wallOf(Dev *d, IDirect3DPixelShader9 *ps, int have) {   /* новый шейдер ждёт полсекунды: DXVK собирает его в фоне, и кадр не дёргается */
    for (int i = 0; i < nws; i++) if (Ws[i].ps == ps && Ws[i].have == have) return &Ws[i]; if (frameNo - wsF < 2) return 0; if (nws == 512) SWEEP(Ws, nws, ps) if (nws == 512) return 0; wsF = frameNo; Wsh *w = &Ws[nws++]; w->ps = ps; w->have = have; w->fr = frameNo; w->sh = 0; w->lay = w->sun = w->pt = 0; KEEP(ps);
    static DWORD a[8192]; UINT sz = sizeof a, f, T; int in[16], pos; DWORD mk[16]; if (!IDirect3DPixelShader9_GetFunction(ps, a, &sz)) { w->lay = wallScan(a, sz/4, &f, &T, in, mk, &pos); if (w->lay) wallSlots(mk[15], w->sl); w->pt = lampMask(a, sz/4); for (UINT i = 1; i < sz/4 && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } if (op == 8 && i+3 < sz/4 && (a[i+3] & 0x700018FF) == 0x20000034) w->sun = 1; i += 1 + (a[i] >> 24 & 15); } } if (have && w->lay) w->sh = wallPS(d, ps, have, w->lay, w->sun); return w;
}
#ifdef AOAB
static void wallAB(void) { static int of; if (frameNo - of < 12) return; of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "wall_off"); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); wOff = f != INVALID_HANDLE_VALUE; if (wOff) CloseHandle(f); }
#endif
static void cam(Dev *d);
/* Одна и та же текстура бывает у разных сеток. Проверяем байткод VS столбов и кустиков. */
static int matchVS(Dev *d, UINT bytes, DWORD key) {
    IDirect3DVertexShader9 *vs = 0; static BYTE code[2212]; UINT size = sizeof code;
    if (IDirect3DDevice9_GetVertexShader(d, &vs) || !vs) return 0;
    HRESULT h = IDirect3DVertexShader9_GetFunction(vs, code, &size);
    IDirect3DVertexShader9_Release(vs);
    if (h || size != bytes) return 0;
    DWORD hash = 2166136261u;
    for (UINT i = 0; i < size; i++) hash = (hash ^ code[i])*16777619u;
    return hash == key;
}
static int wall(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) {   /* key — картинки s0..s3; 1 — нарисовано */
#ifdef AOAB
    wallAB(); if (wSnap) return 0;
#endif
    int k[4], any = 0; for (int i = 0; i < 4; i++) any |= (k[i] = wallKey(key[i])) >= 0; if (!any || wOff || LB(4)) return 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return 0; IDirect3DPixelShader9_Release(ps);
    Wsh *q = wallOf(d, ps, 0); if (q && q->sun && ltF != frameNo) ltSun(d); if (!q || !q->lay) return 0; cam(d);
    if (q->pt && cmF == frameNo && aoF == frameNo) lampNote(d, q->pt);
    int lay = q->lay, i0 = lay == 4 ? 2 : lay == 1 ? 1 : 0, ka = k[i0], kb = lay == 4 ? k[3] : -1; float lx = 1, ly = 1, c__[28], *c_ = c__ + 4, *c = c_ + 8, old[28]; if (kb >= 0) { if (IDirect3DDevice9_GetPixelShaderConstantF(d, 128, c, 1)) return 0; lx = c[0]; ly = c[1]; if (!(lx >= .05f && lx <= 64 && ly >= .05f && ly <= 64)) kb = -1, lx = ly = 1; }
#ifdef AOAB
    { static int of, left; if (frameNo - of > 30) { of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "sun_dump"); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0x04000000, 0); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); left = 6; } }
      if (left > 0 && b >= 0) { left--; float v[64*4], w[16]; IDirect3DDevice9_GetPixelShaderConstantF(d, 0, v, 64); IDirect3DDevice9_GetVertexShaderConstantF(d, 0, w, 4); Log("солнце: ps %x", ps); for (int i = 0; i < 4; i++) Log("солнце vc%d %d %d %d %d", i, (int)(w[4*i]*1e4f), (int)(w[4*i+1]*1e4f), (int)(w[4*i+2]*1e4f), (int)(w[4*i+3]*1e4f)); for (int i = 12; i < 60; i++) if (v[4*i] || v[4*i+1] || v[4*i+2] || v[4*i+3]) Log("солнце c%d %d %d %d %d", i, (int)(v[4*i]*1e3f), (int)(v[4*i+1]*1e3f), (int)(v[4*i+2]*1e3f), (int)(v[4*i+3]*1e3f)); } }
#endif
    if ((ka < 0 && kb < 0) || skinDecl(d)) return 0;      /* утварь на костях персонажа */
    if (ka >= 0 && WK[ka].c & 2) {      /* картинка с прорезями: сдвинутый контур не совпал бы с глубиной и тенью игры */
        DWORD at = 0, bl = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHATESTENABLE, &at); IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl);
        static BYTE said[NWK]; if (!said[ka]) { said[ka] = 1; Log("стены: прорези %08x, отбор %d, смешивание %d", WK[ka].k, at, bl); }
        if (at || bl) return 0;
    }
    IDirect3DTexture9 *ta = ka >= 0 ? wallMap(d, WK[ka].k) : 0, *tb = kb >= 0 ? wallMap(d, WK[kb].k) : 0; int have = (ta ? 1 : 0) | (tb ? 2 : 0); if (!have || !(q = wallOf(d, ps, have)) || !q->sh || frameNo - q->fr < 30) return 0;
    float da = ta ? WK[ka].a*1e-4f*WGAIN : 0, db = tb ? WK[kb].a*1e-4f*WGAIN : 0, m; if (da > WDMAX) da = WDMAX; if (db > WDMAX) db = WDMAX; db /= lx; m = da > db ? da : db; if (m < .0002f) return 0;
    static const float AS[] = { .125f, .25f, .5f, 1, 2, 4 }; float as = ta ? AS[WK[ka].s + 3] : AS[WK[kb].s + 3]*lx/ly;      /* ширина картинки к высоте: у дверей и колонн 1:2 сдвиг по высоте был вдвое глубже */
    /* Второй слой известен ещё до загрузки tb. Начало луча не должно прыгать. */
    c[0] = m/WSTEP; c[1] = WSV*m*as/WSTEP; c[2] = 1.f/WSTEP; c[3] = 0; c[4] = WMID; c[5] = WFADE; c[6] = .5f; c[7] = 1; c[8] = lx; c[9] = ly; c[10] = da/m; c[11] = db/m; c[12] = ta && kb < 0 && WK[ka].c & 1 ? -WMID*WSTEP : 0; c[13] = (((ka >= 0 ? WK[ka].c : 0) | (kb >= 0 ? WK[kb].c : 0)) & 1 ? -WCAV : WCAV)*(m < .012f ? m/.012f : 1); c[14] = 10 + WMIP;      /* карты 1024 */ c[15] = c[14] + lg2(lx > ly ? lx : ly); c_[0] = WGRS; c_[1] = 3.4f; c_[2] = -.45f; c_[3] = WGRT; c_[4] = WSUN ? (float)WSTEP/WSUN : 0; c_[5] = WSUN ? 1.f/WSUN : 0; c_[6] = 7; c_[7] = WSHK; c__[0] = da > 0 ? LV(48, WSKY)*skyK(da)*m/da : 0; c__[1] = db > 0 ? LV(48, WSKY)*skyK(db*lx)*m/db : 0; c__[2] = 11*LV(49, WMED); c__[3] = -.4f*LV(49, WMED);
    static IDirect3DTexture9 *grt; static int gb; if (!grt && !gb) { grt = load(d, "gfx_hd\\\\grit.tex"); gb = !grt; Log("стены: зерно %x", grt); }
    IDirect3DBaseTexture9 *ot[3] = {0}; DWORD sv_[3][6]; if (q->sl[2] >= 0 && grt) have |= 4; else c_[3] = 0; static const D3DSAMPLERSTATETYPE S[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE }; static const DWORD U[] = { 1, 1, 2, 2, 1, 0 };
    float mix_[8]; int col = 0, drawn = 0;
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 217, old, 7)) return 0;
    for (int j = 0; j < 3; j++) if (have >> j & 1) {
        if (IDirect3DDevice9_GetTexture(d, q->sl[j], &ot[j])) goto out;
        for (int i = 0; i < 6; i++) if (IDirect3DDevice9_GetSamplerState(d, q->sl[j], S[i], &sv_[j][i])) goto out;
    }
    busy = 1;
    HRESULT h = IDirect3DDevice9_SetPixelShaderConstantF(d, 217, c__, 7);
    for (int j = 0; !h && j < 3; j++) if (have >> j & 1) {
        h = IDirect3DDevice9_SetTexture(d, q->sl[j], (void *)(j == 2 ? grt : j ? tb : ta));
        for (int i = 0; !h && i < 6; i++) h = IDirect3DDevice9_SetSamplerState(d, q->sl[j], S[i], U[i]);
    }
    if (!h && lay == 4 && (have & 3) == 3 && (n == 48 || n == 24) &&
        key[0] == 0xf56101c5 && key[1] == 0x022b08f8 && key[2] == 0x8cf6cf8c && key[3] == 0x41d2a220 &&
        psHash(ps) == 0x546f0258 && matchVS(d, 1832, 0xeccbb5a1)) {
        static const float D[3] = { -.14f, 0, .10f }; float w[12];
        if (!IDirect3DDevice9_GetVertexShaderConstantF(d, 8, w, 3) &&
            !IDirect3DDevice9_GetPixelShaderConstantF(d, 129, mix_, 2) &&
            ab(w[3]) < 1e5f && ab(w[7]) < 1e5f && mix_[0] > .1f && mix_[0] < 1e4f) {
            DWORD z = (DWORD)(int)(w[3]*4 + 9e4f)*73856093u ^ (DWORD)(int)(w[7]*4 + 9e4f)*19349663u;
            float e[4] = { mix_[4] + D[(z >> 7 ^ z >> 15)%3]/mix_[0], mix_[5], mix_[6], mix_[7] };
            col = !IDirect3DDevice9_SetPixelShaderConstantF(d, 130, e, 1);
        }
    }
    if (!h && !IDirect3DDevice9_SetPixelShader(d, q->sh)) { *r = base(d, t, b, mi, nv, s, n); drawn = 1; }
    h = IDirect3DDevice9_SetPixelShader(d, ps);
    if (col) h |= IDirect3DDevice9_SetPixelShaderConstantF(d, 130, mix_ + 4, 1);
    for (int j = 0; j < 3; j++) if (have >> j & 1) {
        h |= IDirect3DDevice9_SetTexture(d, q->sl[j], ot[j]);
        for (int i = 0; i < 6; i++) h |= IDirect3DDevice9_SetSamplerState(d, q->sl[j], S[i], sv_[j][i]);
    }
    h |= IDirect3DDevice9_SetPixelShaderConstantF(d, 217, old, 7);
    if (h && (!drawn || !*r)) { *r = h; drawn = 1; }
    busy = 0;
out:
    for (int j = 0; j < 3; j++) if (ot[j]) IDirect3DBaseTexture9_Release(ot[j]);
    return drawn;
}
static void wallInit(Dev *d) {   /* карты прежнего модуля отпускаем: иначе каждая горячая замена съедает адреса */
    for (UINT i = 0; i < NWK; i++) wkf[WK[i].k & 4095] = 1; char e[16]; if (GetEnvironmentVariableA("GFX_WT", e, 16) == 8) { DWORD v = 0; for (int i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); typeof(wReg) *q = (void *)v; if (q != &wReg && q->magic == 0x4C4C4157 && q->dev == d) { for (int i = 0; i < *q->n; i++) if (q->t[i].t) IDirect3DTexture9_Release(q->t[i].t); *q->n = 0; } }
    wReg.magic = 0x4C4C4157; wReg.dev = d; wReg.t = Wt_; wReg.n = &nwt; for (int i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)&wReg >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_WT", e);
}
