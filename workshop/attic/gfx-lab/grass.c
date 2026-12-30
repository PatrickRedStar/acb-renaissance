/* Объёмная трава: участок земли с травой рисуется ещё NL раз, каждый слой выше, от слоя остаются только травинки такой высоты. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused;
#ifndef NL
#define NL 14
#endif
#ifndef FAR_
#define FAR_ 70.f   /* докуда растёт трава, метры */
#endif
#ifndef HG
#define HG 0.13f      /* метры */
#endif
typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *DIP)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
static DIP base; static DWORD (WINAPI *HdKey)(void *); static void (*Log)(const char *, ...); static struct { DWORD key; IDirect3DTexture9 *t; } M[] = { { 0 }, { 0x63a77228 }, { 0x584b42e4 }, { 0x6b26fbfc }, { 0xf7a68476 } };   /* [0] трава, дальше камни мостовых: карта gfx_hd\h_<ключ>.tex */
#define NM 5
#ifndef SNL
#define SNL 8
#endif
#ifndef SHG
#define SHG 0.045f     /* высота камней, метры */
#endif
#ifndef SFAR
#define SFAR 40.f
#endif
#ifndef CLOUD
#define CLOUD 35       /* сила тени облаков, % от исходной */
#endif
static char dir[MAX_PATH]; static int busy;
static const DWORD G[] = { 0x329d5179, 0xd4ecb66c, 0xeb175ca6, 0xa879af01, 0xaca683d3, 0x723e2b39, 0xc09da60f, 0xad2142e5 };
static struct { IDirect3DPixelShader9 *ps, *sh; int k; } C[64]; static int nc, drawn, skipB;
static DWORD tmp(DWORD t, DWORD m) { return 0x80000000 | m | t; }
static IDirect3DPixelShader9 *patch(Dev *d, IDirect3DPixelShader9 *ps, int k) {
    for (int i = 0; i < nc; i++) if (C[i].ps == ps && C[i].k == k) return C[i].sh;
    static DWORD a[4096], o[4200]; UINT sz = sizeof a; IDirect3DPixelShader9 *r = 0; if (nc == 64) return 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0; UINT n = sz/4, i = 1, m = 1, T = 0; DWORD uv = 0, w = 0; int lay0 = 0, dcl = 0, ok = 0, kill = 0;
    int hasL = 0; for (UINT j = 1; j < n && a[j] != 0xFFFF;) { DWORD t = a[j], op = t & 0xFFFF; if (op == 0xFFFE) { j += 1 + (t >> 16 & 0x7FFF); continue; } UINT l = t >> 24 & 15; if (op != 0x51 && op != 0x1F) for (UINT q = 1; q <= l; q++) if (a[j+q] >> 31 && !(a[j+q] & 0x70001800) && (a[j+q] & 0x7FF) > T) T = a[j+q] & 0x7FF; if (op == 0x12) hasL = 1; j += 1 + l; }
    T++; if (T > 31) { Log("трава: нет свободного регистра"); goto end; }
    o[0] = a[0]; while (i < n && a[i] != 0xFFFF) { DWORD t = a[i], op = t & 0xFFFF; UINT l = op == 0xFFFE ? t >> 16 & 0x7FFF : t >> 24 & 15;
        if (op == 0xFFFE) { i += 1 + l; continue; }
        if (op == 0x1F && !dcl) { dcl = 1; o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F080D; }                          /* dcl_2d s13 */
        if (op == 0x12 && uv && !kill) { kill = 1; w = a[i+2];                                                                            /* перед lrp: высота * вес слоя - порог */
            if (lay0) { o[m++] = 0x03000002; o[m++] = tmp(T, 0x000F0000 & 0x00010000); o[m++] = 0xA0550000 | 220; o[m++] = (w & ~0x0F000000) | 0x01000000; w = tmp(T, 0); }   /* x = 1 - вес */
            o[m++] = 0x04000004; o[m++] = tmp(T, 0x000F0000); o[m++] = tmp(T, 0x00FF0000); o[m++] = w; o[m++] = 0xA1000000 | 220;           /* mad = a*вес - c220.x */
            o[m++] = 0x01000041; o[m++] = tmp(T, 0x000F0000); ok = 1; }
        for (UINT q = 0; q <= l; q++) o[m++] = a[i+q];
        if (op == 0x42 && (a[i+3] & 0x7FF) == (DWORD)k && !uv) { uv = a[i+2]; lay0 = k == 2; o[m++] = 0x03000042; o[m++] = tmp(T, 0x000F0000); o[m++] = uv; o[m++] = 0xA0E4080D;
            if (!hasL) { o[m++] = 0x03000002; o[m++] = tmp(T, 0x000F0000); o[m++] = tmp(T, 0x00FF0000); o[m++] = 0xA1000000 | 220; o[m++] = 0x01000041; o[m++] = tmp(T, 0x000F0000); ok = 1; } }
        i += 1 + l; }
    o[m++] = 0xFFFF; if (ok) { HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); Log("трава: шейдер %x слой s%d lrp %d -> %x (%x)", ps, k, hasL, r, h); } else Log("трава: в шейдере %x слой s%d не найден", ps, k);
