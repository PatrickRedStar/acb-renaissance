/* ---- причёски в карту глубины. Полупрозрачные волосы игра рисует в конце и в глубину (s8) не пишет, поэтому размытие дали считает их частью фона: край головы мутный, сквозь него видно стену.
   Шейдеры персонажей сами выдают z/w вторым выходом, поэтому рисуем ту же сетку ещё раз: oC0 закрыт, oC1 — карта глубины, порог прозрачности — половина. ---- */
static IDirect3DSurface9 *hzRT, *hzDS; static int hzF = -9, hzN;
static float hzP[4];
/* В основном проходе softPre обращается к поверхности после снятия её с устройства.
   Держим пару до Present, Reset или отключения модуля. */
static void hzForget(void) {
    DROP(hzRT); DROP(hzDS); hzRT = hzDS = 0; hzF = -9;
}
static void hzNote(Dev *d, IDirect3DSurface9 *rt) {
    IDirect3DSurface9 *ds = 0;
    if (IDirect3DDevice9_GetDepthStencilSurface(d, &ds) || !ds) return;
    if (hzF == frameNo && rt == hzRT && ds == hzDS) { IDirect3DSurface9_Release(ds); return; }
    hzForget();
    if (!aoProjection(d, hzP)) { IDirect3DSurface9_Release(ds); return; }
    IDirect3DSurface9_AddRef(rt); hzRT = rt; hzDS = ds; hzF = frameNo;
}
static void hairZ(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    DWORD v = 0, w = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &v); if (!v || hzF != frameNo || aoF != frameNo || !aoR || !aoR->r[aCs]) return;
    IDirect3DDevice9_GetRenderState(d, D3DRS_SRCBLEND, &v); IDirect3DDevice9_GetRenderState(d, D3DRS_DESTBLEND, &w); if (v != D3DBLEND_SRCALPHA || w != D3DBLEND_INVSRCALPHA || !skinDecl(d)) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; IDirect3DPixelShader9_Release(ps); if (!(samples(ps) & 0x10000)) return;
    IDirect3DBaseTexture9 *t = 0; IDirect3DSurface9 *z = 0, *rt = 0, *ds = 0; IDirect3DDevice9_GetTexture(d, 8, &t); if (t && IDirect3DBaseTexture9_GetType(t) == D3DRTYPE_TEXTURE) IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)t, 0, &z); IDirect3DDevice9_GetRenderTarget(d, 0, &rt); IDirect3DDevice9_GetDepthStencilSurface(d, &ds);
    if (z && z == hzRT && rt == aoRT) {
        static const DWORD Q[][2] = { { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 1 }, { D3DRS_ALPHAREF, 128 }, { D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL }, { D3DRS_COLORWRITEENABLE, 0 }, { D3DRS_COLORWRITEENABLE1, 15 }, { D3DRS_ZENABLE, 1 }, { D3DRS_ZWRITEENABLE, 1 }, { D3DRS_ZFUNC, D3DCMP_LESSEQUAL }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 } }; enum { NQ = sizeof Q/8 };
        DWORD o[NQ]; D3DVIEWPORT9 vp; RECT sc; int b0 = busy; busy = 1; IDirect3DDevice9_GetViewport(d, &vp); IDirect3DDevice9_GetScissorRect(d, &sc); for (int i = 0; i < NQ; i++) { IDirect3DDevice9_GetRenderState(d, Q[i][0], &o[i]); IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); }
        IDirect3DDevice9_SetTexture(d, 8, 0); IDirect3DDevice9_SetRenderTarget(d, 0, (IDirect3DSurface9 *)aoR->r[aCs]); IDirect3DDevice9_SetRenderTarget(d, 1, z); IDirect3DDevice9_SetDepthStencilSurface(d, hzDS); IDirect3DDevice9_SetViewport(d, &vp);
        base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
        IDirect3DDevice9_SetRenderTarget(d, 1, 0); IDirect3DDevice9_SetRenderTarget(d, 0, rt); IDirect3DDevice9_SetDepthStencilSurface(d, ds); IDirect3DDevice9_SetTexture(d, 8, t); for (int i = 0; i < NQ; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], o[i]); IDirect3DDevice9_SetViewport(d, &vp); IDirect3DDevice9_SetScissorRect(d, &sc); busy = b0;
        if (!hzN++) Log("волосы в глубину: первая причёска, треугольников %d", n);
    }
    if (z) IDirect3DSurface9_Release(z); if (t) IDirect3DBaseTexture9_Release(t); if (rt) IDirect3DSurface9_Release(rt); if (ds) IDirect3DSurface9_Release(ds);
}
