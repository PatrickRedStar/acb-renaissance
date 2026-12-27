/* ---- наводка на резкость в заставках и в бою. Игра подмешивает копию кадра 640x360, размытую вместе с передним планом: вокруг резких веток и голов по небу идёт тёмная кайма, дальние дома как за матовым стеклом (кадр 27.12 18:37:43).
   Здесь на том же месте круглое размытие по глубине: gfx/ao/dofg.hlsl на половине экрана, dofc.hlsl собирает. Глубину резкости задаёт сама игра (c0, c1). Когда на экране карта и здоровье, размытие слабее: играть надо по резкой картинке. Без наводки (c0.y = c0.w = 0) остаётся dofCut ---- */
#ifndef DFR
#define DFR 18.f     /* радиус полного размытия в точках при высоте 1440 */
#endif
#ifndef DFH
#define DFH .35f     /* доля радиуса, когда идёт игра */
#endif
#define DFUI 12      /* столько рисований после наводки бывает только с картой и подсказками */
enum { dH, dG, dHs, dGs, dPG, dPC }; static UINT dfW, dfHh;
static int dfMake(Dev *d, UINT w, UINT h) {
    if (!dfR) { dfR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *dfR); if (!dfR) return 0; dfR->magic = 0x314F4147; dfR->dev = d; envPut("GFX_DF", dfR); }
    if (dfR->r[dPC] && dfW == w && dfHh == h) return 1; aoFree(dfR); void **r = (void **)dfR->r; HRESULT e = 0; dfW = w; dfHh = h;
    for (int i = 0; i < 2; i++) { e |= IDirect3DDevice9_CreateTexture(d, w/2, h/2, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) e |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[dHs + i]); }
    e |= IDirect3DDevice9_CreatePixelShader(d, DfG, (void *)&r[dPG]); e |= IDirect3DDevice9_CreatePixelShader(d, DfC, (void *)&r[dPC]); Log("наводка: %dx%d: %x", w/2, h/2, e); if (FAILED(e)) { aoFree(dfR); dfBad = 1; return 0; } return 1;
}
static void dofLog(DWORD h, const float *c) {      /* какие наводки задаёт игра: по ним подбираются DFR и DFH. Не чаще раза в секунду и только новые */
    static float p[8]; static int f = -99, n; if (n >= 90 || frameNo - f < 60) return; float q = 0; for (int i = 0; i < 7; i++) { float x = c[i] - p[i], a = c[i] < 0 ? -c[i] : c[i]; if (x < 0) x = -x; x /= a + .05f; if (x > q) q = x; } if (q < .3f) return;
    f = frameNo; n++; memcpy(p, c, 28); Log("наводка %08x: c0 %d %d %d %d см, c1 %d %d %d %%, рисований после %d, кадр %d", h, (int)(c[0]*100), (int)(c[1]*100), (int)(c[2]*100), (int)(c[3]*100), (int)(c[4]*100), (int)(c[5]*100), (int)(c[6]*100), uiLast, frameNo);
}
static int dof(Dev *d, DWORD h, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s, HRESULT *res) {   /* вместо прохода bb35ca11 (da125f71 — то же, ход по квадрату): s0 кадр, s1 копия игры, s2 глубина, c2 её перевод в метры и четырёхугольник — от игры */
    float c[12], old[16]; IDirect3DDevice9_GetPixelShaderConstantF(d, 0, c, 3); uiF = frameNo; if ((c[1] <= .01f && c[3] <= .01f) || frameNo - eagleFr < 3) return 0; dofLog(h, c); if (dfBad || LB(57)) return 0;
    float k = uiLast > DFUI ? LV(57, DFH) : 1, a = c[1] + c[3], b = c[1] - c[3], m = c[4]; static float ks = 1; ks += (k - ks)*.12f; if (c[5] > m) m = c[5]; if (c[6] > m) m = c[6]; IDirect3DBaseTexture9 *o[3] = { 0 }; D3DSURFACE_DESC e = { 0 }; IDirect3DSurface9 *rt = 0, *ds = 0, *sc = 0; IDirect3DPixelShader9 *ps = 0; D3DVIEWPORT9 vp; RECT cr; DWORD q[7], sv[3][9]; int ok = 0;
    IDirect3DDevice9_GetRenderTarget(d, 0, &rt); for (int i = 0; i < 3; i++) IDirect3DDevice9_GetTexture(d, i, &o[i]); if (rt) IDirect3DSurface9_GetDesc(rt, &e);
    if (rt && o[0] && o[2] && IDirect3DBaseTexture9_GetType(o[0]) == D3DRTYPE_TEXTURE && !IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)o[0], 0, &sc) && e.Width >= 640 && dfMake(d, e.Width, e.Height) && !baseSR(d, sc, 0, (void *)dfR->r[dHs], 0, D3DTEXF_LINEAR)) ok = 1;
    if (ok) { static const DWORD Q[][2] = { { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 } };
        float R = DFR*e.Height/1440*ks, g[16] = { 1.f/e.Width, 1.f/e.Height, R, h == 0xda125f71, (float)(dfW/2), (float)(dfHh/2), 1.f/(dfW/2), 1.f/(dfHh/2), a, 1/(c[2] - a > .01f ? c[2] - a : .01f), b, -1/(b - c[0] > .01f ? b - c[0] : .01f), c[5], c[6] - c[5], c[4] - c[5], 0 };
        IDirect3DDevice9_GetDepthStencilSurface(d, &ds); IDirect3DDevice9_GetViewport(d, &vp); IDirect3DDevice9_GetScissorRect(d, &cr); IDirect3DDevice9_GetPixelShader(d, &ps); IDirect3DDevice9_GetPixelShaderConstantF(d, 200, old, 4); for (int i = 0; i < 3; i++) { for (UINT j = 1; j < 9; j++) IDirect3DDevice9_GetSamplerState(d, i, j, &sv[i][j]); IDirect3DDevice9_GetSamplerState(d, i, D3DSAMP_SRGBTEXTURE, &sv[i][0]); }
        for (int i = 0; i < 7; i++) { IDirect3DDevice9_GetRenderState(d, Q[i][0], &q[i]); IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); } IDirect3DDevice9_SetPixelShaderConstantF(d, 200, g, 4); IDirect3DDevice9_SetDepthStencilSurface(d, 0);
        giTex(d, 1, 0, 0); giTex(d, 2, o[2], 0); giTex(d, 0, dfR->r[dH], 1); ok = !IDirect3DDevice9_SetRenderTarget(d, 0, (void *)dfR->r[dGs]); IDirect3DDevice9_SetPixelShader(d, (void *)dfR->r[dPG]); if (ok) ok = !baseU(d, t, n, v, s);
        giTex(d, 0, o[0], 0); IDirect3DDevice9_SetRenderTarget(d, 0, rt); giTex(d, 1, dfR->r[dG], 0); IDirect3DDevice9_SetPixelShader(d, (void *)dfR->r[dPC]); if (ok) ok = !(*res = baseU(d, t, n, v, s));
        IDirect3DDevice9_SetDepthStencilSurface(d, ds); IDirect3DDevice9_SetViewport(d, &vp); IDirect3DDevice9_SetScissorRect(d, &cr); IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 200, old, 4); for (int i = 0; i < 7; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], q[i]);
        for (int i = 0; i < 3; i++) { IDirect3DDevice9_SetTexture(d, i, o[i]); for (UINT j = 1; j < 9; j++) IDirect3DDevice9_SetSamplerState(d, i, j, sv[i][j]); IDirect3DDevice9_SetSamplerState(d, i, D3DSAMP_SRGBTEXTURE, sv[i][0]); } }
    for (int i = 0; i < 3; i++) if (o[i]) IDirect3DBaseTexture9_Release(o[i]); if (sc) IDirect3DSurface9_Release(sc); if (ps) IDirect3DPixelShader9_Release(ps); if (ds) IDirect3DSurface9_Release(ds); if (rt) IDirect3DSurface9_Release(rt); return ok;
}