end: C[nc].ps = ps; C[nc].k = k; C[nc++].sh = r; return r;
}
static float sinf_(float x) { float r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
static void soft(Dev *d) {   /* тень облаков: осветляем саму текстуру (DXT1), иначе день и ночь скачут каждые несколько секунд */
    static BYTE mark[64]; IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 14, &x); if (!x) return; IDirect3DTexture9 *t = (void *)x; D3DSURFACE_DESC q; D3DLOCKED_RECT r;
    if (IDirect3DBaseTexture9_GetType(x) != D3DRTYPE_TEXTURE || IDirect3DTexture9_GetLevelDesc(t, 0, &q) || q.Format != D3DFMT_DXT1 || q.Width != 256 || q.Height != 256 || q.Pool != D3DPOOL_MANAGED) goto end;
    if (IDirect3DTexture9_LockRect(t, 0, &r, 0, D3DLOCK_READONLY)) goto end; int same = 1; for (int i = 0; i < 64; i++) if (((BYTE *)r.pBits)[i] != mark[i]) same = 0; IDirect3DTexture9_UnlockRect(t, 0); if (same) goto end;
    for (UINT l = 0; l < IDirect3DTexture9_GetLevelCount(t); l++) { UINT s = (max(256u >> l, 1u) + 3)/4; if (IDirect3DTexture9_LockRect(t, l, &r, 0, 0)) break;
        for (UINT y = 0; y < s; y++) for (UINT i = 0; i < s; i++) { WORD *c = (WORD *)((BYTE *)r.pBits + y*r.Pitch + 8*i); int four = c[0] > c[1];
            for (int j = 0; j < 2; j++) { int R = c[j] >> 11, G_ = c[j] >> 5 & 63, B = c[j] & 31; R = 31 - (31 - R)*CLOUD/100; G_ = 63 - (63 - G_)*CLOUD/100; B = 31 - (31 - B)*CLOUD/100; c[j] = R << 11 | G_ << 5 | B; }
            if (four && c[0] <= c[1]) { c[1] = c[0]; *(DWORD *)(c + 2) = 0; } }      /* цвета слились: режим блока сменился бы, и вылезли бы чёрные точки */
        if (!l) memcpy(mark, r.pBits, 64); IDirect3DTexture9_UnlockRect(t, l); }
    Log("облака: тень смягчена до %d%%", CLOUD);
end: IDirect3DBaseTexture9_Release(x);
}
static void shells(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n, int k, int mt);
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    HRESULT r = base(d, t, b, mi, nv, s, n); static int cnt; if (busy || r) return r; if (++cnt % 5000 == 0) { busy = 1; soft(d); busy = 0; }
    for (int i = 1; i < 4; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD y = HdKey(x); IDirect3DBaseTexture9_Release(x); if (!y) continue; int mt = -1;
        for (int j = 0; j < 8; j++) if (y == G[j]) mt = 0; for (int j = 1; j < NM; j++) if (y == M[j].key) mt = j; if (mt >= 0 && M[mt].t) shells(d, t, b, mi, nv, s, n, i, mt); }
    return r;
}
static void shells(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n, int k, int mt) {
    DWORD ab, zw, zf, ce; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &ab); if (ab) { skipB++; return; } IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce); if (!ce) return;
    const int nl = mt ? SNL : NL; const float hg = mt ? SHG : HG, far_ = mt ? SFAR : FAR_, wind = mt ? 0 : .35f; IDirect3DTexture9 *ht = M[mt].t;
    IDirect3DPixelShader9 *ps = 0, *sh; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; busy = 1; sh = patch(d, ps, k);
    if (sh) { float w[48], v[16], c[4]; IDirect3DBaseTexture9 *old = 0; IDirect3DDevice9_GetVertexShaderConstantF(d, 0, w, 12); float *up = w + 40, L = up[0]*up[0] + up[1]*up[1] + up[2]*up[2]; IDirect3DDevice9_GetTexture(d, 13, &old);
        DWORD sv[6]; static const D3DSAMPLERSTATETYPE S[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE }; static const DWORD V[] = { 1, 1, 2, 2, 2, 0 };
        for (int i = 0; i < 6; i++) { IDirect3DDevice9_GetSamplerState(d, 13, S[i], &sv[i]); IDirect3DDevice9_SetSamplerState(d, 13, S[i], V[i]); }
        IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); IDirect3DDevice9_GetRenderState(d, D3DRS_ZFUNC, &zf); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, 1); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        IDirect3DDevice9_SetTexture(d, 13, (void *)ht); IDirect3DDevice9_SetPixelShader(d, sh); float tm = (GetTickCount() % 628318)*.001f;
        int m = 0; for (int j = 1; j < 3; j++) if (w[12+j]*w[12+j] > w[12+m]*w[12+m]) m = j; float pa = w[12+m] ? w[8+m]/w[12+m] : 0, pb = w[11] - pa*w[15]; DWORD cp; IDirect3DDevice9_GetRenderState(d, D3DRS_CLIPPLANEENABLE, &cp); float oc[4]; IDirect3DDevice9_GetClipPlane(d, 5, oc);
        IDirect3DDevice9_SetRenderState(d, D3DRS_CLIPPLANEENABLE, cp | 32);
        if (L > 1e-8f && pa) for (int q = nl; q; q--) {   /* сверху вниз: закрытое верхними травинками видеокарта отбросит сама; вдали слоёв меньше */
            float D = q % 4 == 0 ? far_ : q % 2 == 0 ? far_*.5f : far_*.25f, P[4] = { 0, 0, -1, pa + pb/D }; IDirect3DDevice9_SetClipPlane(d, 5, P); float f = (float)q/nl, z = hg*f/L, sw = hg*wind*f*f/L, sx = sw*(sinf_(tm*1.7f) + .5f*sinf_(tm*3.1f)), sy = sw*sinf_(tm*1.3f + 1); memcpy(v, w, 64);
            for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) v[4*i+3] += w[4*i+j]*(up[j]*z + w[32+j]*sx + w[36+j]*sy);
            c[0] = mt ? .10f + .78f*f : .12f + .84f*f; c[1] = 1; c[2] = c[3] = 0; IDirect3DDevice9_SetVertexShaderConstantF(d, 0, v, 4); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 1); base(d, t, b, mi, nv, s, n); }
        drawn++; IDirect3DDevice9_SetRenderState(d, D3DRS_CLIPPLANEENABLE, cp); IDirect3DDevice9_SetClipPlane(d, 5, oc); IDirect3DDevice9_SetVertexShaderConstantF(d, 0, w, 4); IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetTexture(d, 13, old); if (old) IDirect3DBaseTexture9_Release(old);
        for (int i = 0; i < 6; i++) IDirect3DDevice9_SetSamplerState(d, 13, S[i], sv[i]); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, zw); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, zf); }
    IDirect3DPixelShader9_Release(ps); busy = 0; if (drawn == 1 || drawn == 2000) Log("трава: участков %d, прозрачных пропущено %d", drawn, skipB);
}
static IDirect3DTexture9 *load(Dev *d, const char *q) {
    char p[MAX_PATH + 32]; int i = 0; IDirect3DTexture9 *t = 0; while (dir[i]) { p[i] = dir[i]; i++; } while ((p[i++] = *q++)) {}
    HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) { Log("нет карты высоты %s", p); return 0; } DWORD z = GetFileSize(f, 0), g; BYTE *b = HeapAlloc(GetProcessHeap(), 0, z); ReadFile(f, b, z, &g, 0); CloseHandle(f);
    DWORD *h = (DWORD *)b, w = h[1], m = h[4]; BYTE *y = b + 20; HRESULT r = IDirect3DDevice9_CreateTexture(d, w, w, m, 0, h[3], D3DPOOL_MANAGED, &t, 0);   /* managed: переживает сброс устройства */
    for (DWORD l = 0; !r && l < m; l++) { D3DLOCKED_RECT k; DWORD x = (max(w >> l, 1) + 3)/4, B = h[3] == D3DFMT_DXT1 ? 8 : 16; if ((r = IDirect3DTexture9_LockRect(t, l, &k, 0, 0))) break; for (DWORD j = 0; j < x; j++, y += x*B) memcpy((BYTE *)k.pBits + j*k.Pitch, y, x*B); IDirect3DTexture9_UnlockRect(t, l); }
    HeapFree(GetProcessHeap(), 0, b); Log("карта высоты %s: %x", p + i - 16, r); return r ? 0 : t;
}
void WINAPI Attach(Dev *d, void *key, void *log) {
    HdKey = key; Log = log; char e[16]; DWORD o; int i = 0; void **slot = (void **)&d->lpVtbl->DrawIndexedPrimitive;
    if (GetEnvironmentVariableA("GFX_DIP", e, 16) == 8) { DWORD v = 0; for (i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); base = (DIP)v; }      /* прежняя версия модуля отключается */
    else { base = (DIP)*slot; for (i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)base >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_DIP", e); }
    M[0].t = load(d, "gfx_hd\\grassh.tex"); for (int j = 1; j < NM; j++) { char n[] = "gfx_hd\\h_00000000.tex"; for (int q = 0; q < 8; q++) n[9+q] = "0123456789abcdef"[M[j].key >> (28 - 4*q) & 15]; M[j].t = load(d, n); }
    VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) { int n = GetModuleFileNameA(h, dir, MAX_PATH); while (n && dir[n-1] != '\\') n--; dir[n] = 0; } return TRUE; }
