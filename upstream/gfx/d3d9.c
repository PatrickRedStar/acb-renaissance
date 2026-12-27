/* Прослойка между ACBSP.exe и DXVK. Версия-разведчик: пишет в gfx_log.txt, какие буферы и шейдеры создаёт игра,
   а если рядом с игрой положить файл gfx_dump, записывает один кадр по шагам. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused;

static HANDLE lf = INVALID_HANDLE_VALUE; static char dir[MAX_PATH]; static int dump, frame;
static void path(char *o, const char *n) { char *p = o; const char *d = dir; while (*d) *p++ = *d++; while ((*p++ = *n++)); }
static void L(const char *f, ...) {
    char b[1100]; DWORD w; va_list a; if (lf == INVALID_HANDLE_VALUE) return;
    va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(lf, b, n, &w, 0);
}
/* какие шейдеры уже лежат в gfx_sh: чтобы не ходить на диск из главного потока игры на каждый новый (за переход их бывает сотня в одном кадре) */
static DWORD kn[16384]; static int isKnown(DWORD h, int add) { if (!h) return 1; UINT i = h*2654435761u >> 18; for (int n = 0; n < 16384; n++, i = (i + 1) & 16383) { if (kn[i] == h) return 1; if (!kn[i]) { if (add) kn[i] = h; return 0; } } return 1; }
static void knownAll(void) { char p[MAX_PATH + 32]; WIN32_FIND_DATAA q; path(p, "gfx_sh\\*.?s"); HANDLE f = FindFirstFileA(p, &q); if (f == INVALID_HANDLE_VALUE) return; int n = 0; do { DWORD h = 0; for (int i = 0; i < 8 && q.cFileName[i]; i++) h = h << 4 | (q.cFileName[i] <= '9' ? q.cFileName[i] - '0' : (q.cFileName[i] | 32) - 'a' + 10); isKnown(h, 1); n++; } while (n < 12000 && FindNextFileA(f, &q)); FindClose(f); L("известных шейдеров %d", n); }
static DWORD save(const char *kind, void *id, const DWORD *c) {
    char n[64], p[MAX_PATH + 64]; DWORD s = 1, w; while (c[s] != 0xFFFF) s += (c[s] & 0xFFFF) == 0xFFFE ? 1 + (c[s] >> 16 & 0x7FFF) : 1 + (c[s] >> 24 & 15); s++;
    DWORD h = 2166136261u; for (DWORD i = 0; i < s*4; i++) h = (h ^ ((BYTE *)c)[i])*16777619u;
    va_list a; (void)a; L("%s %x hash %08x len %d", kind, id, h, s); if (isKnown(h, 1)) return h;
    char f[] = "gfx_sh\\00000000.vs"; for (int i = 0; i < 8; i++) f[14 - i] = "0123456789abcdef"[h >> 4*i & 15]; f[16] = kind[0] == 'V' ? 'v' : 'p'; (void)n;
    path(p, f); HANDLE o = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); if (o != INVALID_HANDLE_VALUE) { WriteFile(o, c, s*4, &w, 0); CloseHandle(o); } return h;
}


/* ---- HD-текстуры: игра держит свои маленькие, на отрисовке вместо них подставляются большие из видеопамяти.
   Читает файлы отдельный поток, поэтому подвисаний нет: пока файл не готов, видна родная текстура. ---- */
