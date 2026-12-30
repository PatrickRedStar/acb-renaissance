/* Разведчик персонажей: что рисуется с костями (BLENDWEIGHT/INDICES) ближе 12 м; каждое сочетание один раз. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused; typedef IDirect3DDevice9 Dev; static void (*Log)(const char *, ...); static DWORD (WINAPI *HdKey)(void *);
typedef HRESULT (WINAPI *DIP)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT); static DIP base; static DWORD seen[600]; static int ns;
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    IDirect3DVertexDeclaration9 *vd = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &vd) || !vd) return base(d, t, b, mi, nv, s, n); D3DVERTEXELEMENT9 e[33]; UINT ne = 33; HRESULT r = IDirect3DVertexDeclaration9_GetDeclaration(vd, e, &ne); IDirect3DVertexDeclaration9_Release(vd); int bi = 0; if (r) ne = 0; for (UINT i = 0; i < ne; i++) if (e[i].Stream != 0xFF && e[i].Usage == 2) bi = 1; if (!bi) return base(d, t, b, mi, nv, s, n);
    IDirect3DVertexShader9 *vs = 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetVertexShader(d, &vs); IDirect3DDevice9_GetPixelShader(d, &ps); if (vs) IDirect3DVertexShader9_Release(vs); if (ps) IDirect3DPixelShader9_Release(ps);
    DWORD k[4], h = (DWORD)vs*31 ^ n*2654435761u ^ (DWORD)ps*7; for (int i = 0; i < 4; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); k[i] = x ? HdKey(x) : 0; if (x) IDirect3DBaseTexture9_Release(x); h = h*16777619u ^ k[i]; }
    /* сетка, индексы и кости причёсок, хвоста и плаща — в файл, один раз на вид */
    { static const DWORD W[] = { 0x6007c3b2, 0x8165cea5, 0x07f99439 }; static int done[3]; DWORD ce; for (int w = 0; w < 3; w++) if (!done[w] && (k[1] == W[w] || k[2] == W[w]) && !IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce) && ce) {
        IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); IDirect3DDevice9_GetIndices(d, &ib); void *v, *x; D3DINDEXBUFFER_DESC id; if (vb && ib) { IDirect3DIndexBuffer9_GetDesc(ib, &id);
        if (id.Format == D3DFMT_INDEX16 && !IDirect3DVertexBuffer9_Lock(vb, of + (b + mi)*st, nv*st, &v, D3DLOCK_READONLY)) { if (!IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, &x, D3DLOCK_READONLY)) { static float c[136*4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 120, c, 136); char q[] = "skin_0.bin"; q[5] += w; DWORD g, hd[5] = { nv, st, n, ne, mi }; HANDLE f = CreateFileA(q, GENERIC_WRITE, 0, 0, 2, 0, 0);
            WriteFile(f, hd, 20, &g, 0); WriteFile(f, e, ne*8, &g, 0); WriteFile(f, v, nv*st, &g, 0); WriteFile(f, x, n*6, &g, 0); WriteFile(f, c, sizeof c, &g, 0); CloseHandle(f); done[w] = 1; Log("кожа: снято %08x верш %d", W[w], nv); IDirect3DIndexBuffer9_Unlock(ib); } IDirect3DVertexBuffer9_Unlock(vb); } }
        if (vb) IDirect3DVertexBuffer9_Release(vb); if (ib) IDirect3DIndexBuffer9_Release(ib); } }
    if (ns >= 600) return base(d, t, b, mi, nv, s, n);
    for (int i = 0; i < ns; i++) if (seen[i] == h) return base(d, t, b, mi, nv, s, n); float m[12], ey[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, m, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (vb) IDirect3DVertexBuffer9_Release(vb);
    seen[ns++] = h; float x = m[3] - ey[0], y = m[7] - ey[1]; if (x*x + y*y < 60) { DWORD ce, bl; IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce); IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl); Log("кожа: vs %x ps %x тр %d верш %d (с %d) шаг %d цвет %x смеш %d | %08x %08x %08x %08x | дм %d %d %d", vs, ps, n, nv, b + mi, st, ce, bl, k[0], k[1], k[2], k[3], (int)(x*10), (int)(y*10), (int)((m[11] - ey[2])*10)); }
    return base(d, t, b, mi, nv, s, n);
}
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **slot = (void **)&d->lpVtbl->DrawIndexedPrimitive; Log = log; HdKey = key; base = (DIP)*slot; VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o); Log("кожа: слушаю"); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
