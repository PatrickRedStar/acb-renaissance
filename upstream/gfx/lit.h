/* ---- яркое солнце. Игра складывает «материал x солнце + тень» и срезает всё выше белого (mad_sat, add_sat перед туманом), а солнце у неё днём 1,61: светлая стена выбелена до потери фактуры (игрок, 27.12 17:34).
   1. Солнце (c52 направление, c53 цвет) слабее для всех материалов сразу: излишек над 1 берётся с долей SUNK. 2. В моих шейдерах камня вместо среза плавный скат: выше LITA яркость растёт всё медленнее, и камень остаётся камнем. Прежний скат (exp, с .60) к 1,5 уже давал .96, и цветовая таблица игры делала из этого белый (кадры Codex 27.12) ---- */
#ifndef SUNK
#define SUNK .5f
#endif
#ifndef LITA
#define LITA .50f
#endif
static HRESULT (WINAPI *baseSC)(Dev *, UINT, const float *, UINT);
/* Один вызов с исходным диапазоном, без промежуточного яркого солнца.
   Большая копия на стеке нужна только при совпадении. */
static __attribute__((noinline)) HRESULT litSet(Dev *d, UINT s, const float *v, UINT n, float k) {
    float t[224*4]; memcpy(t, v, n*16);
    for (int i = 0; i < 3; i++) t[(53 - s)*4 + i] *= k;
    return baseSC(d, s, t, n);
}
static HRESULT WINAPI PsConst(Dev *d, UINT s, const float *v, UINT n) {
    if (s > 52 || n < 54 - s || n > 224 - s || !v) return baseSC(d, s, v, n);
    const float *q = v + (52 - s)*4;
    float l = q[0]*q[0] + q[1]*q[1] + q[2]*q[2], x = q[4] > q[5] ? q[4] : q[5];
    if (q[6] > x) x = q[6];
    if (!(l > .98f && l < 1.02f && x > 1 && x < 16 && q[4] >= 0 && q[5] >= 0 && q[6] >= 0)) return baseSC(d, s, v, n);
    return litSet(d, s, v, n, (1 + (x - 1)*SUNK)/x);
}
/* где складывается цвет: add ?, -rN.xyz, c16 (туман) вне ветвлений. Цвет не всегда в xyz: бывает .xzw, а в y уже сила тумана, поэтому берём ровно его части: *mk — маска. st — записи этих частей со срезом. Возвращает номер регистра или -1 */
static int litFind(const DWORD *a, UINT n, UINT first, UINT *fog, UINT *st, DWORD *mk) {
    UINT lw[32][4]; int dep = 0; st[0] = st[1] = st[2] = 0; memset(lw, 0, sizeof lw);
    for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (i + l >= n) return -1;
        if (op == 0x28 || op == 0x29 || op == 0x26 || op == 0x1B) dep++; if (op == 0x2B || op == 0x27 || op == 0x1D) dep--;
        if (op == 2 && l == 3) for (int q = 2; q < 4; q++) {
            DWORD c = a[i+q], r = a[i+5-q];
            if ((c & 0x7F001FFF) != 0x20000010 || (r & 0x7F001800) != 0x01000000) continue;
            if (dep || (r & 0x7FF) > 31) return -1;
            UINT R = r & 31, rgb = 0; int k = 0; *mk = 0;
            /* add r1.yzw, -r0, c16.xxyz читает r0.yzw. В r0.x может лежать альфа. */
            for (int j = 0; j < 4; j++) if (a[i+1] >> (16 + j) & 1) {
                int e = r >> (16 + 2*j) & 3; UINT w = lw[R][e], bit = 1u << (c >> (16 + 2*j) & 3);
                if (!w || (rgb & bit) || (*mk >> (16 + e) & 1)) return -1;
                rgb |= bit; *mk |= 0x10000u << e;
                DWORD o = a[w] & 0xFFFF;
                if ((o == 2 || o == 4) && (a[w+1] >> 20 & 1)) {
                    if (k == 3) return -1;
                    st[k++] = w;
                }
            }
            if (!k || rgb != 7) return -1;
            /* Снимаем sat у всей команды, поэтому она не должна писать чужие каналы. */
            for (int j = 0; j < k; j++) if (a[st[j]+1] & 0xF0000 & ~*mk) return -1;
            *fog = i; return (int)R;
        }
        if (op != 0x1F && op != 0x51 && op != 0x28 && op != 0x29 && op != 0x2A && op != 0x2B && op != 0x41 && l && !(a[i+1] & 0x70001800)) for (int e = 0; e < 4; e++) if (a[i+1] >> (16 + e) & 1) lw[a[i+1] & 31][e] = dep ? 0 : i;      /* записано внутри ветви — не трогаем */
        i += 1 + l; }
    return -1; }
