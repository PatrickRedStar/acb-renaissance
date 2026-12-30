/* Разовая заплатка для уже запущенной игры: очистка увеличенной карты теней целиком. В d3d9.c это уже исправлено. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *CL)(Dev *, DWORD, const D3DRECT *, DWORD, D3DCOLOR, float, DWORD); static CL base; static void (*Log)(const char *, ...); static int k;
static HRESULT WINAPI Clear(Dev *d, DWORD n, const D3DRECT *q, DWORD f, D3DCOLOR c, float z, DWORD s) {
    D3DRECT b[8]; IDirect3DSurface9 *t = 0; D3DSURFACE_DESC e; if (q && n && n <= 8) { IDirect3DDevice9_GetRenderTarget(d, 0, &t); if (t) { if (!IDirect3DSurface9_GetDesc(t, &e) && e.Width == 16384) { for (DWORD i = 0; i < n; i++) { b[i].x1 = q[i].x1*2; b[i].y1 = q[i].y1*2; b[i].x2 = q[i].x2*2; b[i].y2 = q[i].y2*2; } if (!k++) Log("очистка теней %d %d %d %d -> x2", q->x1, q->y1, q->x2, q->y2); q = b; } IDirect3DSurface9_Release(t); } }
    return base(d, n, q, f, c, z, s); }
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **s = (void **)&d->lpVtbl->Clear; Log = log; base = (CL)*s; VirtualProtect(s, 4, PAGE_EXECUTE_READWRITE, &o); *s = Clear; VirtualProtect(s, 4, o, &o); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
