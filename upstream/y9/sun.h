/* ---- мягкая тень солнца: во все шейдеры игры с картой теней вместо четырёх проб врезается кусок из gfx/ao/sun.hlsl + sunps.py.
   Место врезки: «mad X.xyz, L, Y, c84», L — место точки в осях солнца. Четыре «texldl .., s15» заменяются готовым ответом, остальное в шейдере остаётся как было. ---- */
#include "sun_ps.h"
#define SUN_T(t) (((t) >> 28 & 7) | ((t) >> 8 & 0x18))
#define SUN_K(k) ((DWORD)((k) & 7) << 28 | (DWORD)((k) >> 3) << 11)
typedef struct { IDirect3DPixelShader9 *ps, *sh; int fr; } Sps; static Sps Su[4096]; static int nsu, nsh_, suS, suF = -9, suC = -9; static CRITICAL_SECTION suL; static IDirect3DPixelShader9 *suCur, *suEff;      /* исходный PS и его вариант на время Draw */
static HRESULT (WINAPI *baseSP)(Dev *, IDirect3DPixelShader9 *); static HRESULT (WINAPI *baseCP)(Dev *, const DWORD *, IDirect3DPixelShader9 **);
static UINT sunCut(const DWORD *a, UINT n, DWORD *o, UINT cap) {   /* 0 — шейдер без такой тени */
    UINT at = 0, first = 0, dcl = 0, T = 0, taps = 0, m = 0; int dep = 0, y82 = -1, vp = 0; DWORD L = 0; BYTE cu[256] = {0}, st[32][4] = {{0}}; if (n < 8 || a[0] != 0xFFFF0300) return 0;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (i + l >= n) return 0;
        if (op == 0x1F) { if (l != 2 || first) return 0; if (!dcl) dcl = i; if (SUN_T(a[i+2]) == 10 && (a[i+2] & 15) == 13) return 0;      /* слот карты мягкости занят */ if (SUN_T(a[i+2]) == 17 && (a[i+2] & 0x307FF) == 0x30000) vp = 1; } else if (op == 0x51) cu[a[i+1] & 255] = 1; else if (op != 0x30 && op != 0x2F) { if (!first) first = i;
            for (UINT q = 1; q <= l; q++) { UINT k = SUN_T(a[i+q]), r = a[i+q] & 0x7FF; if (!k && r >= T) T = r + 1; if (k == 2 && r < 256) cu[r] = 1; }
            if (op == 1 && l == 2 && !dep && a[i+2] == (0xA0E40000 | 82)) y82 = a[i+1] & 0x7FF;
            if (op == 4 && l == 4 && !at && !dep && SUN_T(a[i+2]) <= 1 && (a[i+4] & 0xF0001FFF) == (0xA0000000 | 84) && (a[i+3] & 0xF0001FFF) == (0x80000000 | (DWORD)y82) && (a[i+2] & 0x0F3F0000) == 0x00240000 && y82 >= 0) at = i, L = a[i+2];
            if (op == 0x5F && l == 3 && (a[i+3] & 0xF0001FFF) == 0xA000080F) { if (!at) return 0; taps++; } }
        if (op == 0x28 || op == 0x29 || op == 0x26 || op == 0x1B) dep++; if (op == 0x2B || op == 0x27 || op == 0x1D) dep--; i += 1 + l; }
    if (!at || dep || taps != 4 || !vp || T > 31 || cu[205] || cu[209]) return 0; dep = 0;
    for (UINT i = at; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; int flow = op == 0x28 || op == 0x29 || op == 0x2D || op == 0x26 || op == 0x41;      /* какие регистры игры тут уже не нужны: их перезапишут раньше, чем прочтут */
        for (UINT q = flow ? 1 : 2; q <= l; q++) if (!SUN_T(a[i+q])) for (int j = 0; j < 4; j++) { BYTE *s = &st[a[i+q] & 31][op == 0x41 ? j : a[i+q] >> (16 + 2*j) & 3]; if (!*s) *s = 1; }
        if (!flow && l && !SUN_T(a[i+1])) for (int j = 0; j < 4; j++) if (a[i+1] >> (16 + j) & 1) { BYTE *s = &st[a[i+1] & 31][j]; if (!*s) *s = dep || (a[i] >> 28 & 1) ? 1 : 2; }
        if (op == 0x28 || op == 0x29 || op == 0x26 || op == 0x1B) dep++; if (op == 0x2B || op == 0x27 || op == 0x1D) dep--; i += 1 + l; }
    UINT R[SUNT], C[sizeof SunC/16], nr = T; R[SUNR] = nr++; for (UINT i = 0, j = 0; i < SUNT; i++) { if (i == SUNR) continue; while (j < T && (st[j][0] == 1 || st[j][1] == 1 || st[j][2] == 1 || st[j][3] == 1)) j++; R[i] = j < T ? j++ : nr++; } if (nr > 32) return 0;
    for (UINT i = 0, j = 204; i < sizeof SunC/16; i++) { while (j > 131 && cu[j]) j--; if (j <= 131) return 0; C[i] = j--; }
    if (n + sizeof SunB/4 + sizeof SunC/16*6 + 12 > cap) return 0; memcpy(o, a, dcl*4); m = dcl; for (UINT i = 0; i < sizeof SunC/16; i++) { o[m++] = 0x05000051; o[m++] = 0xA00F0000 | C[i]; memcpy(o + m, SunC[i], 16); m += 4; } o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F080D;
    memcpy(o + m, a + dcl, (at - dcl)*4); m += at - dcl;
    for (UINT i = 0; i < sizeof SunB/4;) { UINT l = SunB[i] >> 24 & 15; o[m++] = SunB[i]; for (UINT q = 1; q <= l; q++) { DWORD t = SunB[i+q]; UINT k = SUN_T(t), r = t & 0x7FF; if (!k) t = (t & ~0x7FFu) | R[r]; else if (k == 2 && r >= 1024) t = (t & ~0x7FFu) | C[r - 1024]; else if (k == 1) t = (t & ~0x70001FFFu) | (L & 0x70001FFF); o[m++] = t; } i += 1 + l; }
    for (UINT i = at; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; UINT l = op == 0xFFFE ? a[i] >> 16 & 0x7FFF : a[i] >> 24 & 15; if (op == 0x5F && l == 3 && (a[i+3] & 0xF0001FFF) == 0xA000080F) { o[m++] = 0x02000001; o[m++] = a[i+1]; o[m++] = 0x80000000 | R[SUNR]; } else for (UINT q = 0; q <= l; q++) o[m++] = a[i+q]; i += 1 + l; }
    o[m++] = 0xFFFF; return m;
}
#define SUN_H(ps) (((DWORD)(ps) >> 4)*2654435761u >> 20)
static Sps *sunAt(IDirect3DPixelShader9 *ps) { for (UINT i = SUN_H(ps);; i = (i + 1) & 4095) if (Su[i].ps == ps || !Su[i].ps) return &Su[i]; }
static void sunAdd(Dev *d, Sps *s, IDirect3DPixelShader9 *ps, const DWORD *a, UINT n) {   /* под замком */
    static DWORD o[8192]; UINT m = sunCut(a, n, o, 8192); KEEP(ps); s->ps = ps; s->sh = 0; s->fr = frameNo; nsu++; if (!m) return; HRESULT h = baseCP(d, o, &s->sh); if (h) s->sh = 0; else nsh_++; suC = frameNo; if (h || nsh_ <= 3 || nsh_ % 100 == 0) Log("тень солнца: шейдер %x -> %x (%x), слов %d -> %d, живых %d из %d", ps, s->sh, h, n, m, nsh_, nsu); }
