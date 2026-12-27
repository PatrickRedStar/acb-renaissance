/* ---- небо: у игры одна картинка облаков 2048x512 на весь круг, на экране она растянута вчетверо. Вместо неё объёмные облака (gfx/ao/sky.hlsl): перед куполом (PS c1463849, 312 треугольников) рисуем небо в свою цель меньше экрана, копим по времени, купол берёт готовое (skyup.hlsl). За кадр считается четверть точек, остальные из прошлых кадров (skmix.hlsl); без прошлого кадра — все. Отражение в реке — та же картина для своей камеры ---- */
#ifndef SKQ
#define SKQ 3         /* четвертей экрана по стороне; отражению — одна */
#endif
#ifndef SKK
#define SKK 1.f       /* доля своего неба выше горизонта: 0 — как в игре */
#endif
#ifndef SKCOV
#define SKCOV .355f    /* облачность */
#endif
#ifndef SKPART
#define SKPART 1       /* 0 — все точки каждый кадр, как до y4: 3,4 мс вместо 1,4 */
#endif
#ifndef SKKQ
#define SKKQ .34f     /* доля нового у точки, посчитанной в этом кадре */
#endif
enum { sM0, sM1, sR0, sR1, sM0s, sM1s, sR0s, sR1s, sPS, sUP, sVOL, sSB, sVS, sQt, sQs, sMx }; static int skA[2], skF[2] = { -99, -99 }; static float skM[2][3][4]; static UINT skW[2], skH[2];
static float skTod[2], skSun[2][3]; static DWORD skTick[2]; static int skDiskAfter[2] = { -99999, -99999 };
static float skS(float a, float b, float x) { x = (x - a)/(b - a); if (x < 0) x = 0; if (x > 1) x = 1; return x*x*(3 - 2*x); }
static void skX(const float *a, const float *b, float *o) { for (int i = 0; i < 3; i++) o[i] = a[(i+1)%3]*b[(i+2)%3] - a[(i+2)%3]*b[(i+1)%3]; }
static float skD(const float *a, const float *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
static HRESULT skVol(Dev *d, void **o) {   /* gfx_hd/cloud.bin: 'VOL1', ширина, A8L8. Делает ai_textures/cloudvol.py */
    char p[MAX_PATH + 32]; int i = 0; const char *q = "gfx_hd\\cloud.bin"; while (dir[i]) { p[i] = dir[i]; i++; } while ((p[i++] = *q++)) {} HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return E_FAIL; DWORD z = GetFileSize(f, 0), g = 0, N; BYTE *b = z < 8200 || z > 33554440 ? 0 : HeapAlloc(GetProcessHeap(), 0, z); if (!b) { CloseHandle(f); return E_FAIL; } ReadFile(f, b, z, &g, 0); CloseHandle(f);
    N = g == z ? ((DWORD *)b)[1] : 0; HRESULT h = N < 16 || N > 256 || *(DWORD *)b != 0x314C4F56 || z != 8 + N*N*N*2 ? E_FAIL : IDirect3DDevice9_CreateVolumeTexture(d, N, N, N, 1, 0, D3DFMT_A8L8, D3DPOOL_MANAGED, (void *)o, 0); D3DLOCKED_BOX l;
    if (!h && !(h = IDirect3DVolumeTexture9_LockBox((IDirect3DVolumeTexture9 *)*o, 0, &l, 0, 0))) { for (DWORD k = 0; k < N; k++) for (DWORD y = 0; y < N; y++) memcpy((BYTE *)l.pBits + k*l.SlicePitch + y*l.RowPitch, b + 8 + (k*N + y)*N*2, N*2); IDirect3DVolumeTexture9_UnlockBox((IDirect3DVolumeTexture9 *)*o, 0); } HeapFree(GetProcessHeap(), 0, b); return h; }
static int skMake(Dev *d, int q, UINT w, UINT h) {   /* общее один раз, цели — для каждой камеры по её размеру */
    if (!skR) { skR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *skR); if (!skR) return 0; skR->magic = 0x314F4147; skR->dev = d; envPut("GFX_SK", skR); }
    void **r = (void **)skR->r; HRESULT e = 0; if (!r[sSB]) { e = skVol(d, &r[sVOL]); if (!e) { e |= IDirect3DDevice9_CreatePixelShader(d, SkPs, (void *)&r[sPS]); e |= IDirect3DDevice9_CreatePixelShader(d, SkUp, (void *)&r[sUP]); e |= IDirect3DDevice9_CreatePixelShader(d, SkMx, (void *)&r[sMx]); e |= IDirect3DDevice9_CreateVertexShader(d, AoVS, (void *)&r[sVS]); e |= IDirect3DDevice9_CreateStateBlock(d, D3DSBT_ALL, (void *)&r[sSB]); } skW[0] = skW[1] = 0; }
    w = q ? w/4 : (w*SKQ/4 + 1) & ~1u; h = q ? h/4 : (h*SKQ/4 + 1) & ~1u; if (!e && (skW[q] != w || skH[q] != h)) { for (int i = 2*q; i < 2*q + 2; i++) { if (r[sM0s + i]) IUnknown_Release((IUnknown *)r[sM0s + i]); if (r[i]) IUnknown_Release((IUnknown *)r[i]); r[sM0s + i] = r[i] = 0; e |= IDirect3DDevice9_CreateTexture(d, w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) e |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[sM0s + i]); if (r[sM0s + i]) e |= IDirect3DDevice9_ColorFill(d, (void *)r[sM0s + i], 0, 0); } if (!q) { if (r[sQs]) IUnknown_Release((IUnknown *)r[sQs]); if (r[sQt]) IUnknown_Release((IUnknown *)r[sQt]); r[sQs] = r[sQt] = 0; e |= IDirect3DDevice9_CreateTexture(d, w/2, h/2, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[sQt], 0); if (r[sQt]) e |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[sQt], 0, (void *)&r[sQs]); }
        skW[q] = w; skH[q] = h; skF[q] = -99; Log("небо: камера %d, %dx%d: %x", q, w, h, e); }
    if (FAILED(e)) { Log("небо: не создано %x", e); aoFree(skR); skBad = 1; return 0; } return 1;
}
static void skLerp(float *o, const float *a, const float *b, float t) { for (int i = 0; i < 3; i++) o[i] = a[i] + (b[i] - a[i])*t; }
static int skPut(Dev *d, IDirect3DSurface9 *to, UINT W, UINT H, float lo, float hi, void *ps, const float *k, UINT nk) {   /* строки экрана от lo до hi (в координатах -1..1), остальные пустые */
    if (IDirect3DDevice9_SetRenderTarget(d, 0, to)) return 0; IDirect3DDevice9_SetDepthStencilSurface(d, 0);
    int a = (int)((1 - hi)*.5f*H), b = (int)((1 - lo)*.5f*H) + 1; if (b > (int)H) b = H; if (a > 0) { RECT z = { 0, 0, W, a }; IDirect3DDevice9_ColorFill(d, to, &z, 0); } if (b < (int)H) { RECT z = { 0, b, W, H }; IDirect3DDevice9_ColorFill(d, to, &z, 0); }
    float v0 = (float)a/H, v1 = (float)b/H, x = 1.f/W, y = 1.f/H, ya = 1 - 2*v0 + y, yb = 1 - 2*v1 + y, w[4][6] = { { -1 - x, ya, 0, 1, 0, v0 }, { 1 - x, ya, 0, 1, 1, v0 }, { -1 - x, yb, 0, 1, 0, v1 }, { 1 - x, yb, 0, 1, 1, v1 } };
    IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k, nk); return !baseU(d, D3DPT_TRIANGLESTRIP, 2, w, 24); }
