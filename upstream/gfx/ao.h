/* ---- мягкие тени в углах и под предметами (ambient occlusion). После основного прохода игра сводит сглаженный кадр (StretchRect); тут же достаём глубину той же сцены вместе с листвой (копия в INTZ),
   считаем затенение на двух масштабах, размываем с учётом глубины и умножаем на кадр — до свечения, цветокоррекции и интерфейса. Шейдеры: gfx/ao ---- */
#include "ao_sh.h"
#ifndef AOS
#define AOS 1.2f     /* сила мелких теней, под предметами */
#endif
#ifndef AOL
#define AOL 1.8f     /* сила крупных, в углах */
#endif
#ifndef AOEV
#define AOEV 7        /* искать основной проход на каждом восьмом рисовании */
#endif
enum { aZ, aA, aB, aC, aAs, aBs, aCs, aVS, aPS, aBL, aAP, aSB, aN };
typedef struct { DWORD magic; void *dev; IUnknown *r[16]; } AoR; static AoR *aoR; static int aoZf = -9 /* кадр, в котором глубина скопирована */, aoF = -9, aoBad, aoDone = -9; static IDirect3DSurface9 *aoRT, *aoDS; static float aoP[4], aoT[4]; static UINT aoW, aoH;
static HRESULT (WINAPI *baseSR)(Dev *, IDirect3DSurface9 *, const RECT *, IDirect3DSurface9 *, const RECT *, D3DTEXTUREFILTERTYPE); static HRESULT (WINAPI *baseRs)(Dev *, D3DPRESENT_PARAMETERS *);
static void aoFree(AoR *a) { if (a) for (int i = 15; i >= 0; i--) if (a->r[i]) { IUnknown_Release(a->r[i]); a->r[i] = 0; } }
static void hzNote(Dev *d, IDirect3DSurface9 *rt); static void cam(Dev *d);
static int aoProjection(Dev *d, float *p) {
    float m[16]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 0, m, 4)) return 0; float L = m[12]*m[12] + m[13]*m[13] + m[14]*m[14], X = m[0]*m[0] + m[1]*m[1] + m[2]*m[2], Y = m[4]*m[4] + m[5]*m[5] + m[6]*m[6]; if (!(L >= 1e-8f && X >= 1e-8f && Y >= 1e-8f)) return 0;
    float A = (m[8]*m[12] + m[9]*m[13] + m[10]*m[14])/L, B = m[11] - A*m[15], ty = sq(L/Y); if (!(B <= -1e-4f && A >= .9f && A <= 1.1f && ty >= .05f && ty <= 3)) return 0;
    p[0] = A; p[1] = B; p[2] = sq(L/X); p[3] = ty; return 1;
}
static void aoCap(Dev *d) {   /* раз в кадр: куда рисуется основной проход и какой у него обзор */
    IDirect3DSurface9 *rt = 0, *ds = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (!rt) return; IDirect3DSurface9_GetDesc(rt, &e);
    if (!e.MultiSampleType && e.Format == D3DFMT_R32F && e.Width == aoW && e.Height == aoH) hzNote(d, rt);
    IDirect3DSurface9_Release(rt); if (e.MultiSampleType != 4 || e.Width < 1000) return;
    DWORD z = 0, w = 0, c = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ZENABLE, &z); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &w); IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &c); if (!z || !w || !c) return;
    float p[4]; if (!aoProjection(d, p)) return;
    IDirect3DDevice9_GetDepthStencilSurface(d, &ds); if (!ds) return; IDirect3DSurface9_Release(ds); aoP[0] = p[0]; aoP[1] = p[1]; aoT[0] = p[2]; aoT[1] = p[3]; aoT[2] = 1.f/e.Width; aoT[3] = 1.f/e.Height; aoRT = rt; aoDS = ds; aoW = e.Width; aoH = e.Height; aoF = frameNo; cam(d);
}
static int aoOpen(Dev *d) {   /* RESZ в DXVK есть, но заперт проверкой «карта AMD». Снимаем её в памяти, только в этом месте: cmp edx,RESZ; jne; test al,al; jne -> переход без условия */
    BYTE *b = (BYTE *)((DWORD)d->lpVtbl->SetRenderState & ~0xFFFFu); for (int i = 0; i < 1024 && *(WORD *)b != 0x5A4D; i++) b -= 0x10000; if (*(WORD *)b != 0x5A4D) return 0; IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)(b + *(DWORD *)(b + 0x3C)); if (h->Signature != 0x4550) return 0; BYTE *c = b + h->OptionalHeader.BaseOfCode, *e = c + h->OptionalHeader.SizeOfCode - 16;
    static const BYTE P[8] = { 0x81, 0xFA, 0x00, 0x50, 0xA0, 0x7F, 0x75, 0x04 }; for (; c < e; c++) if (*c == 0x81 && *(DWORD *)(c + 2) == 0x7FA05000) { int ok = 1; for (int i = 0; i < 8; i++) ok &= c[i] == P[i]; if (!ok) continue; DWORD *q = (DWORD *)(c + 8), v = *q, o; if ((v & 0xFFFFFF) == 0xEB9090) return 1; if ((v & 0xFFFFFF) != 0x75C084) continue;
        if (!VirtualProtect(q, 4, PAGE_EXECUTE_READWRITE, &o)) return 0; *q = 0xEB9090 | (v & 0xFF000000); VirtualProtect(q, 4, o, &o); return 1; }
    return 0; }
