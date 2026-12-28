/* Тень от солнца для того, что добавляет мод: предметы у стен, висящее, ставни и ящики у окон. Рисуем их в готовую карту теней игры
   один раз за кадр, перед картой мягкости (softmap.h): к этому месту игра уже закончила карту, а шейдеры её ещё не читали.
   Состояние сохраняет и возвращает smDraw. Геометрию берём у слоёв props и houses, сами её не меняем.
   ACB_SHADOW=0 выключает слой, кадр тогда прежний до бита. */
#ifndef SHADOW_D9_H
#define SHADOW_D9_H
#include "shadow_code.h"
enum { SH_RT = 8, SH_VS, SH_PS, SH_LEAF };      /* места в smR->r: их освобождают сброс устройства и замена модуля */
#define SH_SLOPE 1.5f
#define SH_HIGH_STREET 1.5f
#define SH_HIGH_HUNG 9.f
#define SH_HIGH_HOUSE 25.f
static ShSun shQ; static struct { int init, on, bad, ready, frame, last, props, hung, houses, calls, us, sum, tile[4]; } sh_;
static int shadowOn(void) { if (!sh_.init) { char e[4]; DWORD n = GetEnvironmentVariableA("ACB_SHADOW", e, sizeof e); sh_.init = 1; sh_.on = !(n == 1 && e[0] == '0'); sh_.last = -9999; Log("SHADOW on=%d", sh_.on); } return sh_.on && !sh_.bad; }
/* Пять раз за запуск, один кадр из 600: чего из видимого нет в карте теней игры и с какими состояниями она в неё рисует. Только журнал.
   Проход глубины (R32F, весь экран) и карта теней рисуют одни и те же куски буферов индексов. */
static struct { void *ib; UINT s, n; float away; int cast; } shSeen[1024]; static struct { DWORD q[3]; int n; } shState[6]; static int shSeenN, shStateN, shWatchF = -9999, shShadowN, shLeft = 5;
static void shWatch(Dev *d, UINT s, UINT n) {
    if (!shLeft || frameNo % 600 != 300 || busy || !shadowOn()) return; if (shWatchF != frameNo) { shWatchF = frameNo; shSeenN = shStateN = shShadowN = 0; }
    IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; if (IDirect3DDevice9_GetRenderTarget(d, 0, &rt) || !rt) return; IDirect3DSurface9_GetDesc(rt, &e); DROP(rt); int map = e.Width == 16384 && e.Height == 4096, depth = e.Format == D3DFMT_R32F && e.Width == aoW && e.Height == aoH; if (!map && !depth) return;
    IDirect3DIndexBuffer9 *ib = 0; if (IDirect3DDevice9_GetIndices(d, &ib) || !ib) return; DROP(ib);
    if (depth) { float w[4]; if (n < 60 || shSeenN == 1024 || IDirect3DDevice9_GetVertexShaderConstantF(d, 3, w, 1)) return; shSeen[shSeenN].ib = ib; shSeen[shSeenN].s = s; shSeen[shSeenN].n = n; shSeen[shSeenN].away = w[3]; shSeen[shSeenN++].cast = 0; return; }
    shShadowN++; for (int i = 0; i < shSeenN; i++) if (shSeen[i].ib == ib && s < shSeen[i].s + 3*shSeen[i].n && shSeen[i].s < s + 3*n) shSeen[i].cast = 1;
    DWORD q[3] = {0}; IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &q[0]); IDirect3DDevice9_GetRenderState(d, D3DRS_DEPTHBIAS, &q[1]); IDirect3DDevice9_GetRenderState(d, D3DRS_SLOPESCALEDEPTHBIAS, &q[2]); int i = 0; while (i < shStateN && (shState[i].q[0] != q[0] || shState[i].q[1] != q[1] || shState[i].q[2] != q[2])) i++; if (i == 6) return; if (i == shStateN) { memcpy(shState[i].q, q, 12); shState[i].n = 0; shStateN++; } shState[i].n++; }