#define NT 65536
static void put(void **slot, void *f) { DWORD o; VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = f; VirtualProtect(slot, 4, o, &o); }
typedef struct { void *tex; DWORD key; IDirect3DTexture9 *hd; int st; DWORD size, kh, content; } Ent;      /* st: 0 нет, 1 в очереди, 2 прочитан, 3 готов */
static Ent T[NT]; static DWORD (*ix)[2], nix; static DWORD crct[256]; static DWORD budget = 9000, usedMB4; /* в четвертях МБ */
static volatile LONG qt; static struct { DWORD key; Ent *e; void *tex; BYTE *buf; DWORD n; } Q[4096]; static HANDLE sem; static volatile LONG rd; static LONG up; static DWORD nhd, miss;
static IDirect3DTexture9Vtbl OT; static CRITICAL_SECTION cs;
/* CRC32 по 8 байт за шаг: считается в главном потоке на каждую новую текстуру, побайтно мегабайт стоил 2–3 мс */
static DWORD crc8[8][256]; static DWORD crc(const BYTE *p, DWORD n) { DWORD c = ~0u; for (; n >= 8; n -= 8, p += 8) { DWORD a = *(const DWORD *)p ^ c, b = *(const DWORD *)(p + 4); c = crc8[7][(BYTE)a] ^ crc8[6][(BYTE)(a >> 8)] ^ crc8[5][(BYTE)(a >> 16)] ^ crc8[4][a >> 24] ^ crc8[3][(BYTE)b] ^ crc8[2][(BYTE)(b >> 8)] ^ crc8[1][(BYTE)(b >> 16)] ^ crc8[0][b >> 24]; } while (n--) c = c >> 8 ^ crct[(BYTE)(c ^ *p++)]; return ~c; }
static Ent *find(void *t, int add) { DWORD i = ((DWORD)t >> 4)*2654435761u >> 16, n = 0; Ent *f = 0; for (; n < NT; n++, i = (i + 1) & (NT-1)) { if (T[i].tex == t) return &T[i]; if (T[i].tex == (void *)1 && !f) f = &T[i]; if (!T[i].tex) { if (!f) f = &T[i]; break; } } return add ? f : 0; }
static DWORD look(DWORD c) { DWORD a = 0, b = nix; while (a < b) { DWORD m = (a + b)/2; if (ix[m][0] < c) a = m + 1; else b = m; } return a < nix && ix[a][0] == c ? ix[a][1] : 0; }
static void *slurp(const char *n, DWORD *sz) { char p[MAX_PATH + 32]; DWORD r = 0; path(p, n); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return 0; *sz = GetFileSize(f, 0); BYTE *b = HeapAlloc(GetProcessHeap(), 0, *sz); if (b) ReadFile(f, b, *sz, &r, 0); CloseHandle(f); if (b && r != *sz) { HeapFree(GetProcessHeap(), 0, b); b = 0; } return b; }
static DWORD WINAPI loader(void *x) { for (;;) { WaitForSingleObject(sem, INFINITE); while (rd - up > 2) Sleep(1);      /* не больше 3 файлов в 32-битной памяти разом */
    int i = rd & 4095; char n[] = "gfx_hd\\00000000.tex"; for (int j = 0; j < 8; j++) n[14 - j] = "0123456789abcdef"[Q[i].key >> 4*j & 15]; Q[i].buf = slurp(n, &Q[i].n); InterlockedIncrement(&rd); } }
/* Кэш: улучшенная текстура, которую игра отпустила, остаётся в видеопамяти (адресов игры она не занимает) и при возврате в район встаёт сразу, без диска. */
#ifndef CACHEMB
#define CACHEMB 4000
#endif
static struct { DWORD key, size, t; IDirect3DTexture9 *hd; } Ca[4096]; static int nca; static DWORD caMB4, caT, caHit;
static void caOut(int i) { OT.Release(Ca[i].hd); caMB4 -= Ca[i].size; Ca[i] = Ca[--nca]; }
static void caClear(void) { while (nca) caOut(nca - 1); }
static void drop(Ent *e) { if (!e->hd) return; Ent *z = find(e->hd, 0); if (z) { memset(z, 0, sizeof *z); z->tex = (void *)1; }
    DWORD lim = CACHEMB*4u; if (usedMB4 > 2500*4) lim = usedMB4 - 2500*4 < lim ? lim - (usedMB4 - 2500*4) : 0;      /* вместе с самой игрой не больше ~11 из 12 ГБ */
    if (e->st == 3 && e->size < lim) { while (nca && (nca == 4096 || caMB4 + e->size > lim)) { int o = 0; for (int i = 1; i < nca; i++) if (Ca[i].t < Ca[o].t) o = i; caOut(o); } Ca[nca].key = e->kh; Ca[nca].size = e->size; Ca[nca].t = ++caT; Ca[nca++].hd = e->hd; caMB4 += e->size; } else OT.Release(e->hd);
    usedMB4 -= e->size; nhd--; e->hd = 0; e->size = 0; e->st = 0; }
static void want(Ent *e, DWORD k) {
    for (int i = 0; i < nca; i++) if (Ca[i].key == k) { Ent *z = find(Ca[i].hd, 1); if (!z) break; memset(z, 0, sizeof *z); z->tex = Ca[i].hd; z->key = k; z->st = 3; e->hd = Ca[i].hd; e->size = Ca[i].size; e->kh = k; e->st = 3; usedMB4 += e->size; caMB4 -= e->size; Ca[i] = Ca[--nca]; nhd++; caHit++; return; }
    if (usedMB4 >= budget*4 || qt - up >= 4000) return; int i = qt & 4095; Q[i].key = k; Q[i].e = e; Q[i].tex = e->tex; e->st = 1; qt++; ReleaseSemaphore(sem, 1, 0); }
