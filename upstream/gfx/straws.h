/* ---- Соломинки на стогах: закрывают родные квадратные заплаты целиком. Вершины берут кости у ближайшей вершины стога, поэтому шевелятся вместе с ним. Картинка — ровные отрезки из текстуры
   самого сена (ai_textures/straws.py). Готовятся по частям: сначала ищутся открытые треугольники (стог сложен из карточек, большинство закрыто другими), потом STG соломин за кадр ---- */
#include "straw_uv.h"
#ifndef STD
#define STD 1700.f    /* соломинок на м2 открытой площади */
#endif
#ifndef STL
#define STL .15f      /* средняя длина, м */
#endif
#ifndef STW
#define STW .0030f    /* полуширина, м */
#endif
#define STN 10900     /* за один вызов: номера вершин 16-битные */
#define STM 40000     /* на стог */
#define STG 1600      /* соломин за кадр */
#define STO 40        /* треугольников проверяется за кадр */
#define STT 1536      /* больше треугольников — без проверки */
typedef struct { void *vb, *ib; UINT at, s, n; DWORD sum; int chk, cnt, want, seen; IDirect3DVertexBuffer9 *v; BYTE vis[STT]; } Stk; static Stk St[8]; static IDirect3DIndexBuffer9 *stix;
static void nrm3(float *v) { float l = sq(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); l = l > 1e-6f ? 1/l : 0; v[0] *= l; v[1] *= l; v[2] *= l; }
static void crs(float *o, const float *a, const float *b) { o[0] = a[1]*b[2] - a[2]*b[1]; o[1] = a[2]*b[0] - a[0]*b[2]; o[2] = a[0]*b[1] - a[1]*b[0]; }
static float dt3(const float *a, const float *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
static DWORD mix32(DWORD x) { x ^= x >> 16; x *= 0x85ebca6bu; x ^= x >> 13; x *= 0xc2b2ae35u; return x ^ x >> 16; }      /* без перемешивания соседние соломины падали в одни и те же места карточек */
static float wav(const float *p, DWORD h) {   /* плавное поле -3..3: соломины лежат прядями, а не вразброс */
    float s = 0; for (int i = 0; i < 3; i++) { DWORD q = (h + 1)*(2*i + 3)*2654435761u; float x = p[0]*(1.1f + (q >> 28)*.09f) + p[1]*(1.1f + (q >> 24 & 15)*.09f)*(q & 1 ? -1 : 1) + p[2]*(1.1f + (q >> 20 & 15)*.09f) + (q & 1023)*.1f; x -= (int)x; if (x < 0) x += 1; s += x < .5f ? 1 - 4*x : 4*x - 3; } return s; }
static void sico(float a, float *s, float *c) { while (a > 3.1415927f) a -= 6.2831853f; while (a < -3.1415927f) a += 6.2831853f; float h = a*.5f, q = h*h, S = h*(1 - q*(1/6.f - q*(1/120.f - q/5040))), C = 1 - q*(.5f - q*(1/24.f - q/720)); *s = 2*S*C; *c = C*C - S*S; }
#define VP(q, c) (((short *)(a + (q)*32))[c]*(10/32767.f))
#define VN(q, c) (a[(q)*32 + 8 + (c)] - 127.f)
static int stHit(const BYTE *a, const WORD *x, UINT mi, UINT n, UINT self, const float *o, const float *r) {   /* луч упирается в другой треугольник ближе 1,5 м */
    for (UINT j = 0; j < n; j++) { if (j == self) continue; UINT v[3] = { x[3*j] - mi, x[3*j+1] - mi, x[3*j+2] - mi }; float A[3], e[3], g[3], p[3], t[3], q[3]; for (int i = 0; i < 3; i++) { A[i] = VP(v[0], i); t[i] = o[i] - A[i]; } if (dt3(t, t) > 4) continue; for (int i = 0; i < 3; i++) { e[i] = VP(v[1], i) - A[i]; g[i] = VP(v[2], i) - A[i]; }
        crs(p, r, g); float D = dt3(e, p); if (D < 1e-7f && D > -1e-7f) continue; D = 1/D; float u = dt3(t, p)*D; if (u < 0 || u > 1) continue; crs(q, t, e); float w = dt3(r, q)*D; if (w < 0 || u + w > 1) continue; float l = dt3(g, q)*D; if (l > .03f && l < 1.5f) return 1; }
    return 0; }
static void stBone(const BYTE *a, const UINT *v, const float *k, BYTE *o) {   /* кости и веса точки внутри треугольника: у вершин они разные, и по одной вершине соломина тонет в стогу */
    BYTE id[12]; float w[12]; int n = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { BYTE b = a[v[i]*32 + 24 + j]; float z = a[v[i]*32 + 28 + j]*k[i]; if (z <= 0) continue; int q = 0; while (q < n && id[q] != b) q++; if (q == n) { id[n] = b; w[n++] = 0; } w[q] += z; }
    int left = 255; float sum = 0; for (int i = 0; i < 4 && i < n; i++) { int m = i; for (int j = i + 1; j < n; j++) if (w[j] > w[m]) m = j; float z = w[i]; w[i] = w[m]; w[m] = z; BYTE b = id[i]; id[i] = id[m]; id[m] = b; sum += w[i]; } if (sum <= 0) return; for (int i = 3; i >= 0; i--) { int z = i < n ? (int)(w[i]*255/sum + .5f) : 0; if (!i) z = left; if (z > left) z = left; left -= z; o[i] = i < n ? id[i] : id[0]; o[4+i] = (BYTE)z; } }
static Stk *sticks(Dev *d, DWORD key, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static int fr = -1; static float A[8192]; IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st; if (!skinDecl(d) || nv > 8192 || n > 8192 || !n) return 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return 0; IDirect3DVertexBuffer9_Release(vb); if (st != 32) return 0;
    UINT at = of/32 + b + mi, k = 0; Stk *t = 0, *f = St; for (int i = 0; i < 8; i++) { if (St[i].vb == vb && St[i].at == at && St[i].s == s && St[i].n == n) t = &St[i]; if (St[i].chk < f->chk) f = &St[i]; }
    { static int sw; if (frameNo - sw > 300) { sw = frameNo; for (int i = 0; i < 8; i++) if (St[i].v && frameNo - St[i].chk > 3600) { IDirect3DVertexBuffer9_Release(St[i].v); memset(&St[i], 0, sizeof *St); if (t == &St[i]) t = 0; } } } if (!t && f->vb && frameNo - f->chk < 240) return 0;      /* адресов в 32-битной игре мало: минуту не видели — отдаём; все места заняты нужными — девятый стог остаётся родным */
    int done = t && t->want >= 0 && t->cnt == t->want; if (done && frameNo - t->chk <= 90) return t; if (fr == frameNo) return t; fr = frameNo; while (k < 4 && HAYK[k] != key) k++;
    BYTE *a, *w; WORD *x; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return 0; IDirect3DIndexBuffer9_Release(ib); D3DINDEXBUFFER_DESC xd = {0}; IDirect3DIndexBuffer9_GetDesc(ib, &xd); if (xd.Format != D3DFMT_INDEX16) return 0;
    if (IDirect3DVertexBuffer9_Lock(vb, at*32, nv*32, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; DWORD h = sumOf(a, nv, 32); int same = t && t->sum == h && t->ib == ib; if (same && done) { IDirect3DVertexBuffer9_Unlock(vb); t->chk = frameNo; return t; }
    if (!stix) { if (IDirect3DDevice9_CreateIndexBuffer(d, STN*24, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &stix, 0) || IDirect3DIndexBuffer9_Lock(stix, 0, 0, (void **)&x, 0)) { stix = 0; IDirect3DVertexBuffer9_Unlock(vb); return 0; } static const BYTE q[12] = { 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5 }; for (int j = 0; j < STN; j++) for (int i = 0; i < 12; i++) *x++ = (WORD)(6*j + q[i]); IDirect3DIndexBuffer9_Unlock(stix); }
    if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); return 0; }
    if (!t) t = f; if (!same) {
#ifdef LAB
        { char p[MAX_PATH + 24], *z = p, *e = dir; const char *y = "hay.bin"; while (*e) *z++ = *e++; while ((*z++ = *y++)) {} HANDLE f_ = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD g, hd[3] = { nv, n, mi }; if (f_ != INVALID_HANDLE_VALUE) { WriteFile(f_, hd, 12, &g, 0); WriteFile(f_, a, nv*32, &g, 0); WriteFile(f_, x, n*6, &g, 0); CloseHandle(f_); } }
#endif
        if (t->v) IDirect3DVertexBuffer9_Release(t->v); t->v = 0; t->vb = vb; t->ib = ib; t->at = at; t->s = s; t->n = n; t->sum = h; t->cnt = t->seen = 0; t->want = -1; for (UINT j = 0; j < n*3; j++) if ((UINT)(x[j] - mi) >= nv) { t->want = 0; break; } } t->chk = frameNo;
    if (t->want < 0 && n <= STT && t->seen < (int)n) { for (int c = 0; c < STO && t->seen < (int)n; c++, t->seen++) { UINT j = t->seen, v[3] = { x[3*j] - mi, x[3*j+1] - mi, x[3*j+2] - mi }; int o = 0; static const float Z[3] = { 0, 0, 1 };
            for (int q = 0; q < 3; q++) { float P[3], N[3]; for (int i = 0; i < 3; i++) { P[i] = .2f*(VP(v[0], i) + VP(v[1], i) + VP(v[2], i)) + .4f*VP(v[q], i); N[i] = VN(v[0], i) + VN(v[1], i) + VN(v[2], i); } nrm3(N); o += !stHit(a, x, mi, n, j, P, N) || (N[2] > -.3f && !stHit(a, x, mi, n, j, P, Z)); } t->vis[j] = (BYTE)o; }
        goto out; }
    if (t->want) { float sum = 0; for (UINT j = 0; j < n; j++) { UINT p = x[3*j] - mi, q = x[3*j+1] - mi, r = x[3*j+2] - mi; float e[3], g[3], c[3]; for (int i = 0; i < 3; i++) { e[i] = VP(q, i) - VP(p, i); g[i] = VP(r, i) - VP(p, i); } crs(c, e, g); sum += .5f*sq(dt3(c, c))*(n <= STT ? (t->vis[j] + 1.3f)/4.3f : 1); A[j] = sum; }
        int m = sum > .02f ? (int)(sum*STD) & ~1 : 0; if (m > STM) m = STM; if (t->want < 0) { t->want = m; if (m && IDirect3DDevice9_CreateVertexBuffer(d, m*192, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->v, 0)) { t->v = 0; t->want = 0; } Log("соломинки: %x, треугольников %d, открыто %d дм2, штук %d", key, n, (int)(sum*100), t->want); goto out; } if (m > t->want) m = t->want;      /* буфер выделен на want: больше писать некуда */
        float Cm[3] = { 0, 0, 0 }; for (UINT j = 0; j < nv; j++) for (int i = 0; i < 3; i++) Cm[i] += VP(j, i)/nv; Cm[2] -= .35f;      /* середина стога */
        DWORD keep = rs; int j0 = t->cnt, j1 = j0 + STG < m ? j0 + STG : m, half = m/2;      /* первая половина — нижний, тёмный слой, вторая — верхний */
        if (j1 > j0 && !IDirect3DVertexBuffer9_Lock(t->v, j0*192, (j1 - j0)*192, (void **)&w, 0)) { for (int j = j0; j < j1; j++) { rs = mix32(h + (DWORD)j) | 1; rnd(); int top = j >= half; float z = rnd()*sum; UINT lo = 0, hi = n - 1; while (lo < hi) { UINT c = (lo + hi)/2; if (A[c] < z) lo = c + 1; else hi = c; }
                UINT v[3] = { x[3*lo] - mi, x[3*lo+1] - mi, x[3*lo+2] - mi }; float u = rnd(), y = rnd(); if (u + y > 1) { u = 1 - u; y = 1 - y; } float o = 1 - u - y, P[3], N[3], T[3], W[3], U[3], X[3], Y[3], B[3], R0[3] = { 0, 0, 1 }, cs, sn; UINT src = o >= u && o >= y ? v[0] : u >= y ? v[1] : v[2]; for (int i = 0; i < 3; i++) { P[i] = o*VP(v[0], i) + u*VP(v[1], i) + y*VP(v[2], i); N[i] = o*VN(v[0], i) + u*VN(v[1], i) + y*VN(v[2], i); }
                nrm3(N); for (int i = 0; i < 3; i++) B[i] = P[i] - Cm[i]; nrm3(B); z = dt3(N, B); for (int i = 0; i < 3; i++) N[i] = N[i]*.5f + B[i]*(z > -.2f ? .5f : 0); nrm3(N);      /* наполовину по общей форме: края карточек прячутся */ if (N[2] > .9f || N[2] < -.9f) { R0[0] = 1; R0[2] = 0; } crs(X, R0, N); nrm3(X); crs(Y, N, X); sico(rnd() < .3f ? 6.28f*rnd() : 1.2f*wav(P, 77 + top) + (rnd() - .5f)*1.3f, &sn, &cs);
                float up = rnd(), sz = 1 - ((top ? j - half : j) + rnd())/half, L = STL*(.4f + 1.2f*sz), hw = STW*(.65f + .7f*sz);      /* от крупных к мелким: с расстоянием число убывает с конца, и пропадают лишь те, что тоньше точки экрана */
                up = !top ? up*.12f - .06f : rnd() < .08f ? .2f + up*.7f : up*.22f - .06f; for (int i = 0; i < 3; i++) T[i] = X[i]*cs + Y[i]*sn + up*N[i]; nrm3(T); crs(W, T, N); nrm3(W); crs(U, W, T);
                BYTE bn[8]; memcpy(bn, a + src*32 + 24, 8); { float bc[3] = { o, u, y }; stBone(a, v, bc, bn); } const float *g = STRAW[k][(int)(rnd()*5.99f)]; float gu = g[2] - g[0], gv = g[3] - g[1], gl = 1.8f/1024/sq(gu*gu + gv*gv), be = (rnd() - .35f)*.15f*L, bs = (rnd() - .5f)*.15f*L, lift = top ? .005f + .045f*rnd()*rnd() : .012f*rnd() - .003f;      /* изгиб: чаще вниз, к стогу */
                for (int e = 0; e < 3; e++) for (int q = -1; q < 2; q += 2, w += 32) { memcpy(w, a + src*32, 24); memcpy(w + 24, bn, 8); ((short *)w)[3] = 32767; /* это прозрачность: у краёв карточек она 0,45, и там соломины отбрасывались */ float l = L*(e*.5f - .4f), wd = hw*(1.05f - .2f*e), bd = e*e*.25f - e*.5f, M[3]; for (int i = 0; i < 3; i++) { float c = (P[i] + T[i]*l + N[i]*lift + W[i]*wd*q - (N[i]*be + W[i]*bs)*4*bd)*3276.7f; ((short *)w)[i] = (short)(c > 32767 ? 32767 : c < -32767 ? -32767 : c); M[i] = W[i]*.75f*q + U[i]*.45f + B[i]*.5f; }
                    nrm3(M); for (int i = 0; i < 3; i++) w[8+i] = (BYTE)(M[i]*127 + 127.5f); ((short *)(w + 20))[0] = (short)((g[0] + gu*e*.5f - gv*gl*q)*2047.94f); ((short *)(w + 20))[1] = (short)((g[1] + gv*e*.5f + gu*gl*q)*2047.94f); } }
            IDirect3DVertexBuffer9_Unlock(t->v); t->cnt = j1; }
        rs = keep; }
out: IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); return t;
}
static HRESULT stDraw(Dev *d, Stk *t, float q, float *c) {   /* доля q каждого слоя; картинка и шейдер уже стоят, c — тон */
    int half = t->want/2; for (int l = 0; l < 2; l++) { int m = (int)(half*(q < 1 ? q : 1)), o = l*half; if (o + m > t->cnt) m = t->cnt - o; c[3] = l ? STTOP : STLOW; IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 1); for (; m > 0; m -= STN, o += STN) { int g = m > STN ? STN : m; base(d, D3DPT_TRIANGLELIST, o*6, 0, g*6, 0, g*4); } } return 0; }
