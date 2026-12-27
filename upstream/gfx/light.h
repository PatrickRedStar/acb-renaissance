/* ---- лучи солнца и ореолы огня (halo.h). Кадр после теней: четверть экрана, маска неба -> размытие к солнцу -> наложение -> ореолы. Цели живут отдельно от целей теней: у прежних модулей структура короче ---- */
#ifndef LRAY
#define LRAY 1.1f     /* сила лучей */
#endif
enum { l1, l2, lC, l1s, l2s, lCs, lMk, lRy, lGl, lLs, lPt }; static AoR *ltR; static int ltBad, ltOff; static UINT ltW, ltH;
static float ltDay, ltS[3], ltK, ltQ[3] = { 1, .86f, .62f }; static int ltF = -999;      /* солнце на экране (x, y, w), сила, цвет */
static float ltL[3]; static float ltD[3]; static int ltDF = -99999; static HRESULT (WINAPI *baseDP)(Dev *, D3DPRIMITIVETYPE, UINT, UINT);
/* NOOVERWRITE при чтении: без него DXVK ждёт свой поток команд. 27.12 это давало 4 мс каждый шестой кадр (acb-watch, gfx/gapwho.py) */
static HRESULT WINAPI DrawP(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) {   /* диск солнца и луны: квадрат вокруг камеры. Свет у игры не опускается ниже 35 градусов, а диск опускается, и лучи должны идти от него */
    if (uiF == frameNo) uiN++;
    if (n == 2 && !busy && frameNo - ltDF > 5 && t >= D3DPT_TRIANGLELIST) { float v[8]; IDirect3DDevice9_GetVertexShaderConstantF(d, 12, v, 1); if (!v[0] && !v[1] && !v[2]) { IDirect3DDevice9_GetVertexShaderConstantF(d, 21, v + 4, 1); IDirect3DVertexBuffer9 *b = 0; UINT o = 0, st = 0; void *x; IDirect3DDevice9_GetStreamSource(d, 0, &b, &o, &st);
        if (b) { UINT m = t == D3DPT_TRIANGLELIST ? 6 : 4; if (st >= 12 && !IDirect3DVertexBuffer9_Lock(b, o + s*st, m*st, &x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { float a[3] = { 1e9f, 1e9f, 1e9f }, z[3] = { -1e9f, -1e9f, -1e9f }, L; for (UINT i = 0; i < m; i++) { float *q = (float *)((BYTE *)x + i*st); for (int j = 0; j < 3; j++) { if (q[j] < a[j]) a[j] = q[j]; if (q[j] > z[j]) z[j] = q[j]; } } IDirect3DVertexBuffer9_Unlock(b);
            for (int j = 0; j < 3; j++) a[j] = (a[j] + z[j])*.5f; L = sq(a[0]*a[0] + a[1]*a[1] + a[2]*a[2]); float h = sq((a[0]*a[0] + a[1]*a[1])*(v[4]*v[4] + v[5]*v[5])), c = a[0]*v[4] + a[1]*v[5];
            float M[16]; IDirect3DDevice9_GetVertexShaderConstantF(d, 0, M, 4); float X = M[0]*a[0] + M[1]*a[1] + M[2]*a[2], Y = M[4]*a[0] + M[5]*a[1] + M[6]*a[2], Z = M[12]*a[0] + M[13]*a[1] + M[14]*a[2]; int mid = X*X + Y*Y < 2e-5f*Z*Z;      /* ровно в центре — это слой на весь экран, а не диск */
            if (L > .01f && L < 1e7f && h > 0 && c > .995f*h && !mid) { for (int j = 0; j < 3; j++) ltD[j] = a[j]/L; ltDF = frameNo; } } IDirect3DVertexBuffer9_Release(b); } } }
    return baseDP(d, t, s, n); }
static void ltSun(Dev *d) {   /* солнце — c52, c53 у шейдеров с каскадными тенями; c0..c3 у предмета свои, поэтому сначала в его координаты через c8..c10 */
    float v[52], p[4], s[8], l[3], C[3]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 0, v, 13) || IDirect3DDevice9_GetPixelShaderConstantF(d, 12, p, 1) || IDirect3DDevice9_GetPixelShaderConstantF(d, 52, s, 2)) return; const float *w = v + 32, *e = v + 48; float t = s[0]*s[0] + s[1]*s[1] + s[2]*s[2];
    for (int i = 0; i < 3; i++) { float q = w[4*i]*e[0] + w[4*i+1]*e[1] + w[4*i+2]*e[2] + w[4*i+3] - p[i]; if (!(q*q < .04f)) return; } if (!(t > .9f && t < 1.1f)) return; for (int i = 0; i < 3; i++) ltL[i] = s[i];      /* для контактных теней — свет самой игры, иначе они разойдутся с её тенями */
         /* глаз в мире и глаз предмета должны совпасть */
    if (frameNo - ltDF < 36000) { float h = sq((ltD[0]*ltD[0] + ltD[1]*ltD[1])*(s[0]*s[0] + s[1]*s[1])); if (ltD[0]*s[0] + ltD[1]*s[1] > .99f*h) for (int i = 0; i < 3; i++) s[i] = ltD[i]; }
    for (int i = 0; i < 3; i++) l[i] = w[i]*s[0] + w[4+i]*s[1] + w[8+i]*s[2]; for (int i = 0; i < 3; i++) { const float *m = v + (i == 2 ? 12 : 4*i); C[i] = m[0]*l[0] + m[1]*l[1] + m[2]*l[2]; }
    float u = s[4]*.3f + s[5]*.59f + s[6]*.11f, x = s[4] > s[5] ? s[4] : s[5]; if (s[6] > x) x = s[6]; if (!(x > .01f)) return; ltK = u < .2f ? 0 : u > .75f ? 1 : (u - .2f)/.55f; ltDay = s[6] > s[4] ? 0 : u*2; if (s[6] > s[4]) ltK *= .4f; for (int i = 0; i < 3; i++) ltS[i] = C[i], ltQ[i] = .5f + .5f*s[4+i]/x; ltF = frameNo; }