static ULONG WINAPI TexRelease(IDirect3DTexture9 *t) {
    ULONG r = OT.Release(t); if (r) return r; EnterCriticalSection(&cs); Ent *e = find(t, 0); if (e) { drop(e); memset(e, 0, sizeof *e); e->tex = (void *)1; } LeaveCriticalSection(&cs); return r;
}
static HRESULT WINAPI TexLock(IDirect3DTexture9 *t, UINT l, D3DLOCKED_RECT *r, const RECT *b, DWORD f) {
    HRESULT h = OT.LockRect(t, l, r, b, f); if (!h && !l && !b && !(f & D3DLOCK_READONLY)) { EnterCriticalSection(&cs); Ent *e = find(t, 1); if (e && e->st != 1) { if (e->tex != t) { memset(e, 0, sizeof *e); e->tex = t; } drop(e); e->content=0; e->key = (DWORD)r->pBits; } LeaveCriticalSection(&cs); } return h;
}
static DWORD tstart(void);
static void unlockTime(DWORD,DWORD);
static HRESULT WINAPI TexUnlock(IDirect3DTexture9 *t, UINT l) {
    DWORD tm=tstart(), texkey=0;
    if (!l && (nix || tm)) { EnterCriticalSection(&cs); Ent *e = find(t, 0); D3DSURFACE_DESC s; if (e && !e->st && e->key && !OT.GetLevelDesc(t, 0, &s) && (s.Format == D3DFMT_DXT1 || s.Format == D3DFMT_DXT3 || s.Format == D3DFMT_DXT5 || (s.Format == D3DFMT_A8R8G8B8 && s.Width <= 64 && s.Height <= 64)) && s.Width >= 8 && s.Height >= 8) {
        DWORD n = s.Format == D3DFMT_A8R8G8B8 ? s.Width*s.Height*4 : ((s.Width + 3)/4)*((s.Height + 3)/4)*(s.Format == D3DFMT_DXT1 ? 8 : 16), sig = crc((BYTE *)e->key,n), k = look(sig); e->content=sig; texkey=k?k:sig; e->key = k; if (k) want(e, k); else miss++; } else if (e) e->key = 0; LeaveCriticalSection(&cs); }
    HRESULT result=OT.UnlockRect(t,l); unlockTime(tm,texkey);return result;
}
static void hookT(IDirect3DTexture9 *t);
static void upload(IDirect3DDevice9 *d);