static int skyDraw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *res) {
    if (skBad || LB(53) || frameNo - eagleFr < 3) return 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return 0; DWORD hs = psHash(ps); if (hs != 0xc1463849) { IDirect3DPixelShader9_Release(ps); return 0; }
    IDirect3DSurface9 *rt = 0, *ds = 0; D3DSURFACE_DESC e = { 0 }; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) IDirect3DSurface9_GetDesc(rt, &e); int q = e.MultiSampleType ? 0 : 1; if (!rt || e.Width < 1000 || !skMake(d, q, e.Width, e.Height)) { if (rt) IDirect3DSurface9_Release(rt); IDirect3DPixelShader9_Release(ps); return 0; } void **r = (void **)skR->r;
    /* луч точки экрана в мире: из матриц купола, поэтому годится и для отражения */
    float v[44] = { 0 }, c[5][4] = { { 0 } }, k[16][4] = { { 0 } }, R[3][3], M[3][4]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 0, v, 11) || IDirect3DDevice9_GetPixelShaderConstantF(d, 19, c[0], 5)) { IDirect3DSurface9_Release(rt); IDirect3DPixelShader9_Release(ps); return 0; }
    float *r0 = v, *r1 = v + 4, *r3 = v + 12; skX(r0, r1, R[0]); skX(r1, r3, R[1]); skX(r3, r0, R[2]); float sg = skD(r3, R[0]) < 0 ? -1 : 1, L;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) k[i][j] = skD(v + 32 + 4*j, R[i])*sg; L = skD(k[0], k[0]); if (!(L > 1e-20f)) { IDirect3DSurface9_Release(rt); IDirect3DPixelShader9_Release(ps); return 0; } L = 1/sq(L); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) k[i][j] *= L;
    /* солнце: у шейдера направление с точностью до знака, настоящий диск знает light.h; ночью это луна */
    float *S = k[3], tod = c[0][0], hr = tod*24;
    DWORD now = GetTickCount(); float jump = ab(tod - skTod[q]); if (jump > .5f) jump = 1 - jump;
    /* Загрузка может пройти между соседними Present. Не смешивать вчерашний свет с новым. */
    int cut = jump > 5.f/1440 || now - skTick[q] > 500;
    if (cut && skF[q] >= 0 && skF[q] < frameNo) skDiskAfter[q] = skF[q];
    const float *g = ltDF > skDiskAfter[q] && frameNo - ltDF < 36000 ? ltD : 0; for (int j = 0; j < 3; j++) S[j] = c[2][j]; if (g ? skD(S, g) < 0 : S[2] < 0) for (int j = 0; j < 3; j++) S[j] = -S[j]; if (g && g[0]*S[0] + g[1]*S[1] > .99f*sq((g[0]*g[0] + g[1]*g[1])*(S[0]*S[0] + S[1]*S[1]))) for (int j = 0; j < 3; j++) S[j] = g[j]; L = 1/sq(skD(S, S) + 1e-9f); for (int j = 0; j < 3; j++) S[j] *= L; S[3] = LV(54, SKCOV);
    /* вечер по таблице неба игры и её же краске: солнце садится в 19:30, к 21 часу темно. Раньше облака горели до 21:30 */
    float day = skS(5.6f, 8.2f, hr)*(1 - skS(18.6f, 21.6f, hr)), gold = skS(5.f, 6.3f, hr)*(1 - skS(7.f, 8.8f, hr)) + skS(17.4f, 19.4f, hr)*(1 - skS(19.6f, 20.8f, hr)), lit = skS(5.4f, 6.4f, hr)*(1 - skS(19.5f, 20.1f, hr)), wh = skS(6.2f, 9, hr)*(1 - skS(17.2f, 19.6f, hr));
    static const float C[][3] = { { .03f, .04f, .075f }, { .235f, .41f, .62f }, { .1f, .046f, .075f }, { .055f, .065f, .1f }, { .72f, .8f, .875f }, { 1.f, .5f, .23f }, { 1.f, .93f, .8f }, { .098f, .124f, .175f }, { .73f, .79f, .87f }, { .065f, -.015f, -.045f }, { .065f, .079f, .12f }, { .42f, .455f, .51f }, { .28f, .092f, -.008f }, { .13f, .16f, .22f } };
    /* В сумерках верх облаков ещё освещён, но уже слабее, чем в полдень. */
    float cloudLit = lit*(.68f + .32f*day);
    float moon = .055f*(1 - cloudLit)*skS(0, .1f, S[2]);  /* луна подсвечивает облака только над горизонтом */
    skLerp(k[4], C[0], C[1], day); skLerp(k[5], C[3], C[4], day); k[5][3] = gold*.8f; skLerp(k[6], C[5], C[6], wh); k[6][3] = lit; skLerp(k[7], C[7], C[8], day); skLerp(k[8], C[10], C[11], day); for (int j = 0; j < 3; j++) { k[4][j] += gold*C[2][j]; k[7][j] += gold*C[9][j]; k[8][j] += gold*C[12][j]; k[9][j] = k[6][j]*cloudLit + C[13][j]*moon; }
    { static DWORD t0; if (!t0) t0 = GetTickCount(); float T = (GetTickCount() - t0)*.001f; k[10][0] = 40 + T*.012f; k[10][1] = 17 + T*.005f; } k[10][2] = skW[q]; k[10][3] = skH[q]; k[0][3] = (frameNo & 63)*.618034f; k[0][3] -= (int)k[0][3];
    if (skD(S, skSun[q]) < .999f) cut = 1;
    int cont = !cut && frameNo - skF[q] == 1, a = !skA[q], same = !cut && skF[q] == frameNo; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float x = skM[q][i][j] - k[i][j]; if (x*x > 1e-10f) same = 0; }      /* второй вид в том же кадре рисуем заново, без прошлого */ if (cont) { float (*O)[4] = skM[q], det; skX(O[2], O[0], M[0]); skX(O[0], O[1], M[1]); skX(O[1], O[2], M[2]); det = skD(O[0], M[2]); if (det*det < 1e-20f) cont = 0; else for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) k[11 + i][j] = M[i][j]/det; } k[14][0] = cont ? .10f : 1;
    static int lh = -1; if ((int)(hr*2) != lh) { lh = (int)(hr*2); Log("небо: %d:%d, свет %d %d %d, краска %d %d %d %d, облака %d", (int)hr, (int)(hr*60)%60, (int)(S[0]*100), (int)(S[1]*100), (int)(S[2]*100), (int)(c[4][0]*100), (int)(c[4][1]*100), (int)(c[4][2]*100), (int)(c[4][3]*100), q); }
    IDirect3DStateBlock9 *sb = r[sSB]; int b0 = busy, ok = same; busy = 1; if (!same && !IDirect3DStateBlock9_Capture(sb)) { static const DWORD Q[][2] = { { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_MULTISAMPLEANTIALIAS, 1 } };
        IDirect3DDevice9_GetDepthStencilSurface(d, &ds); IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetTexture(d, 1, 0); IDirect3DDevice9_SetTexture(d, 2, 0); for (UINT i = 0; i < sizeof Q/8; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); IDirect3DDevice9_SetVertexShader(d, (void *)r[sVS]); IDirect3DDevice9_SetFVF(d, D3DFVF_XYZW | D3DFVF_TEX1);
        /* ниже горизонта неба нет: считаем только строки, где луч идёт вверх, остальное пустое (альфа 0 — небо игры). Высота луча по экрану линейна */
        float lo = -1, hi_ = 1, e0 = k[0][2] - k[1][2], e1 = k[0][2] + k[1][2], cz = k[2][2]; if (cz > .02f || cz < -.02f) { float y0 = (-.03f - e0)/cz, y1 = (-.03f - e1)/cz; if (cz > 0) lo = y0 < y1 ? y0 : y1; else hi_ = y0 > y1 ? y0 : y1; } if (lo < -1) lo = -1; if (hi_ > 1) hi_ = 1; if (lo > .98f) lo = .98f; if (hi_ < -.98f) hi_ = -.98f;
        IDirect3DSurface9 *to = r[sM0s + 2*q + a]; int part = SKPART && !q && cont && !LB(60); giTex(d, 0, r[sVOL], 1); for (int i = 1; i < 4; i++) IDirect3DDevice9_SetSamplerState(d, 0, i, D3DTADDRESS_WRAP);
        if (part) {   /* четверть точек: сдвиг сетки на свою точку из четырёх; дрожание луча у соседей разведено на четверть шага */
            static const BYTE X4[4] = { 0, 1, 1, 0 }, Y4[4] = { 0, 1, 0, 1 }, O[8] = { 0x1B, 0x72, 0xC9, 0x2D, 0xB4, 0x63, 0x9C, 0xD2 }; int f = O[frameNo >> 2 & 7] >> 2*(frameNo & 3) & 3;      /* порядок точек каждые четыре кадра другой: с постоянным часть точек при движении в такт не обновлялась никогда */ float u = (X4[f] - .5f)/skW[0]*2, w = (Y4[f] - .5f)/skH[0]*2, g[15][4]; memcpy(g, k, sizeof g); for (int j = 0; j < 3; j++) g[0][j] += u*k[1][j] - w*k[2][j];
            g[0][3] = (frameNo >> 2 & 63)*.618034f + f*.25f; g[0][3] -= (int)g[0][3]; g[10][2] = skW[0]/2; g[10][3] = skH[0]/2; g[14][0] = 1; k[14][0] = SKKQ; k[15][0] = X4[f]; k[15][1] = Y4[f]; k[15][2] = skW[0]; k[15][3] = skH[0];
            ok = skPut(d, r[sQs], skW[0]/2, skH[0]/2, lo, hi_, r[sPS], g[0], 15); if (ok) { giTex(d, 0, r[sQt], 1); giTex(d, 1, r[!a], 1); ok = skPut(d, to, skW[0], skH[0], lo, hi_, r[sMx], k[0], 16); } }
        else { giTex(d, 1, r[2*q + !a], 1); ok = skPut(d, to, skW[q], skH[q], lo, hi_, r[sPS], k[0], 15); }      /* цель не встала — не рисуем: попали бы в кадр игры */
        IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetTexture(d, 1, 0); IDirect3DDevice9_SetRenderTarget(d, 0, rt); IDirect3DDevice9_SetDepthStencilSurface(d, ds); IDirect3DStateBlock9_Apply(sb); if (ds) IDirect3DSurface9_Release(ds); if (ok) { skA[q] = a; skF[q] = frameNo; skTod[q] = tod; skTick[q] = now; memcpy(skSun[q], S, 12); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) skM[q][i][j] = k[i][j]; } }
    float old[24], st[6][4]; IDirect3DBaseTexture9 *ot = 0; DWORD m[9];
    ok = ok && !IDirect3DDevice9_GetPixelShaderConstantF(d, 200, old, 6) && !IDirect3DDevice9_GetTexture(d, 2, &ot);
    for (UINT j = 0; ok && j < 9; j++) ok = !IDirect3DDevice9_GetSamplerState(d, 2, j ? j : D3DSAMP_SRGBTEXTURE, &m[j]);
    if (!ok) { if (ot) IDirect3DBaseTexture9_Release(ot); busy = b0; IDirect3DSurface9_Release(rt); IDirect3DPixelShader9_Release(ps); return 0; }      /* рисует игра */
    st[0][0] = 1.f/e.Width; st[0][1] = 1.f/e.Height; st[0][2] = SKPART && !LB(60) && e.MultiSampleType == 4 && SKQ == 3; st[0][3] = LV(53, SKK);
    memcpy(st[1], k, 48); memcpy(st[4], k[4], 32); st[1][3] = 2*sq(skD(k[1], k[1]))/e.Width; st[2][3] = hr > 12 ? skS(20.7f, 21.9f, hr) : 1 - skS(4.4f, 5.6f, hr);
    for (int j = 0; j < 3; j++) st[3+j][3] = S[j];      /* диск в свободных C.w, Zn.w, Hz.w */
    ok = !IDirect3DDevice9_SetPixelShaderConstantF(d, 200, st[0], 6) && !IDirect3DDevice9_SetPixelShader(d, (void *)r[sUP]) && !giTex(d, 2, r[2*q + skA[q]], 1);
    if (ok) { *res = base(d, t, b, mi, nv, s, n); if (!q) skOn = frameNo; }
    IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 200, old, 6); IDirect3DDevice9_SetTexture(d, 2, ot); if (ot) IDirect3DBaseTexture9_Release(ot); for (UINT j = 1; j < 9; j++) IDirect3DDevice9_SetSamplerState(d, 2, j, m[j]); IDirect3DDevice9_SetSamplerState(d, 2, D3DSAMP_SRGBTEXTURE, m[0]); busy = b0; IDirect3DSurface9_Release(rt); IDirect3DPixelShader9_Release(ps); return ok;
}
