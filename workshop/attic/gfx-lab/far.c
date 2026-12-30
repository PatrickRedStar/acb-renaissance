/* Разведчик далей: какие текстуры и шейдеры рисуют то, что дальше 70 м; каждое сочетание пишется один раз. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused; typedef IDirect3DDevice9 Dev; static void (*Log)(const char *, ...); static DWORD (WINAPI *HdKey)(void *);
typedef HRESULT (WINAPI *DIP)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT); static DIP base; static DWORD seen[4096]; static int ns, busy;
static float ab(float x) { return x < 0 ? -x : x; } static float sq(float x) { __asm__("fsqrt" : "+t"(x)); return x; }
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    DWORD ce; if (busy || t != D3DPT_TRIANGLELIST || ns >= 4000) return base(d, t, b, mi, nv, s, n); IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce); if (!ce) return base(d, t, b, mi, nv, s, n);
    IDirect3DPixelShader9 *ps = 0; IDirect3DVertexShader9 *vs = 0; IDirect3DDevice9_GetPixelShader(d, &ps); IDirect3DDevice9_GetVertexShader(d, &vs); if (ps) IDirect3DPixelShader9_Release(ps); if (vs) IDirect3DVertexShader9_Release(vs); if (!ps || !vs) return base(d, t, b, mi, nv, s, n);
    float w[12], e[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, w, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1); IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return base(d, t, b, mi, nv, s, n); IDirect3DVertexBuffer9_Release(vb);
    IDirect3DTexture9 *x[6]; DWORD k[6], h = (DWORD)ps ^ (DWORD)vs*31; UINT W[6]; for (int i = 0; i < 6; i++) { IDirect3DBaseTexture9 *q = 0; IDirect3DDevice9_GetTexture(d, i, &q); k[i] = 0; W[i] = 0; if (q) { k[i] = HdKey(q); if (IDirect3DBaseTexture9_GetType(q) == D3DRTYPE_TEXTURE) { D3DSURFACE_DESC z; IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)q, 0, &z); W[i] = z.Width; } IDirect3DBaseTexture9_Release(q); } h = h*16777619u ^ k[i] ^ W[i]; }
    float D = 0, p[3] = {0}; short *v; D3DVERTEXBUFFER_DESC vd; IDirect3DVertexBuffer9_GetDesc(vb, &vd); if (vd.Pool == D3DPOOL_MANAGED && !IDirect3DVertexBuffer9_Lock(vb, of + (b + mi + nv/2)*st, 8, (void **)&v, D3DLOCK_READONLY)) { float m = ab(v[3]*3.81481e-6f), l[3] = { v[0]*m, v[1]*m, v[2]*m }; IDirect3DVertexBuffer9_Unlock(vb); for (int i = 0; i < 3; i++) p[i] = w[4*i]*l[0] + w[4*i+1]*l[1] + w[4*i+2]*l[2] + w[4*i+3]; } else return base(d, t, b, mi, nv, s, n);
    float a = p[0] - e[0], c = p[1] - e[1]; D = sq(a*a + c*c); int far_ = D > 70; h = h*2 + far_; for (int i = 0; i < ns; i++) if (seen[i] == h) return base(d, t, b, mi, nv, s, n);
    seen[ns++] = h; if (far_) Log("даль: %d м ps %x vs %x тр %d шаг %d | %08x/%d %08x/%d %08x/%d %08x/%d", (int)D, ps, vs, n, st, k[0], W[0], k[1], W[1], k[2], W[2], k[3], W[3]);
    return base(d, t, b, mi, nv, s, n);
}
void WINAPI Attach(Dev *d, void *key, void *log) { DWORD o; void **slot = (void **)&d->lpVtbl->DrawIndexedPrimitive; Log = log; HdKey = key; base = (DIP)*slot; VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o); Log("даль: слушаю"); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { return TRUE; }