typedef IDirect3DDevice9 Dev; static IDirect3DDevice9ExVtbl O; static IDirect3D9ExVtbl O9;
#define DUMP(...) do { if (dump) L(__VA_ARGS__); } while (0)
/* ---- тени: общая карта 4 уровней дальности создаётся вдвое больше по каждой стороне, области рисования и размеры в шейдерах правятся под неё ---- */
static float shW, shH; static IDirect3DSurface9 *shS[8]; static int nsh, inSh; static int SH = 2;
static int isSh(IDirect3DSurface9 *s) { for (int i = 0; i < nsh; i++) if (shS[i] == s) return 1; return 0; }
static void addSh(IDirect3DTexture9 *t) { IDirect3DSurface9 *q; IDirect3DTexture9_GetSurfaceLevel(t, 0, &q); shS[nsh & 7] = q; if (nsh < 8) nsh++; IDirect3DSurface9_Release(q); }
#include "telemetry.h"
static HRESULT WINAPI NewTex(Dev *d, UINT w, UINT h, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DTexture9 **t, HANDLE *s) {
    if (SH > 1 && (u & 3) && w == 4*h && w >= 4096 && w*SH <= 16384) { HRESULT r = O.CreateTexture((void *)d, w*SH, h*SH, lv, u, f, p, t, s); L("карта теней %dx%d -> x%d r %x", w, h, SH, r);
        if (!r) { shW = w; shH = h; hookT(*t); addSh(*t); return r; } }
    HRESULT r = O.CreateTexture((void *)d, w, h, lv, u, f, p, t, s); static int pools[4], seen;
    if (u & 3) { IDirect3DSurface9 *q = 0; if (!r) { IDirect3DTexture9_GetSurfaceLevel(*t, 0, &q); if (q) IDirect3DSurface9_Release(q); } L("TEX %dx%d lv %d use %x fmt %d(%x) pool %d -> %x surf %x r %x", w, h, lv, u, f, f, p, r ? 0 : *t, q, r); }
    else { pools[p & 3]++; if (r || ++seen % 500 == 0) L("обычных текстур %d по пулам %d %d %d r %x (%dx%d f %x)", seen, pools[0], pools[1], pools[2], r, w, h, f); }
    if (!r) hookT(*t);
    if (!r && (u & 3) && nsh && w == shW*SH && h == shH*SH) addSh(*t);   /* игра узнала новый размер у первой карты и вторую сразу заказала большой */
    return r;
}
static HRESULT WINAPI CreateTexture(Dev*d,UINT w,UINT h,UINT lv,DWORD u,D3DFORMAT f,D3DPOOL p,IDirect3DTexture9**t,HANDLE*s){
    DWORD a=tstart(); HRESULT result=NewTex(d,w,h,lv,u,f,p,t,s);
    if(a){DWORD ticks=qpc()-a;Fi[22]++;Fi[10]+=ticks;if(ticks>Fi[61])Fi[61]=ticks;}return result;
}
static void hookT(IDirect3DTexture9 *t) { IDirect3DTexture9Vtbl *v = (void *)t->lpVtbl; if ((void *)v->Release == (void *)TexRelease) return; OT = *v; put((void **)&v->Release, TexRelease); put((void **)&v->LockRect, TexLock); put((void **)&v->UnlockRect, TexUnlock); }
static void upload(Dev *d) {   /* за кадр не больше ~8 МБ (одна-две картинки), чтобы кадр не дёргался */
    DWORD sum = 0; while (up < rd && sum < 8u << 20) { int i = up & 4095; BYTE *b = Q[i].buf; EnterCriticalSection(&cs); Ent *e = Q[i].e; int live = e->tex == Q[i].tex && e->st == 1;
        if (live) e->st = 3; if (live && b && *(DWORD *)b == 0x31304448) { DWORD *h = (DWORD *)b, w = h[1], y = h[2], f = h[3], m = h[4], bs = f == D3DFMT_DXT1 ? 8 : 16, tot = Q[i].n; BYTE *p = b + 20; IDirect3DTexture9 *s = 0, *g = 0; HRESULT r = O.CreateTexture((void *)d, w, y, m, 0, f, D3DPOOL_SYSTEMMEM, &s, 0); if (!r) r = O.CreateTexture((void *)d, w, y, m, 0, f, D3DPOOL_DEFAULT, &g, 0);
            for (DWORD l = 0; !r && l < m; l++) { D3DLOCKED_RECT q; DWORD W = (max(w >> l, 1) + 3)/4*bs, H = (max(y >> l, 1) + 3)/4; if (f == D3DFMT_A8R8G8B8) W = max(w >> l, 1)*4, H = max(y >> l, 1); if ((r = OT.LockRect(s, l, &q, 0, 0))) break; for (DWORD j = 0; j < H; j++, p += W) __movsd((DWORD *)((BYTE *)q.pBits + j*q.Pitch), (DWORD *)p, W/4); OT.UnlockRect(s, l); }
            if (!r) r = O.UpdateTexture((void *)d, (void *)s, (void *)g); if (s) OT.Release(s); if (!r) { e->hd = g; e->kh = Q[i].key; e->size = tot >> 18; Ent *z = find(g, 1); if (z) { memset(z, 0, sizeof *z); z->tex = g; z->key = Q[i].key; z->st = 3; } usedMB4 += e->size; nhd++; sum += tot;if(mine()){Fi[18]+=tot;Fi[62]=Q[i].key;} } else { if (g) OT.Release(g); static int k; if (k++ < 20) L("HD %x %dx%d ошибка %x", Q[i].key, w, y, r); } }
        LeaveCriticalSection(&cs); if (b) HeapFree(GetProcessHeap(), 0, b); Q[i].buf = 0; up++; }
}
static HRESULT WINAPI SetTexture(Dev *d, DWORD s, IDirect3DBaseTexture9 *t) { if (t && nhd) { Ent *e = find(t, 0); if (e && e->hd) t = (void *)e->hd; } HRESULT rc=O.SetTexture((void *)d,s,t);if(SUCCEEDED(rc)&&d==td&&mine())markTex(s,t);return rc; }
static HRESULT WINAPI CreateRenderTarget(Dev *d, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD q, BOOL l, IDirect3DSurface9 **s, HANDLE *x) { HRESULT r = O.CreateRenderTarget((void *)d, w, h, f, m, q, l, s, x); L("RT %dx%d fmt %d(%x) ms %d -> %x r %x", w, h, f, f, m, r ? 0 : *s, r); return r; }
static HRESULT WINAPI CreateDepthStencilSurface(Dev *d, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD q, BOOL l, IDirect3DSurface9 **s, HANDLE *x) { HRESULT r = O.CreateDepthStencilSurface((void *)d, w, h, f, m, q, l, s, x); L("DS %dx%d fmt %d(%x) ms %d -> %x r %x", w, h, f, f, m, r ? 0 : *s, r); return r; }
static HRESULT WINAPI CreateVertexShader(Dev *d, const DWORD *c, IDirect3DVertexShader9 **s) { DWORD tm=tstart();
    HRESULT r = O.CreateVertexShader((void *)d, c, s);
    DWORD code=!r?save("VS", *s, c):0; shaderTime(!r?*s:0,code,0,tm);return r; }
static HRESULT WINAPI CreatePixelShader(Dev *d, const DWORD *c, IDirect3DPixelShader9 **s) { DWORD tm=tstart();
    HRESULT r = O.CreatePixelShader((void *)d, c, s);
    DWORD code=!r?save("PS", *s, c):0; shaderTime(!r?*s:0,code,1,tm);return r; }
