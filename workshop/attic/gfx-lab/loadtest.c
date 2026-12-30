/* Подмена текстур слоем, как в игре: родные картинки в MANAGED, ждём, сверяем размер подмены и рисуем листами 10x6. */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused; static HANDLE out; static void P(const char *f, ...) { char b[500]; DWORD w; va_list a; va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(out, b, n, &w, 0); }
static IDirect3DTexture9 *t[4096]; static DWORD *H[4096];
#ifndef REP
#define REP 1
#endif
#ifndef WAIT
#define WAIT 500
#endif
static void mem(const char *s) { static BOOL (WINAPI *g)(MEMORYSTATUSEX *); MEMORYSTATUSEX m; m.dwLength = sizeof m; if (!g) g = (void *)GetProcAddress(LoadLibraryA("kernel32.dll"), "GlobalMemoryStatusEx"); g(&m); P("%s: занято адресов %d МБ из %d МБ", s, (int)((m.ullTotalVirtual - m.ullAvailVirtual) >> 20), (int)(m.ullTotalVirtual >> 20)); }
void start(void) {
    out = CreateFileA("out.txt", GENERIC_WRITE, 1, 0, 2, 0, 0); IDirect3D9 *(WINAPI *f)(UINT) = (void *)GetProcAddress(LoadLibraryA("d3d9.dll"), "Direct3DCreate9"); IDirect3D9 *o = f(32); HWND w = CreateWindowExA(0, "STATIC", "t", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 360, 0, 0, 0, 0);
    D3DPRESENT_PARAMETERS p = {0}; p.BackBufferWidth = 1500; p.BackBufferHeight = 1000; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.BackBufferCount = 1; p.SwapEffect = 1; p.hDeviceWindow = w; p.Windowed = 1; IDirect3DDevice9 *d = 0; HRESULT r = IDirect3D9_CreateDevice(o, 0, 1, w, 0x40, &p, &d); if (r) { P("устройство %x", r); ExitProcess(1); }
    DWORD g, z; HANDLE h = CreateFileA("load.bin", GENERIC_READ, 1, 0, 3, 0, 0); z = GetFileSize(h, 0); BYTE *b = HeapAlloc(GetProcessHeap(), 0, z); ReadFile(h, b, z, &g, 0); DWORD n = *(DWORD *)b, bad = 0, same = 0; b += 4; BYTE *b0 = b; DWORD n1 = n; n *= REP;
    for (DWORD i = 0; i < n; i++) { if (i % n1 == 0) b = b0; DWORD *q = H[i] = (DWORD *)b; b += 32; r = IDirect3DDevice9_CreateTexture(d, q[1], q[2], q[4], 0, q[3], D3DPOOL_MANAGED, &t[i], 0); if (r) { P("не создана %x", q[0]); ExitProcess(2); }
        D3DLOCKED_RECT l; IDirect3DTexture9_LockRect(t[i], 0, &l, 0, 0); int c = q[3] != D3DFMT_A8R8G8B8; DWORD rows = c ? (q[2] + 3)/4 : q[2], pb = q[5]/rows; for (DWORD y = 0; y < rows; y++) memcpy((BYTE *)l.pBits + y*l.Pitch, b + y*pb, pb); IDirect3DTexture9_UnlockRect(t[i], 0); b += q[5]; }
    mem("до подмены"); DWORD t0 = GetTickCount(), worst = 0; for (int k = 0; k < WAIT; k++) { DWORD a = GetTickCount(); MSG m; while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); IDirect3DDevice9_BeginScene(d); IDirect3DDevice9_EndScene(d); IDirect3DDevice9_Present(d, 0, 0, 0, 0); a = GetTickCount() - a; if (k > 5 && a > worst) worst = a; Sleep(4); }
    for (DWORD i = 0; i < n; i++) { IDirect3DBaseTexture9 *x = 0; D3DSURFACE_DESC s; IDirect3DDevice9_SetTexture(d, 0, (void *)t[i]); IDirect3DDevice9_GetTexture(d, 0, &x); if (!x) { bad++; continue; } IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)x, 0, &s); if (s.Width != H[i][6] || s.Height != H[i][7]) { if (bad++ < 12) P("%08x: %dx%d вместо %dx%d", H[i][0], s.Width, s.Height, H[i][6], H[i][7]); } else same++; IDirect3DBaseTexture9_Release(x); }
    mem("после подмены"); P("текстур %d, подменено верно %d, не так %d, самый долгий кадр %d мс, всего %d мс", n, same, bad, worst, GetTickCount() - t0);