static void shWatched(void) {
    if (shWatchF != frameNo || !shShadowN) return; shWatchF = -9999; shLeft--; int miss = 0, tris = 0, all = 0; for (int i = 0; i < shSeenN; i++) { all += shSeen[i].n; if (!shSeen[i].cast) { miss++; tris += shSeen[i].n; } }
    Log("SHADOW game draws=%d seen=%d tris=%d uncast=%d tris=%d", shShadowN, shSeenN, all, miss, tris); for (int i = 0; i < shStateN; i++) Log("SHADOW game cull=%d bias_e9=%d slope_milli=%d draws=%d", shState[i].q[0], (int)(*(float *)&shState[i].q[1]*1e9f), (int)(*(float *)&shState[i].q[2]*1000), shState[i].n);
    for (int k = 0; k < 6; k++) { int b = -1; for (int i = 0; i < shSeenN; i++) if (!shSeen[i].cast && (b < 0 || shSeen[i].away < shSeen[b].away)) b = i; if (b < 0) break; Log("SHADOW game uncast tris=%d away_cm=%d", shSeen[b].n, (int)(shSeen[b].away*100)); shSeen[b].cast = 1; } }
/* Край тени резче. Шейдер (sun.hlsl) считает точку карты равной 1/(4096*масштаб): отсюда радиус четырёх проб 1.3 точки и запас от самозатенения .35*радиус + .5 точки.
   Уменьшаем точку, а запас возвращаем прежний: без этого при нулевом сдвиге глубины у игры освещённая стена темнела. ACB_SHADOW_SHARP=0 оставляет прежний край */
#define SH_KERNEL .6f
static int shFlag(const char *name) { char e[4]; DWORD n = GetEnvironmentVariableA(name, e, sizeof e); int on = shadowOn() && !(n == 1 && e[0] == '0'); Log("%s=%d", name, on); return on; }
/* Одна клетка карты и для резкой, и для мягкой тени (sun_cell.h, причина в apply.py). ACB_SHADOW_CELL=0 возвращает прежний выбор */
static int shCell(void) { static int on = -1; if (on < 0) on = shFlag("ACB_SHADOW_CELL"); return on; }
static void shSharp(DWORD *o, UINT m) {      /* готовый шейдер: ищем постоянные врезки по их четырём числам. Не все на месте — не трогаем */
    static const struct { BYTE at, k; float old, new_; } C[4] = { { 5, 3, 4096, 4096/SH_KERNEL }, { 11, 1, .5f, (.35f*1.3f + .5f)/SH_KERNEL - .35f*1.3f }, { 12, 0, 1.5f, 1.5f/SH_KERNEL }, { 6, 0, 4096, 4096/SH_KERNEL } };      /* последняя вместо первой в sun_cell.h */
    static int on = -1; if (on < 0) on = shFlag("ACB_SHADOW_SHARP"); int cell = shCell(); const DWORD (*T)[4] = cell ? ShC : SunC;
    DWORD *w[4] = {0}; if (!on) return; for (int c = cell; c < 3 + cell; c++) { const DWORD *q = T[C[c].at]; if (q[C[c].k] != *(const DWORD *)&C[c].old) return; for (UINT i = 1; !w[c] && i + 6 <= m; i++) if (o[i] == 0x05000051 && o[i+2] == q[0] && o[i+3] == q[1] && o[i+4] == q[2] && o[i+5] == q[3]) w[c] = o + i + 2 + C[c].k; if (!w[c]) return; }
    for (int c = cell; c < 3 + cell; c++) *w[c] = *(const DWORD *)&C[c].new_; }
static void shNote(const float *l, const float (*c)[4]) { shWatched(); sh_.ready = shadowOn() && shSun(&shQ, l, c); }
static int shMake(Dev *d, UINT w, UINT h) {
    void **r = (void **)smR->r; if (r[SH_LEAF]) return 1;      /* цвет не нужен: формат NULL в DXVK памяти не занимает */
    HRESULT e = IDirect3DDevice9_CreateRenderTarget(d, w, h, (D3DFORMAT)MAKEFOURCC('N','U','L','L'), 0, 0, 0, (void *)&r[SH_RT], 0);
    if (!e) e = IDirect3DDevice9_CreateVertexShader(d, ShVertexCode, (void *)&r[SH_VS]); if (!e) e = IDirect3DDevice9_CreatePixelShader(d, ShSolidCode, (void *)&r[SH_PS]); if (!e) e = IDirect3DDevice9_CreatePixelShader(d, ShLeafCode, (void *)&r[SH_LEAF]);
    if (e) { for (int i = SH_RT; i <= SH_LEAF; i++) { DROP(r[i]); r[i] = 0; } sh_.bad = 1; } Log("SHADOW map %dx%d: %x", w, h, e); return !e; }
