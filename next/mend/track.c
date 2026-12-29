/* effects-3: a water mesh that cannot be tracked must not keep the others from being tracked. */
#include "fake.h"
enum { D3DRS_ALPHABLENDENABLE, D3DFMT_INDEX16, D3DLOCK_READONLY, D3DLOCK_NOOVERWRITE }; typedef struct { int Format; } D3DINDEXBUFFER_DESC; typedef struct { void *dc; int p; } Bdc;
typedef struct { Obj *v; Bdc *q; } Dev; static Obj ps_ = { 9 }; static int kindNow = 2;
static Bdc *bushDecl(Dev *d) { return d->q; } static DWORD samples(void *p) { return 7; } static int wetOf(const DWORD *k, DWORD u) { return kindNow; }
#define IDirect3DDevice9_GetPixelShader(d, o) (IUnknown_AddRef(*(o) = &ps_), 0)
#define IDirect3DDevice9_GetRenderState(d, s, v) (*(v) = 1, 0)
#define IDirect3DDevice9_GetVertexShaderConstantF(d, i, w, n) (memset(w, 0, 48), 0)
#define IDirect3DDevice9_GetIndices(d, o) (*(o) = 0)
#define IDirect3DIndexBuffer9_GetDesc(b, e) 0
#define IDirect3DIndexBuffer9_Lock(b, o, n, p, f) 1
#define IDirect3DIndexBuffer9_Unlock(b) 0
#define IDirect3DVertexBuffer9_Unlock(b) 0
static int locks; static HRESULT IDirect3DVertexBuffer9_Lock(Obj *v, UINT o, UINT n, void **p, DWORD f) { *p = v->data + o; locks++; return 0; }
static HRESULT IDirect3DDevice9_GetStreamSource(Dev *d, int k, Obj **v, UINT *o, UINT *s) { IUnknown_AddRef(*v = d->v); *o = 0; *s = 24; return 0; }
#include "cut.h"
int main(void) { Bdc good = { 0, 0 }, bad = { 0, -1 }; Dev blocker = { newObj(4096), &bad }, a = { newObj(4096), &good }, b = { newObj(4096), &good }; DWORD key[4] = { 0 };
    for (frameNo = 1; frameNo < 6; frameNo++) { wetSkip(&blocker, key, 0, 0, 0, 20); CHECK(!wpCur); locks = 0; wetSkip(&a, key, 0, 0, 0, 20); CHECK(wpCur); wetSkip(&b, key, 0, 0, 0, 20); CHECK(!wpCur == (frameNo == 1)); CHECK(locks <= 1); }      /* still one new mesh a frame */
    return 0; }