static HRESULT WINAPI SetRenderTarget(Dev *d, DWORD i, IDirect3DSurface9 *s) { if (!i) inSh = isSh(s); DUMP("setRT %d %x", i, s); HRESULT rc=O.SetRenderTarget((void*)d,i,s);if(!rc&&!i&&d==td&&mine())markRT(s);return rc; }
static HRESULT WINAPI SetDepthStencilSurface(Dev *d, IDirect3DSurface9 *s) { DUMP("setDS %x", s); HRESULT rc=O.SetDepthStencilSurface((void*)d,s);if(!rc&&d==td&&mine()){Mi[4]=(DWORD)s;matDirty=1;}return rc; }
static HRESULT WINAPI SetViewport(Dev *d, const D3DVIEWPORT9 *v) { DUMP("viewport %d %d %d %d", v->X, v->Y, v->Width, v->Height); D3DVIEWPORT9 b; if (inSh) { b = *v; b.X *= SH; b.Y *= SH; b.Width *= SH; b.Height *= SH; v = &b; } return O.SetViewport((void *)d, v); }
static HRESULT WINAPI GetViewport(Dev *d, D3DVIEWPORT9 *v) { HRESULT r = O.GetViewport((void *)d, v); if (!r && inSh) { v->X /= SH; v->Y /= SH; v->Width /= SH; v->Height /= SH; } return r; }   /* игра запоминает область и ставит её снова */
static HRESULT WINAPI GetScissorRect(Dev *d, RECT *v) { HRESULT r = O.GetScissorRect((void *)d, v); if (!r && inSh) { v->left /= SH; v->top /= SH; v->right /= SH; v->bottom /= SH; } return r; }
static HRESULT WINAPI SetScissorRect(Dev *d, const RECT *v) { DUMP("scissor %d %d %d %d", v->left, v->top, v->right, v->bottom); RECT b; if (inSh) { b = *v; b.left *= SH; b.top *= SH; b.right *= SH; b.bottom *= SH; v = &b; } return O.SetScissorRect((void *)d, v); }
static HRESULT WINAPI Clear(Dev *d, DWORD n, const D3DRECT *q, DWORD f, D3DCOLOR c, float z, DWORD s) { DUMP("clear n %d flags %x color %x", n, f, c); D3DRECT b[8]; if (inSh && q && n && n <= 8) { for (DWORD i = 0; i < n; i++) b[i] = (D3DRECT){ q[i].x1*SH, q[i].y1*SH, q[i].x2*SH, q[i].y2*SH }; q = b; } DWORD tm=tstart();HRESULT hr=O.Clear((void *)d, n, q, f, c, z, s);charge(36,tm);return hr; }
static HRESULT WINAPI StretchRect(Dev *d, IDirect3DSurface9 *a, const RECT *ra, IDirect3DSurface9 *b, const RECT *rb, D3DTEXTUREFILTERTYPE f) { DUMP("stretch %x -> %x", a, b); DWORD tm=tstart();HRESULT hr=O.StretchRect((void *)d, a, ra, b, rb, f);charge(13,tm);return hr; }
static void draw(Dev *d, const char *k, UINT n) {
    IDirect3DVertexShader9 *v = 0; IDirect3DPixelShader9 *p = 0; IDirect3DBaseTexture9 *t; char b[600]; int q = 0; static const char H[] = "0123456789abcdef";
    IDirect3DDevice9_GetVertexShader(d, &v); IDirect3DDevice9_GetPixelShader(d, &p);
    for (int i = 0; i < 16; i++) { t = 0; IDirect3DDevice9_GetTexture(d, i, &t); if (!t) continue; D3DSURFACE_DESC s = {0}; if (IDirect3DBaseTexture9_GetType(t) == D3DRTYPE_TEXTURE) IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)t, 0, &s);
        b[q++] = ' '; b[q++] = 's'; b[q++] = H[i]; b[q++] = ':'; for (int j = 7; j >= 0; j--) b[q++] = H[(DWORD)t >> 4*j & 15]; if (s.Usage & 3) b[q++] = '*'; { Ent *z = find(t, 0); if (z && z->st == 3) { b[q++] = '='; for (int j = 7; j >= 0; j--) b[q++] = H[z->key >> 4*j & 15]; } } IDirect3DBaseTexture9_Release(t); }
    b[q] = 0; L("%s %d vs %x ps %x%s", k, n, v, p, b); if (v) IDirect3DVertexShader9_Release(v); if (p) IDirect3DPixelShader9_Release(p);
}
static HRESULT WINAPI DrawPrimitive(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) { if (dump) draw(d, "draw", n); Draw9 a=enter9(d,1,t,n);return leave9(a,O.DrawPrimitive((void *)d, t, s, n),d); }
static HRESULT WINAPI DrawIndexedPrimitive(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT m, UINT nv, UINT s, UINT n) { if (dump) draw(d, "drawI", n); Draw9 a=enter9(d,2,t,n);return leave9(a,O.DrawIndexedPrimitive((void *)d, t, b, m, nv, s, n),d); }
static HRESULT WINAPI DrawPrimitiveUP(Dev *d, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s) { if (dump) draw(d, "drawUP", n); Draw9 a=enter9(d,3,t,n);return leave9(a,O.DrawPrimitiveUP((void *)d, t, n, v, s),d); }
static HRESULT WINAPI DrawIndexedPrimitiveUP(Dev*d,D3DPRIMITIVETYPE t,UINT low,UINT nv,UINT n,const void *indices,D3DFORMAT fmt,const void*v,UINT size){
    Draw9 a=enter9(d,4,t,n);
    return leave9(a,O.DrawIndexedPrimitiveUP((void*)d,t,low,nv,n,indices,fmt,v,size),d);
}
static void hex(const char *k, UINT r, const float *c, UINT n) { for (UINT i = 0; i < n; i++) { const DWORD *q = (const DWORD *)(c + 4*i); L("%s c%d %08x %08x %08x %08x", k, r + i, q[0], q[1], q[2], q[3]); } }
static const float *fix(const float *c, UINT n, float *b) {
    if (!nsh || n > 256) return c; int k = 0; for (UINT i = 0; i < n; i++) { const float *q = c + 4*i; int a = q[0] == shW && q[1] == shH, e = q[0] == 1/shW && q[1] == 1/shH; if (!a && !e) continue; if (!k++) memcpy(b, c, n*16); float m = a ? SH : 1.f/SH; b[4*i] *= m; b[4*i+1] *= m; if (a && q[2] == shH) b[4*i+2] *= m; } return k ? b : c; }