#ifdef CYCLE   /* ушли из района и вернулись: игра отпускает всё и создаёт заново, подмена обязана встать из кэша без диска */
    for (int c = 0; c < CYCLE; c++) { for (DWORD i = 0; i < n; i++) IDirect3DTexture9_Release(t[i]); for (int k = 0; k < 5; k++) { IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_Present(d, 0, 0, 0, 0); } DWORD t1 = GetTickCount(); b = b0;
    for (DWORD i = 0; i < n; i++) { if (i % n1 == 0) b = b0; DWORD *q = H[i] = (DWORD *)b; b += 32; r = IDirect3DDevice9_CreateTexture(d, q[1], q[2], q[4], 0, q[3], D3DPOOL_MANAGED, &t[i], 0); if (r) { P("не создана %x", q[0]); ExitProcess(2); }
        D3DLOCKED_RECT l; IDirect3DTexture9_LockRect(t[i], 0, &l, 0, 0); int c = q[3] != D3DFMT_A8R8G8B8; DWORD rows = c ? (q[2] + 3)/4 : q[2], pb = q[5]/rows; for (DWORD y = 0; y < rows; y++) memcpy((BYTE *)l.pBits + y*l.Pitch, b + y*pb, pb); IDirect3DTexture9_UnlockRect(t[i], 0); b += q[5]; }
        DWORD t2 = GetTickCount(), now = 0; for (DWORD i = 0; i < n; i++) { IDirect3DBaseTexture9 *x = 0; D3DSURFACE_DESC s; IDirect3DDevice9_SetTexture(d, 0, (void *)t[i]); IDirect3DDevice9_GetTexture(d, 0, &x); IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)x, 0, &s); now += s.Width == H[i][6] && s.Height == H[i][7]; IDirect3DBaseTexture9_Release(x); }
        P("возврат %d: сразу на месте %d из %d, создание %d мс", c + 1, now, n, t2 - t1); if (now != n) bad++; for (int k = 0; k < 600; k++) IDirect3DDevice9_Present(d, 0, 0, 0, 0); mem("после возврата"); }
#endif
    IDirect3DSurface9 *rs, *sm; IDirect3DDevice9_CreateRenderTarget(d, 1500, 1000, D3DFMT_X8R8G8B8, 0, 0, 0, &rs, 0); IDirect3DDevice9_CreateOffscreenPlainSurface(d, 1500, 1000, D3DFMT_X8R8G8B8, 2, &sm, 0); HANDLE raw = CreateFileA("s.raw", GENERIC_WRITE, 0, 0, 2, 0, 0); IDirect3DDevice9_SetRenderTarget(d, 0, rs);
    IDirect3DDevice9_SetFVF(d, D3DFVF_XYZRHW | D3DFVF_TEX1); IDirect3DDevice9_SetRenderState(d, D3DRS_LIGHTING, 0); IDirect3DDevice9_SetRenderState(d, D3DRS_ZENABLE, 0); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, 1); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MINFILTER, 2); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAGFILTER, 2); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MIPFILTER, 2);
    for (DWORD s = 0; s*60 < n && s < 8; s++) { IDirect3DDevice9_BeginScene(d); IDirect3DDevice9_Clear(d, 0, 0, 1, 0xff500050, 1, 0); for (DWORD i = s*60; i < n && i < s*60 + 60; i++) { float X = (i%10)*150 - .5f, Y = i%60/10*150 - .5f, S = 146; struct { float x, y, z, w, u, v; } v[4] = { { X, Y, .5f, 1, 0, 0 }, { X + S, Y, .5f, 1, 1, 0 }, { X, Y + S, .5f, 1, 0, 1 }, { X + S, Y + S, .5f, 1, 1, 1 } }; IDirect3DDevice9_SetTexture(d, 0, (void *)t[i]); IDirect3DDevice9_DrawPrimitiveUP(d, 5, 2, v, sizeof *v); }
        IDirect3DDevice9_EndScene(d); IDirect3DDevice9_GetRenderTargetData(d, rs, sm); D3DLOCKED_RECT l; IDirect3DSurface9_LockRect(sm, &l, 0, D3DLOCK_READONLY); for (int y = 0; y < 1000; y++) WriteFile(raw, (BYTE *)l.pBits + y*l.Pitch, 6000, &g, 0); IDirect3DSurface9_UnlockRect(sm); }
    P(bad ? "провал" : "дожили"); ExitProcess(bad != 0); }
