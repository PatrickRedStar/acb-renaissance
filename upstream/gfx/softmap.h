/* ---- карта мягкости теней (gfx/ao/soft.hlsl): раз в кадр, перед первым предметом основного прохода с тенью солнца. К этому времени игра уже нарисовала и карту теней, и глубину сцены (R32F, hzRT).
   Поиск заслоняющего предмета в каждом шейдере стоил 6,5 мс на экран; здесь он один на 16 точек, а шейдеры читают готовую ширину полутени из слота 13: его не занимает ни один шейдер игры с тенью солнца (проверено на 5768) ---- */
#ifndef SMDIV
#define SMDIV 4      /* во сколько раз карта меньше экрана */
#endif
enum { mT0, mT1, mS0, mS1, mPS, mBL, mVS, mSB }; static int smTry, smTryF = -9; static UINT smW, smH;
static int smMake(Dev *d, UINT w, UINT h) {
    if (smBad) return 0; if (!smR) { smR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *smR); if (!smR) return 0; smR->magic = 0x314F4147; smR->dev = d; envPut("GFX_SM", smR); }
    void **r = (void **)smR->r; HRESULT e = 0; if (r[mSB] && r[mT1] && smW == w && smH == h) return 1;
    if (!r[mSB]) { e = IDirect3DDevice9_CreatePixelShader(d, SfPs, (void *)&r[mPS]) | IDirect3DDevice9_CreatePixelShader(d, SfBl, (void *)&r[mBL]) | IDirect3DDevice9_CreateVertexShader(d, AoVS, (void *)&r[mVS]); if (!e) e = IDirect3DDevice9_CreateStateBlock(d, D3DSBT_ALL, (void *)&r[mSB]); }
    for (int i = 0; i < 2 && !e; i++) { if (r[mS0 + i]) IUnknown_Release((IUnknown *)r[mS0 + i]); if (r[i]) IUnknown_Release((IUnknown *)r[i]); r[mS0 + i] = r[i] = 0; e = IDirect3DDevice9_CreateTexture(d, w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (!e) e = IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[mS0 + i]); }
    Log("мягкость теней: карта %dx%d: %x", w, h, e); if (e) { aoFree(smR); smBad = 1; return 0; } smW = w; smH = h; return 1;
}
static int smRays(const float *c, const float *l, float k[4][4]) {   /* c: мир -> x, y, w экрана (cmW); l: мир -> оси солнца. k: место в осях солнца = w*(x*k0 + y*k1 + k2) + k3 */
    float I[9], D = c[0]*(c[5]*c[10] - c[6]*c[9]) - c[1]*(c[4]*c[10] - c[6]*c[8]) + c[2]*(c[4]*c[9] - c[5]*c[8]); if (!(D > 1e-12f || D < -1e-12f)) return 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { int p = (j+1)%3, q = (j+2)%3, r = (i+1)%3, s = (i+2)%3; I[3*i+j] = (c[4*p+r]*c[4*q+s] - c[4*p+s]*c[4*q+r])/D; }      /* обратная: столбец j — сдвиг мира на единицу x, y или w */
    for (int a = 0; a < 3; a++) { k[3][a] = l[4*a+3]; for (int j = 0; j < 3; j++) { k[j][a] = l[4*a]*I[j] + l[4*a+1]*I[3+j] + l[4*a+2]*I[6+j]; } for (int j = 0; j < 3; j++) k[3][a] -= k[j][a]*c[4*j+3]; } for (int j = 0; j < 4; j++) k[j][3] = 0; return 1;
}
static HRESULT smRestore;
static int smDraw(Dev *d, void *dz, void *sh, const float (*k)[4], const float *pr) {   /* k: c4..c17 */
    void **r = (void **)smR->r; IDirect3DSurface9 *rt[4] = {0}, *ds = 0;
    IDirect3DStateBlock9 *sb = (void *)r[mSB]; int ok = 0, b0 = busy; HRESULT h = 0;
    static const DWORD Q[][2] = { { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_FOGENABLE, 0 }, { D3DRS_MULTISAMPLEMASK, ~0u } };
    float x = 1.f/smW, y = 1.f/smH, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } }, c0[4] = { pr[0], pr[1], 0, 0 }, sz[4] = { x, y, 0, 0 };
    for (int i = 0; i < 4; i++) {
        HRESULT g = IDirect3DDevice9_GetRenderTarget(d, i, &rt[i]);
        if (g && !(i && g == D3DERR_NOTFOUND)) goto out;
    }
    HRESULT g = IDirect3DDevice9_GetDepthStencilSurface(d, &ds);
    if (!rt[0] || (g && g != D3DERR_NOTFOUND) || IDirect3DStateBlock9_Capture(sb)) goto out;
    busy = 1;
    for (int i = 1; i < 4; i++) if (rt[i] && IDirect3DDevice9_SetRenderTarget(d, i, 0)) goto restore;
    if (IDirect3DDevice9_SetDepthStencilSurface(d, 0) || IDirect3DDevice9_SetTexture(d, 13, 0) ||
        IDirect3DDevice9_SetTexture(d, 0, 0) || IDirect3DDevice9_SetTexture(d, 1, 0)) goto restore;
    for (UINT i = 0; i < sizeof Q/8; i++) if (IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1])) goto restore;
    /* baseSP не меняет учёт шейдера игры в SunSet. */
    if (IDirect3DDevice9_SetVertexShader(d, (void *)r[mVS]) || IDirect3DDevice9_SetFVF(d, D3DFVF_XYZW | D3DFVF_TEX1) ||
        IDirect3DDevice9_SetRenderTarget(d, 0, r[mS0]) || giTex(d, 0, dz, 0) || giTex(d, 1, sh, 1) ||
        IDirect3DDevice9_SetPixelShaderConstantF(d, 0, c0, 1) || IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k[0], 14) ||
        baseSP(d, r[mPS]) || baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24)) goto restore;
    if (IDirect3DDevice9_SetTexture(d, 0, 0) || IDirect3DDevice9_SetTexture(d, 1, 0) ||
        IDirect3DDevice9_SetRenderTarget(d, 0, r[mS1]) || giTex(d, 0, r[mT0], 0) ||
        IDirect3DDevice9_SetPixelShaderConstantF(d, 4, sz, 1) || baseSP(d, r[mBL]) ||
        baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24)) goto restore;
    ok = 1;
