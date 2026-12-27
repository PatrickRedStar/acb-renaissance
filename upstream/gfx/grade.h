/* ---- цвет: жёлтая пелена поверх всего кадра (27.12: 81–97 % точек одного тона, тени желтят как свет). Игра накладывает цветовую таблицу одним рисованием на весь экран; тем же рисованием меряем средний оттенок (8x8, потом одно число, сглаженное по времени) и кладём таблицу вместе с поправкой. Шейдеры gfx/ao/grma, grmb, grade.hlsl, числа ai_textures/grade.py ---- */
#ifndef GRK
#define GRK .89f      /* сила: 0 — как в игре */
#endif
#ifndef GRSKY
#define GRSKY .9f     /* бурому небу игры — свой тон; объёмным облакам не нужен */
#endif
enum { cA, cB0, cB1, cAs, cB0s, cB1s, cPA, cPB, cPF }; static int cgB;
static int cgMake(Dev *d) {
    if (!cgR) { cgR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *cgR); if (!cgR) return 0; cgR->magic = 0x314F4147; cgR->dev = d; envPut("GFX_CG", cgR); }
    if (cgR->r[cPF]) return 1; void **r = (void **)cgR->r; HRESULT h = 0;
    for (int i = 0; i < 3; i++) { UINT q = i ? 1 : 8; h |= IDirect3DDevice9_CreateTexture(d, q, q, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) { h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[cAs + i]); IDirect3DDevice9_ColorFill(d, (void *)r[cAs + i], 0, 0); } }
    h |= IDirect3DDevice9_CreatePixelShader(d, GrMa, (void *)&r[cPA]); h |= IDirect3DDevice9_CreatePixelShader(d, GrMb, (void *)&r[cPB]); h |= IDirect3DDevice9_CreatePixelShader(d, GrPs, (void *)&r[cPF]); Log("цвет: %x", h); if (FAILED(h)) { aoFree(cgR); cgBad = 1; return 0; } return 1;
}
static int grade(Dev *d, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s, HRESULT *res) {   /* вместо прохода c16c765e: s0, s1, c0, c1 и четырёхугольник — от игры */
    if (cgBad || LB(52) || !cgMake(d)) return 0; void **r = (void **)cgR->r; IDirect3DSurface9 *rt = 0, *ds = 0; D3DVIEWPORT9 vp; IDirect3DBaseTexture9 *o[4] = { 0 }; IDirect3DPixelShader9 *ps = 0; float old[12] = { 0 }; RECT sc; int z = aoR && aoR->r[aZ] && aoZf == frameNo && skOn != frameNo, b = !cgB, ok; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (!rt) return 0;
    float k[3][4] = { { SOFT, LV(52, GRK), z ? GRSKY : 0 }, { aoP[0], aoP[1] }, { .003f, .06f } }; static const DWORD Q[][2] = { { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 } }; DWORD q[7], m[2][9];
    IDirect3DDevice9_GetDepthStencilSurface(d, &ds); IDirect3DDevice9_GetViewport(d, &vp); IDirect3DDevice9_GetScissorRect(d, &sc); IDirect3DDevice9_GetPixelShader(d, &ps); IDirect3DDevice9_GetPixelShaderConstantF(d, 200, old, 3); IDirect3DDevice9_GetTexture(d, 0, &o[0]); for (int i = 0; i < 2; i++) { IDirect3DDevice9_GetTexture(d, 2 + i, &o[2 + i]); for (UINT j = 1; j < 9; j++) IDirect3DDevice9_GetSamplerState(d, 2 + i, j, &m[i][j]); IDirect3DDevice9_GetSamplerState(d, 2 + i, D3DSAMP_SRGBTEXTURE, &m[i][0]); } for (int i = 0; i < 7; i++) { IDirect3DDevice9_GetRenderState(d, Q[i][0], &q[i]); IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); }
    IDirect3DDevice9_SetPixelShaderConstantF(d, 200, k[0], 3); IDirect3DDevice9_SetDepthStencilSurface(d, 0); giTex(d, 2, 0, 0); giTex(d, 3, 0, 0); ok = !IDirect3DDevice9_SetRenderTarget(d, 0, (void *)r[cAs]); IDirect3DDevice9_SetPixelShader(d, (void *)r[cPA]); if (ok) ok = !baseU(d, t, n, v, s) && !IDirect3DDevice9_SetRenderTarget(d, 0, (void *)r[cB0s + b]);      /* цель не встала — рисовать нельзя: попали бы в кадр игры */
    IDirect3DDevice9_SetTexture(d, 0, (void *)r[cA]); IDirect3DDevice9_SetTexture(d, 2, (void *)r[cB0 + cgB]); IDirect3DDevice9_SetPixelShader(d, (void *)r[cPB]); if (ok && !baseU(d, t, n, v, s)) cgB = b;
    IDirect3DDevice9_SetTexture(d, 2, 0); IDirect3DDevice9_SetTexture(d, 0, o[0]); IDirect3DDevice9_SetRenderTarget(d, 0, rt); IDirect3DDevice9_SetDepthStencilSurface(d, ds); IDirect3DDevice9_SetViewport(d, &vp); IDirect3DDevice9_SetScissorRect(d, &sc);      /* смена цели сбрасывает оба */ for (int i = 0; i < 7; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], q[i]);
    IDirect3DDevice9_SetTexture(d, 2, (void *)r[cB0 + cgB]); IDirect3DDevice9_SetTexture(d, 3, z ? (void *)aoR->r[aZ] : 0); IDirect3DDevice9_SetPixelShader(d, (void *)r[cPF]); *res = baseU(d, t, n, v, s);
    IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 200, old, 3); for (int i = 0; i < 2; i++) { IDirect3DDevice9_SetTexture(d, 2 + i, o[2 + i]); for (UINT j = 1; j < 9; j++) IDirect3DDevice9_SetSamplerState(d, 2 + i, j, m[i][j]); IDirect3DDevice9_SetSamplerState(d, 2 + i, D3DSAMP_SRGBTEXTURE, m[i][0]); }
    for (int i = 0; i < 4; i++) if (o[i]) IDirect3DBaseTexture9_Release(o[i]); if (ps) IDirect3DPixelShader9_Release(ps); if (ds) IDirect3DSurface9_Release(ds); IDirect3DSurface9_Release(rt); return 1;
}