static int aoMake(Dev *d, D3DFORMAT f) {
    if (!aoR) { aoR = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *aoR); if (!aoR) return 0; aoR->magic = 0x314F4147; aoR->dev = d; char e[9]; for (int i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)aoR >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_AO", e); }
    if (aoR->r[aSB]) return 1; if (!aoOpen(d)) { Log("тени в углах: библиотека не узнана, выключены"); aoBad = 1; return 0; } void **r = (void **)aoR->r; HRESULT h = IDirect3DDevice9_CreateTexture(d, aoW, aoH, 1, D3DUSAGE_DEPTHSTENCIL, (D3DFORMAT)MAKEFOURCC('I','N','T','Z'), D3DPOOL_DEFAULT, (void *)&r[aZ], 0);
    for (int i = 0; i < 3; i++) { h |= IDirect3DDevice9_CreateTexture(d, aoW, aoH, 1, D3DUSAGE_RENDERTARGET, i == 2 ? f : D3DFMT_G16R16F, D3DPOOL_DEFAULT, (void *)&r[aA + i], 0); if (r[aA + i]) h |= IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)r[aA + i], 0, (void *)&r[aAs + i]); }
    h |= IDirect3DDevice9_CreateVertexShader(d, AoVS, (void *)&r[aVS]); h |= IDirect3DDevice9_CreatePixelShader(d, AoPS, (void *)&r[aPS]); h |= IDirect3DDevice9_CreatePixelShader(d, AoBl, (void *)&r[aBL]);
#ifdef AODBG
    h |= IDirect3DDevice9_CreatePixelShader(d, AODBG == 2 ? AoDz : AoDb, (void *)&r[aAP]);
#else
    h |= IDirect3DDevice9_CreatePixelShader(d, AoAp, (void *)&r[aAP]);