restore:
    /* Цели и глубина не входят в D3DSBT_ALL. Apply последним возвращает и область вывода. */
    for (int pass = 0; pass < 2; pass++) {
        h = 0;
        for (int i = 0; i < 4; i++) if (rt[i]) h |= IDirect3DDevice9_SetRenderTarget(d, i, rt[i]);
        h |= IDirect3DDevice9_SetDepthStencilSurface(d, ds);
        h |= IDirect3DStateBlock9_Apply(sb);
        if (!h) break;
    }
    busy = b0;
    if (h) { smRestore = h; smBad = 1; ok = 0; Log("тени: не вернулись цели или состояние %x", h); }
out:
    for (int i = 0; i < 4; i++) DROP(rt[i]);
    DROP(ds); return ok;
}
static int smBind(Dev *d, float ez, float sw, float sh, float soft) {
    float q[4] = { ez, .15f, (float)smW, (float)smH }, j[4] = { 1/sw, 1/sh, soft, (frameNo % 64)*.61803399f };
    return !giTex(d, 13, smR->r[mT1], 1) && !IDirect3DDevice9_SetPixelShaderConstantF(d, 205, q, 1) && !IDirect3DDevice9_SetPixelShaderConstantF(d, 209, j, 1);
}
static int smConst(const float (*c)[4], const float (*r)[4], float k[14][4]) {   /* c: c64..c85 шейдера игры, r: лучи smRays */
    static const BYTE F[9] = { 0, 18, 19, 16, 14, 20, 21, 17, 15 }; for (int i = 0; i < 4; i++) memcpy(k[i], r[i], 16); for (int i = 0; i < 9; i++) memcpy(k[4+i], c[F[i]], 16); for (int i = 5; i < 9; i++) if (!(k[i][0]*k[i][0] > 1e-8f && k[i][0]*k[i][0] < 100)) return 0; k[13][0] = (frameNo % 64)*.61803399f; k[13][0] -= (int)k[13][0]; k[13][1] = r[3][2]; k[13][2] = k[13][3] = 0; return 1; }
