/* ---- сглаживание по времени: рябь мелких деталей (сено, трава, решётки, дальний рельеф) в движении. Кадр после теней и света смешивается с прошлым итогом, перенесённым по глубине и движению камеры. Шейдер gfx/ao/taa.hlsl ---- */
#ifndef TAK
#define TAK .76f      /* наибольшая доля прошлого кадра */
#endif
#ifndef TAG
#define TAG 1.1f      /* запас рамки цвета: больше — спокойнее, но заметнее след за движением */
#endif
#ifndef TAC
#define TAC .035f     /* контраст мелочей, с которого сглаживание работает в полную силу */
#endif
static int fdLast; static float fdH[4], fdC[4], fdFar;      /* из fade.h: растворение листвы у камеры */
enum { t0, t1, t0s, t1s, tPS, tNr, tCP }; static AoR *taR; static int taBad, taA, taF = -99; static float taM[12];
static int taMake(Dev *d) {
    if (!taR) { taR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *taR); if (!taR) return 0; taR->magic = 0x314F4147; taR->dev = d; envPut("GFX_TA", taR); }
    if (taR->r[tCP]) return 1; void **r = (void **)taR->r; HRESULT h = 0; taF = -99;
    for (int i = 0; i < 2; i++) { h |= IDirect3DDevice9_CreateTexture(d, aoW, aoH, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[t0s + i]); }
    h |= IDirect3DDevice9_CreatePixelShader(d, TaP, (void *)&r[tPS]); if (IDirect3DDevice9_CreatePixelShader(d, TaN, (void *)&r[tNr])) { r[tNr] = 0; Log("нет варианта сглаживания для листвы"); } h |= IDirect3DDevice9_CreatePixelShader(d, TaC, (void *)&r[tCP]); Log("сглаживание по времени: %dx%d: %x", aoW, aoH, h); if (FAILED(h)) { aoFree(taR); taBad = 1; return 0; } return 1;
}
static int taMat(const float *M, const float *P, float *o) {   /* o: 3 строки «прошлые x, y, w» от (nx, ny, 1)*w; 0 — матрица вырождена */
    double a[9], b[9], D; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) a[3*i+j] = M[4*i+j]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { int p = (j+1)%3, q = (j+2)%3, r = (i+1)%3, s = (i+2)%3; b[3*i+j] = a[3*p+r]*a[3*q+s] - a[3*p+s]*a[3*q+r]; }
    D = a[0]*b[0] + a[1]*b[3] + a[2]*b[6]; if (D < 1e-9 && D > -1e-9) return 0; for (int i = 0; i < 9; i++) b[i] /= D;
    for (int i = 0; i < 3; i++) { double t = P[4*i+3]; for (int j = 0; j < 3; j++) { double v = P[4*i]*b[j] + P[4*i+1]*b[3+j] + P[4*i+2]*b[6+j]; o[4*i+j] = v; t -= v*M[4*j+3]; } o[4*i+3] = t; } return 1;
}
static void taa(Dev *d, IDirect3DSurface9 *dst) {   /* зовётся из ao() после light(): состояние сохранено, c0 и c1 — глубина и обзор */
    if (taBad || LB(18) || cmF != frameNo || !taMake(d)) return; float k[4][4] = { { 0 } }; int ok = taF == frameNo - 1 && taMat(cmW, taM, k[0]);
    k[3][0] = LV(19, TAK); k[3][1] = LV(20, TAG); k[3][2] = LV(21, TAC); k[3][3] = ok; taF = -99;
    for (int i = 0; i < 3; i++) IDirect3DDevice9_SetTexture(d, i, 0); if (baseSR(d, dst, 0, (IDirect3DSurface9 *)aoR->r[aCs], 0, D3DTEXF_NONE)) return; int b = !taA; float x = 1.f/aoW, y = 1.f/aoH, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } };
    for (int j = 0; j < 3; j++) { for (UINT i = 1; i < 8; i++) IDirect3DDevice9_SetSamplerState(d, j, i, i < 4 ? 3 : i == 5 || i == 6 ? 1 + (j == 2) : 0); IDirect3DDevice9_SetSamplerState(d, j, D3DSAMP_MIPMAPLODBIAS, 0); IDirect3DDevice9_SetSamplerState(d, j, D3DSAMP_SRGBTEXTURE, 0); }
    if (IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k[0], 4)) return;
    int nr = fdLast == frameNo && taR->r[tNr];
    if (nr) { float c[2][4]; for (int j = 0; j < 3; j++) c[0][j] = -(cmW[4*j]*fdH[0] + cmW[4*j+1]*fdH[1] + cmW[4*j+2]*fdH[2])*(j < 2 ? aoT[j] : 1); c[0][3] = -fdH[3]; c[1][0] = fdC[0] ? (1 - fdC[1])/fdC[0] : 0; c[1][1] = fdFar; c[1][2] = c[1][3] = 0; nr = !IDirect3DDevice9_SetPixelShaderConstantF(d, 8, c[0], 2); }
    if (IDirect3DDevice9_SetRenderTarget(d, 0, (IDirect3DSurface9 *)taR->r[t0s + b])) return;
    int okDraw = !IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)aoR->r[aC]) &&
        !IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)aoR->r[aZ]) &&
        !IDirect3DDevice9_SetTexture(d, 2, (IDirect3DBaseTexture9 *)taR->r[taA]) &&
        !IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)taR->r[nr ? tNr : tPS]) &&
        !baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24);
    for (int i = 0; i < 3; i++) IDirect3DDevice9_SetTexture(d, i, 0);
    if (IDirect3DDevice9_SetRenderTarget(d, 0, dst) || !okDraw) return;
    if (!IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)taR->r[b]) &&
        !IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)taR->r[tCP]) &&
        !IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 7) &&
        !baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24)) {
        memcpy(taM, cmW, sizeof taM); taF = frameNo; taA = b;
    }
    IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 15);
    IDirect3DDevice9_SetTexture(d, 0, 0);
}