/* карта окружения для луж: 0,1 небо (старое и новое), 2,3 дома; 4..7 их поверхности, 8 шейдер */
static AoR *pnR; static int pnA, pnBad; static float pnE[3], cmW[12], cmE[3]; static int cmF = -99;
static void envPut(const char *n, void *p) { char e[9]; for (int i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)p >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA(n, e); }
static void pano(Dev *d) {   /* зовётся из light(): состояние сохранено, цвет кадра в ltR[lC], глубина в aoR[aZ] */
    if (pnBad || cmF != frameNo) return; if (!pnR) { pnR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *pnR); if (!pnR) return; pnR->magic = 0x314F4147; pnR->dev = d; envPut("GFX_PN", pnR); }
    if (!pnR->r[8]) { void **r = (void **)pnR->r; HRESULT h = 0; for (int i = 0; i < 4; i++) { h |= IDirect3DDevice9_CreateTexture(d, 256, 256, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) { h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[4 + i]); IDirect3DDevice9_ColorFill(d, (void *)r[4 + i], 0, 0); } } h |= IDirect3DDevice9_CreatePixelShader(d, PanoP, (void *)&r[8]); Log("лужи: карта окружения %x", h); if (FAILED(h)) { aoFree(pnR); pnBad = 1; return; } }
    float mv = 0, k[5][4], old[5][4], x = 1/256.f, v[4][6] = { { -1 - x, 1 + x, 0, 1, 0, 0 }, { 1 - x, 1 + x, 0, 1, 1, 0 }, { -1 - x, -1 + x, 0, 1, 0, 1 }, { 1 - x, -1 + x, 0, 1, 1, 1 } }; for (int i = 0; i < 3; i++) { mv += (cmE[i] - pnE[i])*(cmE[i] - pnE[i]); pnE[i] = k[3][i] = cmE[i]; } mv = sq(mv);
    for (int i = 0; i < 12; i++) k[i/4][i%4] = cmW[i]; k[4][0] = aoP[0]; k[4][1] = aoP[1]; IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 5); for (UINT i = 1; i < 8; i++) IDirect3DDevice9_SetSamplerState(d, 2, i, i < 4 ? 3 : i == 5 || i == 6); IDirect3DDevice9_SetSamplerState(d, 2, D3DSAMP_SRGBTEXTURE, 0);
    IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MINFILTER, 2); IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MAGFILTER, 2); IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)ltR->r[lC]); IDirect3DDevice9_SetTexture(d, 2, (IDirect3DBaseTexture9 *)aoR->r[aZ]); IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)pnR->r[8]); int b = !pnA;
    for (int m = 0; m < 2; m++) { k[3][3] = mv > 80 ? 0 : m ? (mv > 25 ? 0 : 1 - mv/25) : 1; k[4][2] = m; k[4][3] = .12f; IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetRenderTarget(d, 0, (IDirect3DSurface9 *)pnR->r[4 + 2*m + b]); IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)pnR->r[2*m + pnA]); IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 5); baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24); }
    pnA = b; IDirect3DDevice9_SetPixelShaderConstantF(d, 190, old[0], 5); IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetTexture(d, 1, 0); IDirect3DDevice9_SetTexture(d, 2, 0); IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MINFILTER, 1); IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MAGFILTER, 1);
}
#include "halo.h"
#include "lamp.h"
static int ltMake(Dev *d, D3DFORMAT f) {
    if (!ltR) { ltR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *ltR); if (!ltR) return 0; ltR->magic = 0x314F4147; ltR->dev = d; char e[9]; for (int i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)ltR >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_LT", e); }
    if (ltR->r[lPt]) return 1; void **r = (void **)ltR->r; HRESULT h = 0; ltW = aoW/4; ltH = aoH/4;
    for (int i = 0; i < 3; i++) { h |= IDirect3DDevice9_CreateTexture(d, i == lC ? aoW : ltW, i == lC ? aoH : ltH, 1, D3DUSAGE_RENDERTARGET, i == lC ? f : D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, (void *)&r[i], 0); if (r[i]) h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[i], 0, (void *)&r[l1s + i]); }
    h |= IDirect3DDevice9_CreatePixelShader(d, LtMk, (void *)&r[lMk]); h |= IDirect3DDevice9_CreatePixelShader(d, LtRy, (void *)&r[lRy]); h |= IDirect3DDevice9_CreatePixelShader(d, LtHa, (void *)&r[lGl]); if (IDirect3DDevice9_CreatePixelShader(d, LtLs, (void *)&r[lLs])) { r[lLs] = 0; Log("тень фонаря недоступна"); } h |= IDirect3DDevice9_CreatePixelShader(d, LtPt, (void *)&r[lPt]);
    Log("свет: %dx%d: %x", ltW, ltH, h); if (FAILED(h)) { aoFree(ltR); ltBad = 1; return 0; } return 1;
}
static void ltPass(Dev *d, IUnknown *to, int tex, int ps, UINT w, UINT h, const float *c4, const float *c5, const float *c6) {
    float x = 1.f/w, y = 1.f/h, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } }; IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetRenderTarget(d, 0, (IDirect3DSurface9 *)to);
    if (c4) IDirect3DDevice9_SetPixelShaderConstantF(d, 4, c4, 1); if (c5) IDirect3DDevice9_SetPixelShaderConstantF(d, 5, c5, 1); if (c6) IDirect3DDevice9_SetPixelShaderConstantF(d, 6, c6, 1); IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)ltR->r[tex]); IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)ltR->r[ps]); baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24);
}
static void light(Dev *d, IDirect3DSurface9 *dst, D3DFORMAT f) {   /* зовётся из ao(): состояние уже сохранено, в c0, c1 — глубина и обзор */
    if (ltBad || ltOff || !ltMake(d, f)) return; static const float N[4] = { 0 }; float s[4] = { .5f, .5f, (float)aoW/aoH, 9 }, g[4] = { 400, 0, 1/14.f, .965f }, q[4] = { ltQ[0], ltQ[1], ltQ[2], 0 }, k = 0;
    if (frameNo - ltF < 60) { float x = ltS[0], y = ltS[1], w = ltS[2]; if (w > .05f) { s[0] = .5f + .5f*x/w; s[1] = .5f - .5f*y/w; float ex = s[0] < 0 ? -s[0] : s[0] > 1 ? s[0] - 1 : 0, ey = s[1] < 0 ? -s[1] : s[1] > 1 ? s[1] - 1 : 0, o = 1 - (ex > ey ? ex : ey)*1.6f; k = o > 0 ? o*ltK : 0; } }      /* солнце за краем кадра — лучи гаснут */
#ifdef AOAB
    { static int of; if (frameNo - of > 120) { of = frameNo; Log("свет: солнце %d %d w %d, сила %d, видно %d, кадров назад %d, диск %d %d %d, цвет %d %d %d", (int)(s[0]*1000), (int)(s[1]*1000), (int)(ltS[2]*1000), (int)(ltK*1000), (int)(k*1000), frameNo - ltF, (int)(ltD[0]*1000), (int)(ltD[1]*1000), (int)(ltD[2]*1000), (int)(ltQ[0]*1000), (int)(ltQ[1]*1000), (int)(ltQ[2]*1000)); } }
#endif
    static float ks; ks += (k - ks)*.08f; if (ks < .004f) ks = 0; g[1] = ks > 0; q[3] = LRAY*ks; static float nt; float dy = frameNo - ltF < 60 ? 1 - ltDay : 1; nt += ((dy < 0 ? 0 : dy) - nt)*.03f;      /* днём огня не видно, а солнечный кирпич на него похож */
    IDirect3DDevice9_SetTexture(d, 1, 0); if (baseSR(d, dst, 0, (IDirect3DSurface9 *)ltR->r[lCs], 0, D3DTEXF_NONE)) return; for (int j = 0; j < 2; j++) { IDirect3DDevice9_SetSamplerState(d, j, D3DSAMP_MINFILTER, 2); IDirect3DDevice9_SetSamplerState(d, j, D3DSAMP_MAGFILTER, 2); } IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MINFILTER, 1); IDirect3DDevice9_SetSamplerState(d, 1, D3DSAMP_MAGFILTER, 1); pano(d);
    IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)aoR->r[aZ]); if (ks > 0) { ltPass(d, ltR->r[l1s], lC, lMk, ltW, ltH, N, s, g); IDirect3DDevice9_SetTexture(d, 1, 0); g[2] = 1/14.f; ltPass(d, ltR->r[l2s], l1, lRy, ltW, ltH, 0, s, g); g[2] = 1/168.f; g[3] = 1; ltPass(d, ltR->r[l1s], l2, lRy, ltW, ltH, 0, s, g);
    for (UINT i = 1; i < 8; i++) IDirect3DDevice9_SetSamplerState(d, 2, i, i < 4 ? 3 : i == 5 || i == 6); IDirect3DDevice9_SetSamplerState(d, 2, D3DSAMP_SRGBTEXTURE, 0); IDirect3DDevice9_SetTexture(d, 2, (IDirect3DBaseTexture9 *)aoR->r[aZ]);
    IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)ltR->r[lC]); ltPass(d, (IUnknown *)dst, l1, lPt, aoW, aoH, 0, q, 0); IDirect3DDevice9_SetTexture(d, 2, 0); } IDirect3DDevice9_SetTexture(d, 1, 0); if (ltR->r[lLs]) lamps(d, dst, dy <= 0 ? 0 : nt); halos(d, dst, nt);
}
