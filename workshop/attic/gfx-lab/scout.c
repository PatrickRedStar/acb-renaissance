/* Разведчик: печатает текстуру облаков (s14) и константы полноэкранных проходов, когда они заметно меняются; новый полноэкранный шейдер -> запись кадра. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused; typedef IDirect3DDevice9 Dev; static void (*Log)(const char *, ...); static char dir[MAX_PATH];
typedef HRESULT (WINAPI *DP)(Dev *, D3DPRIMITIVETYPE, UINT, const void *, UINT); static void *lut[16]; static int nl; static DP base; static int cloud, dumps; static DWORD t0;
static struct { void *ps; float c[40]; DWORD t; int n; } P[96]; static int np;
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s) {
    if (n <= 2) { IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); float c[40]; IDirect3DDevice9_GetPixelShaderConstantF(d, 0, c, 10); int i = 0; while (i < np && P[i].ps != ps) i++; DWORD now = GetTickCount();
        if (i == np && np < 96) { np++; P[i].ps = ps; Log("проход: новый шейдер %x", ps); if (now - t0 > 20000 && dumps < 4) { char p[MAX_PATH+16]; int k = 0; const char *q = "gfx_dump"; while (dir[k]) { p[k] = dir[k]; k++; } while ((p[k++] = *q++)) {} HANDLE f = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); dumps++; Log("проход: пишу кадр"); } } }
        if (i < 96 && P[i].n < 12 && now - P[i].t > 1500) { float m = 0; for (int j = 0; j < 40; j++) { float e = c[j] - P[i].c[j], a = c[j] < 0 ? -c[j] : c[j]; if (e < 0) e = -e; if (e > .1f && e > .3f*a && e > m) m = e; }
            if (m > 0 || !P[i].n) { P[i].n++; P[i].t = now; memcpy(P[i].c, c, sizeof c); for (int j = 0; j < 10; j++) Log("  %x c%d %d %d %d %d (/1000)", ps, j, (int)(c[4*j]*1000), (int)(c[4*j+1]*1000), (int)(c[4*j+2]*1000), (int)(c[4*j+3]*1000)); } } } }
    if (n <= 2) { IDirect3DBaseTexture9 *x = 0; static int k, prev = -1, dark; IDirect3DDevice9_GetTexture(d, 1, &x); if (x) { if (IDirect3DBaseTexture9_GetType(x) == D3DRTYPE_VOLUMETEXTURE && ++k % 15 == 0) { D3DLOCKED_BOX b; if (!IDirect3DVolumeTexture9_LockBox((IDirect3DVolumeTexture9 *)x, 0, &b, 0, D3DLOCK_READONLY)) { int m = 0; for (int i = 2; i < 16; i += 4) { DWORD c = *(DWORD *)((BYTE *)b.pBits + i*b.SlicePitch + i*b.RowPitch + 4*i); m += (c & 255) + (c >> 8 & 255) + (c >> 16 & 255); } IDirect3DVolumeTexture9_UnlockBox((IDirect3DVolumeTexture9 *)x, 0); m /= 12; int e = m - prev; if (e > 8 || e < -8) { prev = m; Log("палитра: средняя яркость %d", m); (void)dark; } } } IDirect3DBaseTexture9_Release(x); } }
    return base(d, t, n, v, s);
}
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **slot = (void **)&d->lpVtbl->DrawPrimitiveUP; Log = log; base = (DP)*slot; t0 = GetTickCount(); VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o); Log("разведчик включён"); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) { int n = GetModuleFileNameA(h, dir, MAX_PATH); while (n && dir[n-1] != '\\') n--; dir[n] = 0; } return TRUE; }
