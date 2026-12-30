/* Разведчик: формат вершин и буферы участков земли с травой. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
int _fltused; typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *DIP)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT); static DIP base; static DWORD (WINAPI *HdKey)(void *); static void (*Log)(const char *, ...); static int cnt; static void *seen[40];
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    HRESULT r = base(d, t, b, mi, nv, s, n); if (cnt >= 12) return r; IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 3, &x); if (!x) return r; DWORD k = HdKey(x); IDirect3DBaseTexture9_Release(x); if (k != 0xc09da60f) return r;
    IDirect3DVertexBuffer9 *v = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &v, &of, &st); if (!v) return r; for (int i = 0; i < cnt; i++) if (seen[i] == (void *)((DWORD)v + s + b)) { IDirect3DVertexBuffer9_Release(v); return r; } seen[cnt++] = (void *)((DWORD)v + s + b);
    D3DVERTEXBUFFER_DESC q; IDirect3DVertexBuffer9_GetDesc(v, &q); IDirect3DIndexBuffer9 *ix = 0; IDirect3DDevice9_GetIndices(d, &ix); D3DINDEXBUFFER_DESC iq; IDirect3DIndexBuffer9_GetDesc(ix, &iq); IDirect3DVertexDeclaration9 *vd = 0; IDirect3DDevice9_GetVertexDeclaration(d, &vd); D3DVERTEXELEMENT9 e[65]; UINT ne = 65; IDirect3DVertexDeclaration9_GetDeclaration(vd, e, &ne); DWORD z, z2; UINT fr0; IDirect3DDevice9_GetStreamSourceFreq(d, 0, &fr0);
    Log("участок: тип %d base %d min %d nv %d start %d n %d | vb %x разм %d usage %x пул %d смещ %d шаг %d freq %x | ib разм %d fmt %d usage %x пул %d", t, b, mi, nv, s, n, v, q.Size, q.Usage, q.Pool, of, st, fr0, iq.Size, iq.Format, iq.Usage, iq.Pool);
    if (cnt == 1) for (UINT i = 0; i < ne && e[i].Stream != 255; i++) Log("  поток %d смещ %d тип %d usage %d/%d", e[i].Stream, e[i].Offset, e[i].Type, e[i].Usage, e[i].UsageIndex);
    DWORD *p; HRESULT h = IDirect3DVertexBuffer9_Lock(v, of + (b + mi)*st, 4*st, (void **)&p, D3DLOCK_READONLY); if (!h) { for (int j = 0; j < 3; j++) { DWORD *w = (DWORD *)((BYTE *)p + j*st); Log("  в%d %08x %08x %08x %08x %08x %08x %08x %08x", j, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]); if (st > 32) Log("     %08x %08x %08x %08x", w[8], w[9], w[10], w[11]); } IDirect3DVertexBuffer9_Unlock(v); } else Log("  замок vb %x", h);
    h = IDirect3DIndexBuffer9_Lock(ix, 0, 0, (void **)&p, D3DLOCK_READONLY); if (!h) { WORD *w = (WORD *)p + s; Log("  индексы %d %d %d %d %d %d %d %d %d", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]); IDirect3DIndexBuffer9_Unlock(ix); } else Log("  замок ib %x", h);
    float c[48]; IDirect3DDevice9_GetVertexShaderConstantF(d, 0, c, 12); for (int i = 8; i < 12; i++) Log("  c%d %d %d %d %d /1000", i, (int)(c[4*i]*1000), (int)(c[4*i+1]*1000), (int)(c[4*i+2]*1000), (int)(c[4*i+3]*1000)); float g[32]; IDirect3DDevice9_GetVertexShaderConstantF(d, 12, g, 8); (void)g; (void)z; (void)z2;
    IDirect3DVertexDeclaration9_Release(vd); IDirect3DIndexBuffer9_Release(ix); IDirect3DVertexBuffer9_Release(v); return r;
}
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **slot = (void **)&d->lpVtbl->DrawIndexedPrimitive; HdKey = key; Log = log; base = (DIP)*slot; VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