static UINT litDef(DWORD *o, UINT m) { static const float c[4] = { LITA, 1 - LITA, .5f, 1e-4f }; o[m++] = 0x05000051; o[m++] = 0xA00F00D4; memcpy(o + m, c, 16); return m + 4; }      /* c212 */
/* f(x) = x до LITA, дальше LITA + (1-LITA)*t/(1+t), t = (x-LITA)/(1-LITA): белого не достигает никогда, фактура остаётся и под фонарём. Половина — по самому яркому каналу (камень не теряет песочный цвет), половина — поканально (рядом с огнём светлеет, а не становится рыжим).
   D — цвет, маска M; C, E — свободные регистры. Поканально f(D) = D - y*y/(y+1-LITA), y = max(D-LITA, 0) */
static UINT litOut(DWORD *o, UINT m, DWORD D, DWORD C, DWORD E, DWORD M) {
    #define L2(op, d, a) { o[m++] = 0x02000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = 0x80000000 | (a); }
    #define L3(op, d, a, b) { o[m++] = 0x03000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = 0x80000000 | (a); o[m++] = 0x80000000 | (b); }
    #define L4(op, d, a, b, c) { o[m++] = 0x04000000 | (op); o[m++] = 0x80000000 | (d); o[m++] = 0x80000000 | (a); o[m++] = 0x80000000 | (b); o[m++] = 0x80000000 | (c); }
    enum { I = 0xE40000, X = 0, Y = 0x550000, Z = 0xAA0000, W = 0xFF0000, NG = 0x01000000, dX = 0x10000, dY = 0x20000, dZ = 0x40000, dW = 0x80000 }; const DWORD ka = 0x200000D4, kb = ka | Y, kh = ka | Z, ke = ka | W; DWORD q[4] = { 0 }; int k = 0; for (int e = 0; e < 4; e++) if (M >> (16 + e) & 1) q[k++] = (DWORD)(e*0x55) << 16;
    L3(11, M | D, I | D, ke) L3(11, dX | E, q[0] | D, q[1] | D) L3(11, dX | E, X | E, q[2] | D)      /* E.x — самый яркий канал */
    L3(2, dY | E, X | E, ka | NG) L3(11, dY | E, Y | E, ke) L3(2, dZ | E, Y | E, kb) L2(6, dZ | E, Z | E) L3(5, dZ | E, Z | E, Y | E) L3(10, dW | E, X | E, ka) L4(4, dZ | E, Z | E, kb, W | E) L2(6, dX | E, X | E) L3(5, dZ | E, Z | E, X | E)      /* E.z = f(E.x)/E.x */
    L3(2, M | C, I | D, ka | NG) L3(11, M | C, I | C, ke) for (int e = 0; e < 3; e++) { DWORD b = q[e]; L3(2, dX | E, b | C, kb) L2(6, dX | E, X | E) L3(5, dX | E, X | E, b | C) L3(5, (dX << (b >> 16 & 3)) | C, b | C, X | E) }
    L4(4, dZ | E, Z | E, kh, kh) L3(5, M | D, I | D, Z | E) L4(4, M | D, I | C | NG, kh, I | D) return m;
    #undef L2
    #undef L3
    #undef L4
}
