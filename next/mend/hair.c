/* effects-5: after the hair's depth pass both targets are what the game had bound. */
#define DWORD_T unsigned
#include "fake.h"
enum { aCs, D3DRTYPE_TEXTURE = 3, D3DBLEND_SRCALPHA = 5, D3DBLEND_INVSRCALPHA, D3DCMP_GREATEREQUAL, D3DCMP_LESSEQUAL, D3DPT_TRIANGLELIST, D3DRS_ALPHABLENDENABLE = 0, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DRS_STENCILENABLE, D3DRS_SCISSORTESTENABLE, D3DRS_SRGBWRITEENABLE };
typedef int Dev, D3DVIEWPORT9, RECT; static struct { void *r[4]; } box, *aoR = &box; static int hzF, aoF, busy, hzN, drawn; static DWORD rs[32]; static Obj *hzRT, *hzDS, *aoRT, *rt_[2], *ds_, *tex, ps_ = { 9 };
#define DROP(x) do { if (x) IUnknown_Release((IUnknown *)(x)); } while (0)
static int skinDecl(Dev *d) { return 1; } static DWORD samples(void *p) { return 0x10000; }
static HRESULT get(Obj **o, Obj *v) { if (!v) return -1; IUnknown_AddRef(*o = v); return 0; }
#define IDirect3DDevice9_GetRenderState(d, s, v) (*(v) = rs[s], 0)
#define IDirect3DDevice9_SetRenderState(d, s, v) (rs[s] = (v), 0)
#define IDirect3DDevice9_GetPixelShader(d, o) get(o, &ps_)
#define IDirect3DDevice9_GetTexture(d, i, o) get(o, tex)
#define IDirect3DDevice9_SetTexture(d, i, o) 0
#define IDirect3DBaseTexture9_GetType(t) D3DRTYPE_TEXTURE
#define IDirect3DTexture9_GetSurfaceLevel(t, l, o) get(o, hzRT)
#define IDirect3DDevice9_GetRenderTarget(d, i, o) get(o, rt_[i])
#define IDirect3DDevice9_SetRenderTarget(d, i, s) (rt_[i] = (s), 0)
#define IDirect3DDevice9_GetDepthStencilSurface(d, o) get(o, ds_)
#define IDirect3DDevice9_SetDepthStencilSurface(d, s) (ds_ = (s), 0)
#define IDirect3DDevice9_GetViewport(d, v) 0
#define IDirect3DDevice9_SetViewport(d, v) 0
#define IDirect3DDevice9_GetScissorRect(d, v) 0
#define IDirect3DDevice9_SetScissorRect(d, v) 0
static HRESULT base(Dev *d, int t, INT b, UINT mi, UINT nv, UINT s, UINT n) { CHECK(rt_[1] == hzRT && rt_[0] == box.r[0]); drawn++; return 0; }
#include "cut.h"
int main(void) { Dev d = 0; box.r[0] = newObj(0); hzRT = newObj(0); hzDS = newObj(0); aoRT = newObj(0); tex = newObj(0); Obj *own = newObj(0), *depth = newObj(0); rs[0] = 1; rs[1] = D3DBLEND_SRCALPHA; rs[2] = D3DBLEND_INVSRCALPHA;
    for (int i = 0; i < 2; i++) { rt_[0] = aoRT; rt_[1] = i ? own : 0; ds_ = depth; hairZ(&d, 0, 0, 9, 0, 3); CHECK(drawn == i + 1); CHECK(rt_[0] == aoRT && ds_ == depth); CHECK(rt_[1] == (i ? own : 0)); }
    CHECK(own->refs == 1 && aoRT->refs == 1 && hzRT->refs == 1 && depth->refs == 1); return 0; }