static void sunSweep(void) {   /* по 64 места за кадр: игра удалила шейдер — отпускаем и его, и врезанный, иначе за долгую игру кончаются адреса. Под замком */
    static int fr, at; if (fr == frameNo) return; fr = frameNo; for (int q = 0; q < 64; q++) { UINT i = at = (at + 1) & 4095; Sps *s = &Su[i]; if (!s->ps || s->ps == suCur || s->ps == suEff || (s->sh && s->sh == suEff) || !lone(s->ps)) continue; if (s->sh) { IDirect3DPixelShader9_Release(s->sh); nsh_--; } UNKEEP(s->ps); nsu--;
        for (UINT j = i;;) { j = (j + 1) & 4095; if (!Su[j].ps) break; UINT k = SUN_H(Su[j].ps); if (i <= j ? i < k && k <= j : i < k || k <= j) continue; Su[i] = Su[j]; i = j; } memset(&Su[i], 0, sizeof *Su); at = (at + 4095) & 4095; }      /* соседей по таблице сдвигаем, чтобы поиск их находил. Перенесённую запись проверяем следующей в том же бюджете */
}
static UINT psLen(const DWORD *c) { UINT n = 1; while (n < 8192 && c[n] != 0xFFFF) n += 1 + ((c[n] & 0xFFFF) == 0xFFFE ? c[n] >> 16 & 0x7FFF : c[n] >> 24 & 15); return n < 8192 ? n + 1 : 0; }      /* слов вместе с концом, 0 — не помещается. GetFunction у DXVK длину не возвращает */
static IDirect3DPixelShader9 *sunOf(Dev *d, IDirect3DPixelShader9 *ps) { IDirect3DPixelShader9 *r = ps; EnterCriticalSection(&suL); sunSweep(); Sps *s = sunAt(ps); if (s->ps) { if (s->sh && frameNo - s->fr > 25) r = s->sh; }
    else if (nsu < 3500 && suC != frameNo) { if (suF != frameNo) suF = frameNo, suS = 0; if (suS++ < 6) { static DWORD a[8192]; UINT sz = sizeof a; if (!IDirect3DPixelShader9_GetFunction(ps, a, &sz)) sunAdd(d, s, ps, a, psLen(a)); } } LeaveCriticalSection(&suL); return r; }
