/* ---- отражённый свет: освещённые поверхности подсвечивают соседние. Шейдеры gfx/ao/gi*.hlsl. Зовётся из ao() после теней в углах ---- */
#ifndef GIK
#define GIK 4.5f      /* сила отблеска */
#endif
#ifndef GIA
#define GIA .95f      /* сколько оставить ровного света игры */
#endif
#ifndef GIR
#define GIR 24.f     /* откуда приходит отблеск, м */
#endif
#ifndef GIB
#define GIB .8f       /* доля отражённого света, которая отражается ещё раз */
#endif
#ifndef GIS
#define GIS .9f       /* свет неба и домов по направлениям */
#endif
enum { gQ, gH0, gH1, gB0, gB1, gQs, gH0s, gH1s, gB0s, gB1s, gDN, gPS, gBL, gAP, gIR, gI }; static AoR *giR; static int giBad, giA, giF = -99; static float giM[12];
static int giMake(Dev *d) {
    if (!giR) { giR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *giR); if (!giR) return 0; giR->magic = 0x314F4147; giR->dev = d; envPut("GFX_GI", giR); }
    if (giR->r[gAP]) return 1; void **r = (void **)giR->r; HRESULT h = 0; giF = -99;
    for (int i = 0; i < 5; i++) { int q = i == gQ ? 4 : 2; h |= IDirect3DDevice9_CreateTexture(d, aoW/q, aoH/q, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[gQs + i]); }
    h |= IDirect3DDevice9_CreatePixelShader(d, GiDn, (void *)&r[gDN]); h |= IDirect3DDevice9_CreatePixelShader(d, GiPs, (void *)&r[gPS]); h |= IDirect3DDevice9_CreatePixelShader(d, GiBl, (void *)&r[gBL]); h |= IDirect3DDevice9_CreatePixelShader(d, GiIr, (void *)&r[gIR]); h |= IDirect3DDevice9_CreateTexture(d, 32, 32, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[gI], 0); h |= IDirect3DDevice9_CreatePixelShader(d, GiAp, (void *)&r[gAP]);
    Log("отражённый свет: %dx%d: %x", aoW/2, aoH/2, h); if (FAILED(h)) { aoFree(giR); giBad = 1; return 0; } return 1;
}
static void giPass(Dev *d, IDirect3DSurface9 *to, int ps, UINT w, UINT h) {
    float x = 1.f/w, y = 1.f/h, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } };
    IDirect3DDevice9_SetRenderTarget(d, 0, to); IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)giR->r[ps]); baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24);
}
static HRESULT giTex(Dev *d, int s, void *t, int lin) {
    HRESULT h = IDirect3DDevice9_SetTexture(d, s, (IDirect3DBaseTexture9 *)t);
    for (UINT i = 1; i < 8; i++) h |= IDirect3DDevice9_SetSamplerState(d, s, i, i < 4 ? 3 : i == 5 || i == 6 ? 1 + lin : 0);
    h |= IDirect3DDevice9_SetSamplerState(d, s, D3DSAMP_MIPMAPLODBIAS, 0);
    return h | IDirect3DDevice9_SetSamplerState(d, s, D3DSAMP_SRGBTEXTURE, 0);
}
/* свой проход деталей — вместо DLSS 5: объём и чёткость без лишнего цвета (gfx/ao/clar.hlsl). Зовётся последним, после сглаживания */
#ifndef CLM
#define CLM .18f      /* средняя полоса: объём фасадов. При .55 местный контраст рос на 17 %, пользователь: «оочень много контрастности» */
#define CLF .12f      /* мелкая: чёткость */
#define CLL .05f      /* подъём теней */
#define CLS_ 1.f      /* насыщенность */
#endif
static AoR *cxR; static int cxBad;
static void clar(Dev *d, IDirect3DSurface9 *dst) {
    if (cxBad || LB(42) || giBad || !giR || !giR->r[gAP]) return; if (!cxR) { cxR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *cxR); if (!cxR) return; cxR->magic = 0x314F4147; cxR->dev = d; envPut("GFX_CX", cxR); } if (!cxR->r[0]) { HRESULT h = IDirect3DDevice9_CreatePixelShader(d, ClPs, (void *)&cxR->r[0]); Log("проход деталей: %x", h); if (h) { cxBad = 1; return; } }
    for (int i = 0; i < 3; i++) IDirect3DDevice9_SetTexture(d, i, 0); if (baseSR(d, dst, 0, (IDirect3DSurface9 *)aoR->r[aCs], 0, D3DTEXF_NONE)) return; float k[4] = { LV(43, CLM), LV(44, CLF), LV(45, CLL), LV(46, CLS_) }, x = 1.f/aoW, y = 1.f/aoH, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } };
    giTex(d, 0, aoR->r[aC], 1); giTex(d, 1, aoR->r[aZ], 0); giTex(d, 2, giR->r[gQ], 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k, 1); IDirect3DDevice9_SetRenderTarget(d, 0, dst); IDirect3DDevice9_SetPixelShader(d, (void *)cxR->r[0]); IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 7); baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24); IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 15); for (int i = 0; i < 3; i++) IDirect3DDevice9_SetTexture(d, i, 0); }