#endif
    h |= IDirect3DDevice9_CreateStateBlock(d, D3DSBT_ALL, (void *)&r[aSB]); Log("тени в углах: %dx%d, формат %d, обзор %d/1000, глубина %d/1000 %d/1000: %x", aoW, aoH, f, (int)(aoT[1]*1000), (int)(aoP[0]*1000), (int)(aoP[1]*1000), h); if (FAILED(h)) { aoFree(aoR); aoBad = 1; return 0; } return 1;
}
static void aoPass(Dev *d, int rt, int tex, int ps, IDirect3DSurface9 *to) {
    float x = 1.f/aoW, y = 1.f/aoH, v[4][6] = { { -1 - x, 1 + y, 0, 1, 0, 0 }, { 1 - x, 1 + y, 0, 1, 1, 0 }, { -1 - x, -1 + y, 0, 1, 0, 1 }, { 1 - x, -1 + y, 0, 1, 1, 1 } };
    IDirect3DDevice9_SetRenderTarget(d, 0, to ? to : (IDirect3DSurface9 *)aoR->r[rt]); IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)aoR->r[tex]); IDirect3DDevice9_SetPixelShader(d, (IDirect3DPixelShader9 *)aoR->r[ps]); baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24);
}
#ifdef AOAB   /* для сравнения: файл ao_snap в папке игры -> один и тот же кадр до и после теней: ao_0.raw, ao_1.raw */
static int wSnap;      /* следующий кадр рисуется без рельефа стен */
static void aoPath(char *p, const char *q) { int i = 0; while (dir[i]) { p[i] = dir[i]; i++; } while ((p[i++] = *q++)) {} }
static void aoSave(Dev *d, IDirect3DSurface9 *a, D3DFORMAT f, const char *q) { IDirect3DSurface9 *m = 0; D3DLOCKED_RECT l; char p[MAX_PATH + 16]; DWORD g; if (IDirect3DDevice9_CreateOffscreenPlainSurface(d, aoW, aoH, f, D3DPOOL_SYSTEMMEM, &m, 0)) return; if (!IDirect3DDevice9_GetRenderTargetData(d, a, m) && !IDirect3DSurface9_LockRect(m, &l, 0, D3DLOCK_READONLY)) { aoPath(p, q); HANDLE h = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); for (UINT y = 0; y < aoH; y++) WriteFile(h, (BYTE *)l.pBits + y*l.Pitch, aoW*4, &g, 0); CloseHandle(h); IDirect3DSurface9_UnlockRect(m); } IDirect3DSurface9_Release(m); }
static int stS;      /* файл st_snap -> все слои одного кадра: st_c чистый, st_a тени в углах и расстояние, st_e отражённый свет, st_q четверть кадра, st_g/st_l/st_f кадр после света, сглаживания, деталей. Разбор: ai_textures/stages.py */
static void stSave(Dev *d, IDirect3DSurface9 *a, const char *q) { D3DSURFACE_DESC e; IDirect3DSurface9 *m = 0; D3DLOCKED_RECT l; char p[MAX_PATH + 16]; DWORD g; if (!a || IDirect3DSurface9_GetDesc(a, &e)) return; UINT b = e.Format == D3DFMT_A16B16G16R16F ? 8 : 4; if (IDirect3DDevice9_CreateOffscreenPlainSurface(d, e.Width, e.Height, e.Format, D3DPOOL_SYSTEMMEM, &m, 0)) return; if (!IDirect3DDevice9_GetRenderTargetData(d, a, m) && !IDirect3DSurface9_LockRect(m, &l, 0, D3DLOCK_READONLY)) { aoPath(p, q); HANDLE h = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); for (UINT y = 0; y < e.Height; y++) WriteFile(h, (BYTE *)l.pBits + y*l.Pitch, e.Width*b, &g, 0); CloseHandle(h); IDirect3DSurface9_UnlockRect(m); } IDirect3DSurface9_Release(m); }
#endif
#include "light.h"
#include "taa.h"
#include "gi.h"
static void ao(Dev *d, IDirect3DSurface9 *dst) {
    D3DSURFACE_DESC e = {0}; IDirect3DSurface9_GetDesc(dst, &e); if (aoBad || LB(8) || e.MultiSampleType || e.Width != aoW || e.Height != aoH || frameNo - eagleFr < 3) return;
    if (!aoMake(d, e.Format)) return; IDirect3DStateBlock9 *sb = (IDirect3DStateBlock9 *)aoR->r[aSB]; IDirect3DSurface9 *rt0 = 0, *ds0 = 0; if (IDirect3DDevice9_GetRenderTarget(d, 0, &rt0) || !rt0) goto out;
    HRESULT depth = IDirect3DDevice9_GetDepthStencilSurface(d, &ds0);
    if ((depth && depth != D3DERR_NOTFOUND) || IDirect3DStateBlock9_Capture(sb)) goto out;
    int b0 = busy; busy = 1; IDirect3DDevice9_SetRenderTarget(d, 0, aoRT); IDirect3DDevice9_SetDepthStencilSurface(d, aoDS); IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)aoR->r[aZ]); IDirect3DDevice9_SetRenderState(d, D3DRS_POINTSIZE, 0x7FA05000); IDirect3DDevice9_SetRenderState(d, D3DRS_POINTSIZE, 0x3F800000); aoZf = frameNo;      /* RESZ: глубина сглаженной цели -> обычная текстура */
    IDirect3DDevice9_SetRenderTarget(d, 0, (IDirect3DSurface9 *)aoR->r[aAs]); IDirect3DDevice9_SetDepthStencilSurface(d, 0); baseSR(d, dst, 0, (IDirect3DSurface9 *)aoR->r[aCs], 0, D3DTEXF_NONE);
    static const DWORD Q[][2] = { { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_ADAPTIVETESS_Y, 0 } };
    for (UINT i = 0; i < sizeof Q/8; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); static const DWORD S[][2] = { { D3DSAMP_ADDRESSU, 3 }, { D3DSAMP_ADDRESSV, 3 }, { D3DSAMP_MINFILTER, 1 }, { D3DSAMP_MAGFILTER, 1 }, { D3DSAMP_MIPFILTER, 0 }, { D3DSAMP_SRGBTEXTURE, 0 }, { D3DSAMP_MIPMAPLODBIAS, 0 } }; for (int j = 0; j < 2; j++) for (UINT i = 0; i < sizeof S/8; i++) IDirect3DDevice9_SetSamplerState(d, j, S[i][0], S[i][1]);
    float k[5][4] = { { aoP[0], aoP[1] }, { aoT[0], aoT[1], aoT[2], aoT[3] }, { .35f, 1.5f, .5f*aoH/aoT[1], .13f*aoH }, { AOS, AOL, 45, 1/90.f }, { aoT[2] } }; IDirect3DDevice9_SetPixelShaderConstantF(d, 0, k[0], 5); IDirect3DDevice9_SetVertexShader(d, (IDirect3DVertexShader9 *)aoR->r[aVS]); IDirect3DDevice9_SetFVF(d, D3DFVF_XYZW | D3DFVF_TEX1);
    aoPass(d, aAs, aZ, aPS, 0); IDirect3DDevice9_SetTexture(d, 0, 0); aoPass(d, aBs, aA, aBL, 0); k[4][0] = 0; k[4][1] = aoT[3]; IDirect3DDevice9_SetPixelShaderConstantF(d, 4, k[4], 1); IDirect3DDevice9_SetTexture(d, 0, 0); aoPass(d, aAs, aB, aBL, 0);
    IDirect3DDevice9_SetTexture(d, 1, (IDirect3DBaseTexture9 *)aoR->r[aC]); 