static int sunEnabled(void) {
#ifdef AOAB
    { static int of, off; if (frameNo - of > 12) { of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "sun_off"); off = GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; } if (off) return 0; }
#endif
    static int of = -999, off;
    if (frameNo - of > 120) {
        of = frameNo; char p[MAX_PATH + 16]; int i = 0; const char *q = "soft_off";
        while (dir[i]) { p[i] = dir[i]; i++; } while ((p[i++] = *q++)) {}
        int v = GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
        if (v != off) { off = v; Log("тень солнца: %s", v ? "как у игры, есть файл soft_off" : "мягкая"); }
    }
    return !off && !LB(50);
}
/* Вне проверенного Draw на устройстве всегда исходный PS. Даже при J.z=0 врезка
   читала s13 и делила на Q.zw, а при смене камеры могла взять предыдущую карту. */
static IDirect3DPixelShader9 *suPass, *suVariant;
static HRESULT WINAPI SunSet(Dev *d, IDirect3DPixelShader9 *ps) {
    IDirect3DPixelShader9 *sh = ps && sunEnabled() ? sunOf(d, ps) : ps;
    HRESULT h = baseSP(d, suPass ? sh : ps);
    if (!h) { suCur = ps; suEff = sh; }
    return h;
}
static HRESULT psGet(Dev *d, IDirect3DPixelShader9 **p) {
    HRESULT r = d->lpVtbl->GetPixelShader(d, p);
    if (!r && suPass && *p && *p == suEff && suEff != suCur) {
        IDirect3DPixelShader9_AddRef(suCur); IDirect3DPixelShader9_Release(*p); *p = suCur;
    }
    return r;
}
static void sunForget(void) { DROP(suPass); suPass = suVariant = suCur = suEff = 0; }
static void sunClear(Dev *d) {   /* старая DLL остаётся загруженной, её sunSweep больше не вызывается */
    EnterCriticalSection(&suL);
    sunForget();
    for (UINT i = 0; i < 4096; i++) if (Su[i].ps) { DROP(Su[i].sh); UNKEEP(Su[i].ps); }
    memset(Su, 0, sizeof Su); nsu = nsh_ = 0;
    LeaveCriticalSection(&suL);
    if (smR) IDirect3DDevice9_SetTexture(d, 13, 0);
    aoFree(smR);
}
static HRESULT WINAPI SunNew(Dev *d, const DWORD *c, IDirect3DPixelShader9 **s) {   /* шейдеры, созданные игрой при загрузке места и самим модулем, готовим сразу */
    HRESULT h = baseCP(d, c, s); if (h || c[0] != 0xFFFF0300) return h;
    UINT n = psLen(c); if (!n) return h; EnterCriticalSection(&suL); Sps *e = sunAt(*s); if (!e->ps && nsu < 3500) sunAdd(d, e, *s, c, n); LeaveCriticalSection(&suL); return h; }
#include "softmap.h"

/* Гипотеза для сцены 27.12 23:06. Игра проверяет три пары c64.yzw / c65.yzw.
   Нулевой радиус или ручное сравнение сами по себе допустимы. b15 общий с s11. */