static HRESULT WINAPI SetVertexShaderConstantF(Dev *d, UINT r, const float *c, UINT n) { float b[1024]; if (dump) hex("vsc", r, c, n); return O.SetVertexShaderConstantF((void *)d, r, fix(c, n, b), n); }
static HRESULT WINAPI SetPixelShaderConstantF(Dev *d, UINT r, const float *c, UINT n) { if (dump) hex("psc", r, c, n); float b[1024]; c = fix(c, n, b); if (nsh && r <= 77 && r + n > 77 && c[4*(77-r)] == 2.5f && c[4*(77-r)+3] == 2.5f && n <= 256) { if (c != b) { memcpy(b, c, n*16); c = b; } for (int i = 0; i < 4; i++) b[4*(77-r)+i] = 1.3f; }   /* радиус сглаживания тени: пробы ложатся вплотную */
    return O.SetPixelShaderConstantF((void *)d, r, c, n); }
DWORD WINAPI HdKey(void *t) { Ent *e = t ? find(t, 0) : 0; return e && e->st == 3 ? e->key : 0; }
void Log(const char *f, ...) { char b[1100]; DWORD w; va_list a; va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(lf, b, n, &w, 0); }
static void plug(Dev *d, const char *l, int del) { char p[MAX_PATH + 32], n[64]; DWORD z = 0; char *b = slurp(l, &z); if (!b) return; int k = 0; while (k < (int)z && k < 60 && b[k] > ' ') { n[k] = b[k]; k++; } n[k] = 0; HeapFree(GetProcessHeap(), 0, b); if (del) { path(p, l); DeleteFileA(p); } path(p, n);
    HMODULE m = LoadLibraryA(p); void (WINAPI *f)(Dev *, void *, void *) = m ? (void *)GetProcAddress(m, "Attach") : 0; L("модуль %s: %x, Attach %x", n, m, f); if (f){ f(d,HdKey,Log); markPlug(n); } }
/* ---- прогрев: всё, что игра создавала раньше (gfx_sh), создаётся заново по нескольку штук за кадр ещё в меню. DXVK собирает их в фоне, и в игре первый показ
   эффекта не роняет кадр. Объекты держим до выхода: DXVK находит готовый шейдер по байткоду. ---- */
