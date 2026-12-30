/* Разовая заплатка для уже запущенной игры: области рисования увеличенной карты теней. В d3d9.c это уже исправлено. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *VP)(Dev *, const D3DVIEWPORT9 *); static VP base; static void (*Log)(const char *, ...); static int k;
static HRESULT WINAPI View(Dev *d, const D3DVIEWPORT9 *v) { D3DVIEWPORT9 b; IDirect3DSurface9 *t = 0; D3DSURFACE_DESC e; IDirect3DDevice9_GetRenderTarget(d, 0, &t);
    if (t) { if (!IDirect3DSurface9_GetDesc(t, &e) && e.Width == 16384) { b = *v; b.X *= 2; b.Y *= 2; b.Width *= 2; b.Height *= 2; if (k++ < 6) Log("область теней %d %d %d %d -> x2", v->X, v->Y, v->Width, v->Height); v = &b; } IDirect3DSurface9_Release(t); } return base(d, v); }
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **s = (void **)&d->lpVtbl->SetViewport; Log = log; base = (VP)*s; VirtualProtect(s, 4, PAGE_EXECUTE_READWRITE, &o); *s = View; VirtualProtect(s, 4, o, &o); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