#ifdef AOAB   /* файл gi_snap -> один и тот же кадр без отражённого света (gi_0.raw) и с ним (gi_1.raw) */
    int gs = 0; { static int of; if (frameNo - of > 20) { of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "gi_snap"); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0x04000000, 0); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); gs = 1; } } }
    if (gs) { giTex(d, 0, aoR->r[aA], 0); giTex(d, 1, aoR->r[aC], 0); aoPass(d, 0, aA, aAP, dst); aoSave(d, dst, e.Format, "gi_0.raw"); }
#endif
#ifdef AOAB
    { static int of; stS = 0; if (frameNo - of > 20) { of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "st_snap"); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0x04000000, 0); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); stS = 1; stSave(d, (IDirect3DSurface9 *)aoR->r[aCs], "st_c.raw"); stSave(d, (IDirect3DSurface9 *)aoR->r[aAs], "st_a.raw"); } } }
#endif
    if (!gi(d, dst)) { giTex(d, 0, aoR->r[aA], 0); giTex(d, 1, aoR->r[aC], 0); aoPass(d, 0, aA, aAP, dst); }
#ifdef AOAB
    if (gs) aoSave(d, dst, e.Format, "gi_1.raw");
#endif
#ifdef AOAB
    if (stS) stSave(d, dst, "st_g.raw");
#endif
    light(d, dst, e.Format); taa(d, dst);
#ifdef AOAB
    if (stS) stSave(d, dst, "st_l.raw");
    if (gs) aoSave(d, dst, e.Format, "cl_0.raw");
#endif
    clar(d, dst);
#ifdef AOAB
    if (stS) stSave(d, dst, "st_f.raw");
    if (gs) aoSave(d, dst, e.Format, "cl_1.raw");
#endif
    busy = b0;
#ifdef AOAB
    if (wSnap) { wSnap = 0; aoSave(d, dst, e.Format, "ao_2.raw"); }
    { static int of; if (frameNo - of > 20) { of = frameNo; char p[MAX_PATH + 16]; aoPath(p, "ao_snap"); HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0x04000000 /* удалить после закрытия */, 0); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); aoSave(d, (IDirect3DSurface9 *)aoR->r[aCs], e.Format, "ao_0.raw"); aoSave(d, dst, e.Format, "ao_1.raw"); wSnap = 1; } } }
#endif
    IDirect3DDevice9_SetTexture(d, 0, 0); IDirect3DDevice9_SetTexture(d, 1, 0);
    if (rt0) IDirect3DDevice9_SetRenderTarget(d, 0, rt0); IDirect3DDevice9_SetDepthStencilSurface(d, ds0); IDirect3DStateBlock9_Apply(sb);
out: if (rt0) IDirect3DSurface9_Release(rt0); if (ds0) IDirect3DSurface9_Release(ds0);
}
static HRESULT WINAPI SRect(Dev *d, IDirect3DSurface9 *a, const RECT *ra, IDirect3DSurface9 *b, const RECT *rb, D3DTEXTUREFILTERTYPE f) { HRESULT r = baseSR(d, a, ra, b, rb, f); if (!r && b && a == aoRT && aoF == frameNo && aoDone != frameNo) { aoDone = frameNo; ao(d, b); } return r; }
static AoR *cgR, *skR, *dfR, *smR; static int cgBad, skBad, dfBad, smBad, smF;
static void sunForget(void);
static void aoForget(void) {
    hzForget(); sunForget();
    aoBad = ltBad = taBad = giBad = pnBad = cxBad = cgBad = skBad = dfBad = smBad = 0; smF = -9;
    aoF = aoZf = aoDone = cmF = taF = giF = fdLast = lsF = hsF = -99;
    ltF = -999; aoRT = aoDS = 0; nls = nhs = 0;
#ifndef NOCLOTH
    hrF = -99;
#endif
}
static HRESULT WINAPI Rset(Dev *d, D3DPRESENT_PARAMETERS *p) {
    farClear(); aoFree(aoR); aoFree(ltR); aoFree(pnR); aoFree(taR); aoFree(giR); aoFree(cxR); aoFree(cgR); aoFree(skR); aoFree(dfR); if (smR) { IDirect3DDevice9_SetTexture(d, 13, 0); aoFree(smR); }
    aoForget(); return baseRs(d, p);
}