static int smView(Dev *d) {
    IDirect3DSurface9 *rt = 0, *ds = 0; D3DVIEWPORT9 vp;
    if (IDirect3DDevice9_GetRenderTarget(d, 0, &rt) || !rt) return 0;
    int match = rt == aoRT; DROP(rt);
    if (!match || IDirect3DDevice9_GetDepthStencilSurface(d, &ds) || !ds) return 0;
    match = ds == aoDS; DROP(ds);
    if (!match || IDirect3DDevice9_GetViewport(d, &vp) || vp.X || vp.Y || vp.Width != aoW || vp.Height != aoH) return 0;
    /* В том же кадре на той же цели возможны два вида. Проверяем и поворот вокруг неподвижного глаза. */
    float o[12], e[4]; if (!camRead(d, o, e)) return 0;
    if (cmF != frameNo) cam(d);
    if (cmF != frameNo) return 0;
    for (int i = 0; i < 3; i++) {
        if (!(ab(e[i] - cmE[i]) < .05f)) return 0;
        for (int j = 0; j < 3; j++) if (!(ab(o[4*i+j] - cmW[4*i+j]) < .002f)) return 0;
    }
    return 1;
}
static int softPre(Dev *d) {
    static float ez; static IDirect3DBaseTexture9 *atlas;
    if (smBad || LB(61) || hzF != frameNo || !hzRT || aoDone == frameNo) return 0;
    if (smTryF != frameNo) smTryF = frameNo, smTry = 0;
    if (aoF != frameNo && !smTry) { smTry++; aoCap(d); }      /* ускорить первый захват только после R32F */
    if (aoF != frameNo || !smView(d)) return 0;
    IDirect3DBaseTexture9 *sh = 0;
    if (IDirect3DDevice9_GetTexture(d, 15, &sh) || !sh) return 0;
    if (smF == frameNo) {
        int same = sh == atlas; DROP(sh); if (!same) return 0;
        IDirect3DBaseTexture9 *t = 0;
        if (IDirect3DDevice9_GetTexture(d, 13, &t)) return 0;
        same = (void *)t == (void *)smR->r[mT1]; DROP(t);
        return same || smBind(d, ez, (float)aoW, (float)aoH, 1);
    }
    static const GUID I = { 0x85C31227, 0x3DE5, 0x4F00, { 0x9B, 0x3A, 0xF1, 0x1A, 0xC3, 0x8C, 0x18, 0xB5 } };
    IDirect3DTexture9 *dz = 0; D3DSURFACE_DESC e; int ok = 0;
    float l[12], c[22][4], y[4][4], k[14][4];
    if (smTry++ > 24 || IDirect3DBaseTexture9_GetType(sh) != D3DRTYPE_TEXTURE ||
        IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)sh, 0, &e) || e.Width != 16384 || e.Height != 4096 ||
        IDirect3DSurface9_GetDesc(hzRT, &e) || e.Format != D3DFMT_R32F || e.Width != aoW || e.Height != aoH ||
        ab(hzP[0] - aoP[0]) > .0001f || ab(hzP[1] - aoP[1]) > .002f ||
        ab(hzP[2] - aoT[0]) > .002f || ab(hzP[3] - aoT[1]) > .002f ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 84, l, 3) || IDirect3DDevice9_GetPixelShaderConstantF(d, 64, c[0], 22)) goto out;
    for (int i = 0; i < 3; i++) { const float *a = l + 4*i, *b = l + 4*((i+1)%3); float n = a[0]*a[0] + a[1]*a[1] + a[2]*a[2], m = a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; if (!(n > .98f && n < 1.02f && m*m < 1e-3f)) goto out; }      /* c84..c86 — оси солнца, а не что-то чужое */
    if (!smRays(cmW, l, y) || !smConst(c, y, k) || IDirect3DSurface9_GetContainer(hzRT, &I, (void **)&dz) || !dz ||
        !smMake(d, aoW/SMDIV, aoH/SMDIV) || !smDraw(d, dz, sh, (const float (*)[4])k, aoP) ||
        !smBind(d, y[3][2], (float)aoW, (float)aoH, 1)) goto out;
    smF = frameNo; atlas = sh; ez = y[3][2]; ok = 1;
    static int lg; if (lg < 3) { lg++; Log("мягкость теней: глубина %dx%d, глаз к солнцу %d см, клетка %d см", e.Width, e.Height, (int)(ez*100), (int)(100/ab(c[18][0]))); }
out:
    DROP(dz); DROP(sh); return ok;
}
