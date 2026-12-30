/* Разовая заплатка для уже запущенной игры: области рисования увеличенной карты теней. В d3d9.c это уже исправлено. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *VP)(Dev *, D3DVIEWPORT9 *); static VP base; static void (*Log)(const char *, ...); static int k;
static HRESULT WINAPI Get(Dev *d, D3DVIEWPORT9 *v) { IDirect3DSurface9 *t = 0; D3DSURFACE_DESC e; HRESULT r = base(d, v); IDirect3DDevice9_GetRenderTarget(d, 0, &t);
    if (t) { if (!r && !IDirect3DSurface9_GetDesc(t, &e) && e.Width == 16384) { v->X /= 2; v->Y /= 2; v->Width /= 2; v->Height /= 2; if (k++ < 5) Log("чтение области %d %d %d %d", v->X, v->Y, v->Width, v->Height); } IDirect3DSurface9_Release(t); } return r; }
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **s = (void **)&d->lpVtbl->GetViewport; Log = log; base = (VP)*s; VirtualProtect(s, 4, PAGE_EXECUTE_READWRITE, &o); *s = Get; VirtualProtect(s, 4, o, &o); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