static void warm(Dev *d) {
    static HANDLE f; static WIN32_FIND_DATAA q; static int n, bad; if (f == INVALID_HANDLE_VALUE) return; char p[MAX_PATH + 32];
    if (!f) { path(p, "gfx_sh\\*.?s"); f = FindFirstFileA(p, &q); if (f == INVALID_HANDLE_VALUE) return; }
    for (int i = 0; i < 8; i++) {
        char r[MAX_PATH + 8] = "gfx_sh\\"; int k = 0; while (k < 200 && q.cFileName[k]) { r[7 + k] = q.cFileName[k]; k++; } r[7 + k] = 0; DWORD z = 0, *c = slurp(r, &z), v = c && z >= 12 && !(z & 3) && c[z/4 - 1] == 0xFFFF ? c[0] : 0; void *o = 0;
        if (v == 0xFFFE0300 ? !O.CreateVertexShader((void *)d, c, (void *)&o) : v == 0xFFFF0300 && !O.CreatePixelShader((void *)d, c, (void *)&o)) n++; else bad++;
        if (c) HeapFree(GetProcessHeap(), 0, c); if (!FindNextFileA(f, &q)) { FindClose(f); f = INVALID_HANDLE_VALUE; L("прогрев: шейдеров %d, пропущено %d, кадр %d", n, bad, frame); return; }
    }
}
static HRESULT WINAPI Present(Dev *d, const RECT *a, const RECT *b, HWND h, const RGNDATA *g) {
    if(tw && d==td && !lastReturn && !mine()){tid=GetCurrentThreadId(); start9();}
    int trace=(d==td && mine());
    FILETIME utc={0}; DWORD p0=0,ret=0,tm=0;
    if(trace){
        gpuEnd(); finish9();
        if(dump)Fi[26]|=1;
        memcpy(Fi+40,module9,64);
        p0=qpc();if(drawEnd9)Fi[60]=p0-drawEnd9;
    }
    HRESULT r=O.Present((void*)d,a,b,h,g);
    if(trace){
        ret=qpc();Fi[4]=ret-p0;
        stamp9(&utc);
        tm=qpc();
    }
    char p[MAX_PATH+16]; frame++; upload(d);
    if(trace){charge(5,tm);tm=qpc();}
    if(frame>30) warm(d);
    if(trace){charge(6,tm);tm=qpc();}
     if (frame % 600 == 0) L("кадр %d: HD %d шт, %d МБ, очередь %d, без пары %d, кэш %d шт %d МБ, взято из кэша %d", frame, nhd, usedMB4/4, qt - up, miss, nca, caMB4/4, caHit);
    if (dump) { dump = 0; L("=== конец кадра %d", frame); }
    else if (frame % 30 == 0) { if (frame == 30) plug(d, "gfx_auto.txt", 0); plug(d, "gfx_plug.txt", 1); path(p, "gfx_dump"); if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(p); dump = 1; L("=== кадр %d", frame + 1); } }
    if(trace){charge(7,tm);end9(d,ret,utc,r);}
    return r;
}
/* ---- окно без рамки во весь экран; игра не узнаёт, что потеряла фокус, и продолжает работать на другом рабочем столе ---- */
static WNDPROC wp; static HWND win; static BOOL uni;
static LRESULT CALLBACK Wnd(HWND h, UINT m, WPARAM w, LPARAM l) {
    if ((m == WM_ACTIVATEAPP && !w) || (m == WM_ACTIVATE && !LOWORD(w)) || (m == WM_NCACTIVATE && !w) || m == WM_KILLFOCUS) return m == WM_NCACTIVATE;
    return uni ? CallWindowProcW(wp, h, m, w, l) : CallWindowProcA(wp, h, m, w, l);
}
static void border(D3DPRESENT_PARAMETERS *p, HWND w) { if (p->hDeviceWindow) w = p->hDeviceWindow; if (w) win = w; p->Windowed = TRUE; p->FullScreen_RefreshRateInHz = 0; p->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE; }   /* 60 кадров держит dxvk.conf */
static void place(D3DPRESENT_PARAMETERS *p) {
    if (!win) return; SetWindowLongA(win, GWL_STYLE, WS_POPUP | WS_VISIBLE); SetWindowLongA(win, GWL_EXSTYLE, 0); SetWindowPos(win, HWND_TOP, 0, 0, p->BackBufferWidth, p->BackBufferHeight, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    if (!wp) { uni = IsWindowUnicode(win); wp = (WNDPROC)(uni ? SetWindowLongW(win, GWL_WNDPROC, (LONG)Wnd) : SetWindowLongA(win, GWL_WNDPROC, (LONG)Wnd)); }
}
static HRESULT WINAPI Reset(Dev *d, D3DPRESENT_PARAMETERS *p) { DWORD tm=tstart(); reset9(d); nsh = 0; inSh = 0; border(p, 0);
    EnterCriticalSection(&cs); int n = 0; for (int i = 0; i < NT; i++) if (T[i].hd) { drop(&T[i]); T[i].st = 9; n++; } caClear(); LeaveCriticalSection(&cs);   /* большие текстуры живут только до сброса устройства */
 L("reset %dx%d ms %d", p->BackBufferWidth, p->BackBufferHeight, p->MultiSampleType); HRESULT r = O.Reset((void *)d, p); place(p);
    EnterCriticalSection(&cs); for (int i = 0; i < NT; i++) if (T[i].st == 9) { T[i].st = 0; want(&T[i], T[i].key); } LeaveCriticalSection(&cs); L("reset r %x, HD заново %d", r, n); if(tm){charge(39,tm); if(!r)actual(d);} return r; }

static void hook(Dev *d) {
    IDirect3DDevice9ExVtbl *v = (void *)d->lpVtbl; if ((void *)v->CreateTexture == (void *)CreateTexture) return;
    O = *(IDirect3DDevice9ExVtbl *)v; 
#define H(n) put((void **)&v->n, n)
    H(CreateTexture); H(CreateRenderTarget); H(CreateDepthStencilSurface); H(CreateVertexShader); H(CreatePixelShader); H(SetRenderTarget); H(SetDepthStencilSurface); H(SetViewport); H(GetViewport); H(GetScissorRect); H(SetScissorRect);
    H(SetTexture); put((void**)&v->SetPixelShader, TrackPS); put((void**)&v->SetVertexShader,TrackVS); H(DrawIndexedPrimitiveUP); H(Clear); H(StretchRect); H(DrawPrimitive); H(DrawIndexedPrimitive); H(DrawPrimitiveUP); H(SetPixelShaderConstantF); H(SetVertexShaderConstantF); H(Present); H(Reset);
}
static HRESULT WINAPI CreateDevice(IDirect3D9 *t, UINT a, D3DDEVTYPE ty, HWND w, DWORD f, D3DPRESENT_PARAMETERS *p, IDirect3DDevice9 **d) {
    border(p, w); HRESULT r = O9.CreateDevice((void *)t, a, ty, w, f, p, d); L("CreateDevice %dx%d ms %d ds %d fmt %d r %x", p->BackBufferWidth, p->BackBufferHeight, p->MultiSampleType, p->EnableAutoDepthStencil, p->AutoDepthStencilFormat, r);
    if (!r) { hook(*d); init9(*d); place(p); } return r;
}
static HMODULE real(void) { static HMODULE m; if (!m) { char s[MAX_PATH]; UINT n = GetSystemDirectoryA(s, 200); const char *q = "\\d3d9.dll"; while ((s[n++] = *q++)){} m = LoadLibraryA(s); L("настоящая d3d9 %x", m); } return m; }
static void hook9(IDirect3D9 *o) { IDirect3D9ExVtbl *v = (void *)o->lpVtbl; if ((void *)v->CreateDevice != (void *)CreateDevice) { O9 = *v; put((void **)&v->CreateDevice, CreateDevice); } }
IDirect3D9 *WINAPI Direct3DCreate9(UINT v) { IDirect3D9 *(WINAPI *f)(UINT) = (void *)GetProcAddress(real(), "Direct3DCreate9"); IDirect3D9 *o = f(v); L("Direct3DCreate9 %x", o); if (o) hook9(o); return o; }
HRESULT WINAPI Direct3DCreate9Ex(UINT v, IDirect3D9Ex **o) { HRESULT (WINAPI *f)(UINT, IDirect3D9Ex **) = (void *)GetProcAddress(real(), "Direct3DCreate9Ex"); return f(v, o); }
int WINAPI D3DPERF_BeginEvent(D3DCOLOR c, LPCWSTR n) { return 0; }
int WINAPI D3DPERF_EndEvent(void) { return 0; }
void WINAPI D3DPERF_SetMarker(D3DCOLOR c, LPCWSTR n) {}
void WINAPI D3DPERF_SetRegion(D3DCOLOR c, LPCWSTR n) {}
BOOL WINAPI D3DPERF_QueryRepeatFrame(void) { return FALSE; }
void WINAPI D3DPERF_SetOptions(DWORD o) {}
DWORD WINAPI D3DPERF_GetStatus(void) { return 0; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) {
    if (r == DLL_PROCESS_ATTACH) { char p[MAX_PATH + 16]; int n = GetModuleFileNameA(h, dir, MAX_PATH); while (n && dir[n-1] != '\\') n--; dir[n] = 0; path(p, "gfx_log.txt"); lf = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
        for (DWORD i = 0; i < 256; i++) { DWORD c = i; for (int j = 0; j < 8; j++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); crct[i] = crc8[0][i] = c; } for (int k = 1; k < 8; k++) for (DWORD i = 0; i < 256; i++) crc8[k][i] = crc8[k-1][i] >> 8 ^ crct[(BYTE)crc8[k-1][i]];
        InitializeCriticalSection(&cs); knownAll(); DWORD z = 0; ix = slurp("gfx_hd\\index.bin", &z); nix = ix ? z/8 : 0; L("HD-пар %d", nix); if (nix) { sem = CreateSemaphoreA(0, 0, 0x7FFFFFFF, 0); CloseHandle(CreateThread(0, 1 << 16, loader, 0, 0, 0)); } }
    return TRUE;
}
