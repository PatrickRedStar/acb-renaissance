/* Мигание листвы без игры: настоящая текстура листьев, MSAA 4x, сдвиги и наезд на доли пикселя. Белое на чёрном = доля пикселя под листом.
   Режимы: 0 альфа-тест (как в игре), 1 A2C с сырой прозрачностью, 2 A2C с крутым краем, 3 A2C при прежнем пороге. */
#define DllMain DM
#include "blades.c"
#undef DllMain
static HANDLE out; static void Pr(const char *f, ...) { char b[700]; DWORD w; va_list a; va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(out, b, n, &w, 0); }
static void *rd(const char *n, DWORD *z) { DWORD g; HANDLE f = CreateFileA(n, GENERIC_READ, 1, 0, 3, 0, 0); if (f == INVALID_HANDLE_VALUE) { Pr("нет %s", n); ExitProcess(2); } *z = GetFileSize(f, 0); void *b = HeapAlloc(GetProcessHeap(), 0, *z); ReadFile(f, b, *z, &g, 0); CloseHandle(f); return b; }
static IDirect3DTexture9 *tex(Dev *d, DWORD key) { char q[60]; wsprintfA(q, "gfx_hd\\%08x.tex", key); DWORD z, *h = rd(q, &z), w = h[1], g = h[2]; BYTE *b = (BYTE *)(h + 5); IDirect3DTexture9 *t = 0; if (IDirect3DDevice9_CreateTexture(d, w, g, h[4], 0, h[3], 1, &t, 0)) ExitProcess(3);
    UINT bs = h[3] == D3DFMT_DXT1 ? 8 : 16; for (DWORD i = 0; i < h[4]; i++) { D3DLOCKED_RECT l; IDirect3DTexture9_LockRect(t, i, &l, 0, 0); UINT bw = (w + 3)/4, bh = (g + 3)/4; for (UINT y = 0; y < bh; y++) { memcpy((BYTE *)l.pBits + y*l.Pitch, b, bw*bs); b += bw*bs; } IDirect3DTexture9_UnlockRect(t, i); if (w > 1) w /= 2; if (g > 1) g /= 2; } return t; }
#ifndef REF
#define REF 128
#endif
#define NF 16
void start(void) {
    out = CreateFileA("out.txt", GENERIC_WRITE, 1, 0, 2, 0, 0); IDirect3D9 *(WINAPI *f)(UINT) = (void *)GetProcAddress(LoadLibraryA("d3d9.dll"), "Direct3DCreate9"); IDirect3D9 *o = f(32); HWND w = CreateWindowExA(0, "STATIC", "t", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 360, 0, 0, 0, 0);
    D3DPRESENT_PARAMETERS p = {0}; p.BackBufferWidth = 640; p.BackBufferHeight = 360; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.BackBufferCount = 1; p.SwapEffect = 1; p.hDeviceWindow = w; p.Windowed = 1; Dev *d = 0; HRESULT r = IDirect3D9_CreateDevice(o, 0, 1, w, 0x40, &p, &d); if (r) { Pr("устройство %x", r); ExitProcess(1); }
    IDirect3DSurface9 *ms, *rs, *sy; r = IDirect3DDevice9_CreateRenderTarget(d, 512, 512, D3DFMT_A8R8G8B8, 4, 0, 0, &ms, 0); r |= IDirect3DDevice9_CreateRenderTarget(d, 512, 512, D3DFMT_A8R8G8B8, 0, 0, 0, &rs, 0); r |= IDirect3DDevice9_CreateOffscreenPlainSurface(d, 512, 512, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sy, 0); Pr("цели %x", r);
    IDirect3DTexture9 *t = tex(d, KEYB); HANDLE raw = CreateFileA("s.raw", GENERIC_WRITE, 0, 0, 2, 0, 0); IDirect3DDevice9_SetRenderTarget(d, 0, ms); IDirect3DDevice9_SetTexture(d, 0, (void *)t); IDirect3DDevice9_SetFVF(d, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    IDirect3DDevice9_SetRenderState(d, D3DRS_LIGHTING, 0); IDirect3DDevice9_SetRenderState(d, D3DRS_ZENABLE, 0); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, 1); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MINFILTER, 3); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAXANISOTROPY, 16); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAGFILTER, 2); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MIPFILTER, 2);
    IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHATESTENABLE, 1); IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    for (int m = 0; m < 4; m++) for (int k = 0; k < NF; k++) for (int j = 0; j < (m ? 1 : 5); j++) {   /* в режиме 0 ещё четыре подсдвига: из них получается эталон */
        IDirect3DDevice9_SetRenderState(d, D3DRS_ADAPTIVETESS_Y, m ? MAKEFOURCC('A','T','O','C') : 0); IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHAREF, m == 1 || m == 2 ? 1 : REF); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_ALPHAOP, m == 2 ? D3DTOP_ADDSIGNED2X : D3DTOP_SELECTARG1); IDirect3DDevice9_SetRenderState(d, D3DRS_TEXTUREFACTOR, (DWORD)(191 - REF) << 24);
        IDirect3DDevice9_BeginScene(d); IDirect3DDevice9_Clear(d, 0, 0, 1, 0, 1, 0);
        static const float Z[4] = { 256, 128, 64, 32 }; for (int q = 0; q < 4; q++) { float s = Z[q]*(1 - .002f*k), ox = (q & 1)*256 + k*.19f + (j ? (j - 1 & 1)*.125f - .0625f + ((j - 1) >> 1)*.03f : 0), oy = (q >> 1)*256 + k*.07f + (j ? ((j - 1) >> 1)*.125f - .0625f : 0); int c = 256/(int)Z[q];
            for (int y = 0; y < c; y++) for (int x = 0; x < c; x++) { float X = ox + x*s - .5f, Y = oy + y*s - .5f; struct { float x, y, z, w; DWORD c; float u, v; } v[4] = { { X, Y, .5f, 1, ~0u, 0, 0 }, { X + s, Y, .5f, 1, ~0u, 1, 0 }, { X, Y + s, .5f, 1, ~0u, 0, 1 }, { X + s, Y + s, .5f, 1, ~0u, 1, 1 } }; IDirect3DDevice9_DrawPrimitiveUP(d, 5, 2, v, sizeof *v); } }
        IDirect3DDevice9_EndScene(d); IDirect3DDevice9_StretchRect(d, ms, 0, rs, 0, 0); IDirect3DDevice9_GetRenderTargetData(d, rs, sy); D3DLOCKED_RECT l; DWORD g; if (IDirect3DSurface9_LockRect(sy, &l, 0, D3DLOCK_READONLY)) { Pr("нет кадра"); ExitProcess(4); } for (int y = 0; y < 512; y++) WriteFile(raw, (BYTE *)l.pBits + y*l.Pitch, 2048, &g, 0); IDirect3DSurface9_UnlockRect(sy); }
    CloseHandle(raw); Pr("дожили"); ExitProcess(0);
}