static int scFix, scOn; static float scEdge[2][4], scRadius[4];  /* scOn: 1 края, 2 радиус, 4 b15 */
static int sunDepth(Dev *d, UINT slot) {
    IDirect3DBaseTexture9 *t = 0; D3DSURFACE_DESC e;
    if (IDirect3DDevice9_GetTexture(d, slot, &t)) return 0;
    if (!t) return slot == 11;
    int ok = IDirect3DBaseTexture9_GetType(t) == D3DRTYPE_TEXTURE &&
        !IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)t, 0, &e) &&
        (e.Usage & D3DUSAGE_DEPTHSTENCIL) && (e.Format == D3DFMT_D24X8 || e.Format == D3DFMT_D24S8) &&
        (slot == 11 || (e.Width == 16384 && e.Height == 4096));
    DROP(t); return ok;
}
static HRESULT sunBack(Dev *d) {
    static const BOOL no = 0; HRESULT h = 0;
    for (int pass = 0; pass < 2; pass++) {
        h = 0;
        if (scOn & 1) h |= IDirect3DDevice9_SetPixelShaderConstantF(d, 64, scEdge[0], 2);
        if (scOn & 2) h |= IDirect3DDevice9_SetPixelShaderConstantF(d, 77, scRadius, 1);
        if (scOn & 4) h |= IDirect3DDevice9_SetPixelShaderConstantB(d, 15, &no, 1);
        if (!h) break;
    }
    if (h) Log("числа тени: ошибка возврата %x, маска %d", h, scOn);
    scOn = 0; return h;
}
static HRESULT sunConst(Dev *d) {
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 64, scEdge[0], 2)) return 0;
    for (int i = 1; i < 4; i++) if (scEdge[1][i] != 0 || scEdge[0][i] != 0) return 0;
    BOOL b; float c[10][4];     /* c77..86. Не включать отсутствующие каскады или карту без размера. */
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 77, c[0], 10) ||
        IDirect3DDevice9_GetPixelShaderConstantB(d, 15, &b, 1) || (b && c[0][0] != 0) ||
        !(c[9][0] > 0 && c[9][1] > 0) ||
        !sunDepth(d, 15) || (!b && !sunDepth(d, 11))) return 0;
    static const BYTE scale[] = { 82, 83, 80, 78 };
    for (int i = 0; i < 4; i++) {
        float s = ab(c[scale[i] - 77][0]);
        if (!(s > .0001f && s < 10)) return 0;  /* тот же диапазон, что у smConst */
    }
    float edge[2][4] = { { .0022f, .0022f, .0022f, .0022f }, { .9978f, .9978f, .9978f, .9978f } };
    for (int i = 0; i < 2; i++) if (scEdge[i][0] != 0) edge[i][0] = scEdge[i][0];
    static const BOOL yes = 1;
    if (IDirect3DDevice9_SetPixelShaderConstantF(d, 64, edge[0], 2)) return 0;
    scOn = 1;
    if (c[0][0] == 0) {
        memcpy(scRadius, c[0], 16); c[0][0] = 2;
        if (IDirect3DDevice9_SetPixelShaderConstantF(d, 77, c[0], 1)) return sunBack(d);
        scOn |= 2;
    }
    if (!b) {
        if (IDirect3DDevice9_SetPixelShaderConstantB(d, 15, &yes, 1)) return sunBack(d);
        scOn |= 4;
    }
    static int lg = -999; scFix++;
    if (frameNo - lg > 300) {
        lg = frameNo;
        Log("числа тени: кадр %d, пустые края, нулевой радиус %d, b15 был %d, шаг дальней клетки %d мкм, случаев %d",
            frameNo, !!(scOn & 2), b, (int)(1e6f/(4096*ab(c[5][0]))), scFix);
    }
    return 0;
}
static void sunBegin(Dev *d) {
    smRestore = 0;
    if (!suEff || suEff == suCur || !sunEnabled()) return;
    IDirect3DPixelShader9 *ps = 0;
    if (d->lpVtbl->GetPixelShader(d, &ps) || !ps) return;
    /* Apply мог обойти SunSet. До сверки PS нельзя менять даже константы. */
    if (ps != suCur) { DROP(ps); return; }
    smRestore = sunConst(d);
    if (!smRestore && softPre(d) && !baseSP(d, suEff)) { suPass = ps; suVariant = suEff; }
    else DROP(ps);
}
static HRESULT sunEnd(Dev *d) {
    HRESULT c = scOn ? sunBack(d) : 0;
    if (!suPass) return c;
    HRESULT h = baseSP(d, suPass);
    if (!h) { suCur = suPass; suEff = suVariant; }
    else suCur = suEff = 0;
    DROP(suPass); suPass = suVariant = 0;
    return h ? h : c;
}