/* Один предмет во все нужные клетки. leaf: с этого треугольника листва с прорезями, tex — её карта */
static HRESULT shDraw(Dev *d, int mask, int size, const float *w, int nv, int leaf, int nt, void *tex) {
    HRESULT r = 0; void **o = (void **)smR->r;
    for (int k = 0; k < 4; k++) if (mask >> k & 1) { float m[16]; D3DVIEWPORT9 vp = { (DWORD)(k*size), 0, (DWORD)size, (DWORD)size, 0, 1 }; shRows(&shQ, k, size, w, m); r |= IDirect3DDevice9_SetViewport(d, &vp); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 0, m, 4); sh_.tile[k]++;
        for (int j = 0; !r && j < 2; j++) { int from = j ? leaf : 0, n = j ? nt - leaf : leaf; if (n <= 0) continue; if (j) { r |= IDirect3DDevice9_SetTexture(d, 0, tex); r |= baseSP(d, o[SH_LEAF]); }
            if (!r) { r = base0(d, D3DPT_TRIANGLELIST, 0, 0, nv, 3*from, n); sh_.calls++; } if (j) r |= baseSP(d, o[SH_PS]); } }
    return r; }
static HRESULT shProps(Dev *d, int size) {
    HRESULT r = IDirect3DDevice9_SetVertexDeclaration(d, bd); static const float K[4] = { SH_PROP, 0, 16, 0 }; r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 4, K, 1);
    for (int i = 0; !r && i < PR_ACTIVE; i++) { const PrItem *q = &prItem[i]; if (!q->used) continue; int kind = q->spot.kind, hung = kind >= PR_KINDS;
        float g = (PR_FAR - q->dist)*(1/6.f); if (g > q->fade) g = q->fade; if (g <= 0) continue; g = g*g*(3 - 2*g);      /* то же место, что в prDraw */
        float p[3] = { q->spot.p[0], q->spot.p[1], q->spot.p[2] }, mid, R = shBall(kind, &mid); if (hung) { float in = (1 - g)*(prHung[kind - PR_KINDS].o + .05f); p[0] -= q->slot.n[0]*in; p[1] -= q->slot.n[1]*in; } else p[2] -= (1 - g)*(2*mid + .08f);
        const PrGpu *m = kind < PR_DRAPE ? &pr.g[kind][!q->close] : &q->own; if (!m->v || !m->i) continue;
        float at[3] = { p[0], p[1], p[2] + mid }, w[12] = { q->spot.c, -q->spot.s, 0, p[0], q->spot.s, q->spot.c, 0, p[1], 0, 0, 1, p[2] }; int mask = shTiles(&shQ, at, R, hung ? SH_HIGH_HUNG : SH_HIGH_STREET); if (!mask) continue;
        r |= IDirect3DDevice9_SetStreamSource(d, 0, m->v, 0, sizeof(V)); r |= IDirect3DDevice9_SetIndices(d, m->i); if (!r) r = shDraw(d, mask, size, w, m->nv, kind >= PR_IVY ? m->solid : m->nt, m->nt, kind >= PR_IVY ? (void *)pr.t[prMat[kind][3]] : 0); if (hung) sh_.hung++; else sh_.props++; }
    return r; }
static HRESULT shHouses(Dev *d, int size) {
    HRESULT r = IDirect3DDevice9_SetVertexDeclaration(d, hw.decl); static const float K[4] = { 0, HW_UNIT, 16, 0 }; r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 4, K, 1); r |= IDirect3DDevice9_SetIndices(d, hw.ib);
    for (int i = 0; !r && i < HW_SLOTS; i++) { const HwSlot *s = &hw.slot[i]; if (s->state != 2 || !s->n || !s->quads || !s->mesh || frameNo - s->seen > 120) continue;
        float at[3] = {0}, R = 0; for (unsigned j = 0; j < s->n; j++) for (int k = 0; k < 3; k++) at[k] += (s->id.world[4*k+3] + hwDot(s->id.world + 4*k, s->w[j].o)/s->scale)/s->n;
        for (unsigned j = 0; j < s->n; j++) { float e = 0; for (int k = 0; k < 3; k++) { float x = s->id.world[4*k+3] + hwDot(s->id.world + 4*k, s->w[j].o)/s->scale - at[k]; e += x*x; } e = sq(e) + s->w[j].w + s->w[j].h; if (e > R) R = e; }
        int mask = shTiles(&shQ, at, R, SH_HIGH_HOUSE); if (!mask) continue; r |= IDirect3DDevice9_SetStreamSource(d, 0, s->mesh, 0, sizeof(HwVertex)); int n = 2*(int)(s->quads + s->plants); if (!r) r = shDraw(d, mask, size, s->id.world, 2*n, n, n, 0); sh_.houses++; }
    return r; }