static int gi(Dev *d, IDirect3DSurface9 *dst) {   /* 1 — тени и свет уже положены в dst. c0, c1, c3 заняты тенями, тень в aoR[aA], чистый кадр в aoR[aC] */
    if (giBad || LB(32) || !giMake(d)) return 0; UINT w = aoW/2, h = aoH/2; float k[8][4] = { { LV(33, GIR), .5f/aoT[1], .7f, (frameNo & 31)*.618034f }, { 0 } }; int ok = cmF == frameNo && giF == frameNo - 1 && taMat(cmW, giM, k[1]); k[4][0] = ok ? LV(38, .92f) : 0; if (cmF == frameNo) { for (int i = 0; i < 12; i++) giM[i] = cmW[i]; giF = frameNo; }
    for (int i = 0; i < 4; i++) IDirect3DDevice9_SetTexture(d, i, 0); giTex(d, 0, aoR->r[aZ], 0); giTex(d, 1, aoR->r[aC], 1); { float g_[4] = { ok ? LV(51, GIB) : 0 }; giTex(d, 2, giR->r[gH0 + giA], 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 4, g_, 1); } giPass(d, (void *)giR->r[gQs], gDN, aoW/4, aoH/4);
    if (cmF == frameNo && pnR && pnR->r[8]) { for (int i = 0; i < 3; i++) { float l = cmW[4*i]*cmW[4*i] + cmW[4*i+1]*cmW[4*i+1] + cmW[4*i+2]*cmW[4*i+2]; l = l > 1e-9f ? 1/sq(l) : 0; for (int j = 0; j < 3; j++) k[5+i][j] = cmW[4*i+j]*l; }
        IDirect3DSurface9 *is = 0; if (!IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)giR->r[gI], 0, &is)) { IDirect3DDevice9_SetTexture(d, 3, 0); giTex(d, 0, pnR->r[pnA], 1); giTex(d, 1, pnR->r[2 + pnA], 1); giPass(d, is, gIR, 32, 32); IDirect3DSurface9_Release(is); k[4][1] = LV(39, GIS)/LV(34, GIK); } giTex(d, 0, aoR->r[aZ], 0); }
    int b = !giA; IDirect3DDevice9_SetTexture(d, 1, 0); giTex(d, 3, giR->r[gI], 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k[0], 8); giTex(d, 1, giR->r[gQ], 0); giTex(d, 2, giR->r[gH0 + giA], 1); giPass(d, (void *)giR->r[gH0s + b], gPS, w, h); giA = b;
    IDirect3DDevice9_SetTexture(d, 1, 0); IDirect3DDevice9_SetTexture(d, 2, 0); int src = gH0 + b, to = gB0s; for (int i = 0; i < 4; i++) { float s[4] = { i & 1 ? 0 : (i < 2 ? 1.f : 2.f)/w, i & 1 ? (i < 2 ? 1.f : 2.f)/h : 0 }; IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetPixelShaderConstantF(d, 4, s, 1); giTex(d, 0, giR->r[src], 0); giPass(d, (void *)giR->r[to], gBL, w, h); src = to - gB0s + gB0; to = to == gB0s ? gB1s : gB0s; }
    float g[2][4] = { { LV(34, GIK), LV(35, GIA), LV(36, 2.f), LV(37, 1.2f) }, { 1.f/w, 1.f/h } }; IDirect3DDevice9_SetPixelShaderConstantF(d, 4, g[0], 2); giTex(d, 0, aoR->r[aA], 0); giTex(d, 1, aoR->r[aC], 0); giTex(d, 2, giR->r[src], 0); giTex(d, 3, giR->r[gQ], 1); giPass(d, dst, gAP, aoW, aoH);
    IDirect3DDevice9_SetTexture(d, 2, 0); IDirect3DDevice9_SetTexture(d, 3, 0);
#ifdef AOAB
    if (stS) { stSave(d, (IDirect3DSurface9 *)giR->r[gQs + src - gQ], "st_e.raw"); stSave(d, (IDirect3DSurface9 *)giR->r[gQs], "st_q.raw"); }
#endif
    return 1;
}