/* Зовётся из smDraw: состояние сохранено, цели 1..3 сняты. Отказ не страшен: тени останутся как у игры */
static void shCast(Dev *d, void *map) {
    IDirect3DSurface9 *ds = 0; D3DSURFACE_DESC e; if (!sh_.ready || sh_.bad) return; sh_.ready = 0;
    if ((!prOn() || !pr.count || pr.tex < PR_TEX) && (!hw.on || hw.error || !hw.meshes)) return;
    if (IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)map, 0, &ds) || !ds) return; if (IDirect3DSurface9_GetDesc(ds, &e) || !(e.Usage & D3DUSAGE_DEPTHSTENCIL) || !shMake(d, e.Width, e.Height)) { DROP(ds); return; }
    unsigned long long t0 = tsc(); void **o = (void **)smR->r; float slope = SH_SLOPE, no = 0, K[4] = { 90/255.f, 0, 0, 0 };
    static const DWORD Q[][2] = { { D3DRS_ZENABLE, 1 }, { D3DRS_ZWRITEENABLE, 1 }, { D3DRS_ZFUNC, D3DCMP_LESSEQUAL }, { D3DRS_COLORWRITEENABLE, 0 } };
    HRESULT r = IDirect3DDevice9_SetTexture(d, 15, 0); r |= IDirect3DDevice9_SetRenderTarget(d, 0, o[SH_RT]); r |= IDirect3DDevice9_SetDepthStencilSurface(d, ds); for (UINT i = 0; i < sizeof Q/8; i++) r |= IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]);
    r |= IDirect3DDevice9_SetRenderState(d, D3DRS_SLOPESCALEDEPTHBIAS, *(DWORD *)&slope); r |= IDirect3DDevice9_SetRenderState(d, D3DRS_DEPTHBIAS, *(DWORD *)&no); r |= IDirect3DDevice9_SetStreamSourceFreq(d, 0, 1);
    for (int i = 1; i < 8; i++) r |= IDirect3DDevice9_SetSamplerState(d, 0, i, i < 4 ? D3DTADDRESS_WRAP : i == 4 ? 0 : D3DTEXF_LINEAR); r |= IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MIPMAPLODBIAS, 0);
    r |= IDirect3DDevice9_SetVertexShader(d, o[SH_VS]); r |= baseSP(d, o[SH_PS]); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 0, K, 1);
    if (!r && prOn() && pr.count && pr.tex == PR_TEX) r = shProps(d, (int)e.Height); if (!r && hw.on && !hw.error && hw.meshes) r = shHouses(d, (int)e.Height);
    /* дальше smDraw рисует карту мягкости: глубина и запись цвета как у неё */
    HRESULT q = IDirect3DDevice9_SetTexture(d, 0, 0); q |= IDirect3DDevice9_SetDepthStencilSurface(d, 0); q |= IDirect3DDevice9_SetRenderState(d, D3DRS_ZENABLE, 0); q |= IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, 0); q |= IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 15);
    DROP(ds); if (r || q) { sh_.bad = 1; Log("SHADOW off: draw %x restore %x", r, q); } { int u = prUs(t0); sh_.sum += u; if (u > sh_.us) sh_.us = u; } sh_.frame++;
    if (frameNo - sh_.last >= 600) { sh_.last = frameNo; int n = sh_.frame; Log("SHADOW frame=%d frames=%d props=%d hung=%d houses=%d calls=%d tiles=%d %d %d %d us=%d max=%d cell_cm=%d %d %d %d", frameNo, n, sh_.props/n, sh_.hung/n, sh_.houses/n, sh_.calls/n, sh_.tile[0]/n, sh_.tile[1]/n, sh_.tile[2]/n, sh_.tile[3]/n, sh_.sum/n, sh_.us, (int)(100/ab(shQ.s[0][0])), (int)(100/ab(shQ.s[1][0])), (int)(100/ab(shQ.s[2][0])), (int)(100/ab(shQ.s[3][0])));
        sh_.frame = sh_.props = sh_.hung = sh_.houses = sh_.calls = sh_.us = sh_.sum = 0; memset(sh_.tile, 0, sizeof sh_.tile); }
}
#endif
