/* ---- лужи и вода: поверх родной лужи рисуется та же сетка с отражением. Цвет и глубина — из прошлого кадра (ltR[lC], aoR[aZ]), поэтому и матрица нужна прошлого кадра ---- */
#ifndef WETS
#define WETS 1.f      /* сила отражения */
#endif
static float cmP[12]; static int cmPF = -99; static IDirect3DPixelShader9 *wtPS[4]; static IDirect3DTexture9 *wtN; static int wtBad, wtOff, wtSk;
static int camRead(Dev *d, float *o, float *e) {   /* мир -> x, y, w. Матрица у предмета своя, поэтому снимаем с неё место предмета (c8..c10) */
    float v[52]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 0, v, 13) || IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1)) return 0; const float *w = v + 32, *l = v + 48; float k = w[0]*w[0] + w[4]*w[4] + w[8]*w[8]; if (!(k > 1e-6f)) return 0;
    for (int i = 0; i < 3; i++) { float q = w[4*i]*l[0] + w[4*i+1]*l[1] + w[4*i+2]*l[2] + w[4*i+3] - e[i]; if (!(q*q < .0025f)) return 0; }
    for (int i = 0; i < 3; i++) { const float *m = v + (i == 2 ? 12 : 4*i); float t = m[3]; for (int j = 0; j < 3; j++) { o[4*i+j] = (m[0]*w[4*j] + m[1]*w[4*j+1] + m[2]*w[4*j+2])/k; t -= o[4*i+j]*w[4*j+3]; } o[4*i+3] = t; }
    { float q = o[8]*e[0] + o[9]*e[1] + o[10]*e[2] + o[11]; if (!(q*q < .01f)) {      /* у реки игра сперва рисует зеркальный вид: глаз тот же, а камера под водой. У своей камеры глубина глаза 0 */
#ifdef WETLOG
        static int mf; if (frameNo - mf > 600) { mf = frameNo; Log("камера: зеркальный вид пропущен, глубина глаза %d см", (int)(q*100)); }
#endif
        return 0; } }
    return 1;
}
static void cam(Dev *d) {
    float o[12], e[4]; if (cmF == frameNo || !camRead(d, o, e)) return;
    for (int i = 0; i < 12; i++) { cmP[i] = cmW[i]; cmW[i] = o[i]; } cmPF = cmF; cmF = frameNo; for (int i = 0; i < 3; i++) cmE[i] = e[i];
}
static int wetOf(const DWORD *k, DWORD used) { for (UINT j = 0; j < sizeof WETK/sizeof *WETK; j++) for (int i = 0; i < 2; i++) if (k[i] && k[i] == WETK[j].k && (used >> i & 1)) return WETK[j].p ? 2 : 1; return 0; }      /* 2 — лужа с картой воды, 1 — вода */
static int wetScan(IDirect3DPixelShader9 *ps, int *cube) {   /* в каком TEXCOORD место в мире; 0 — не подходит */
    static DWORD a[4096]; UINT sz = sizeof a; int in[16], r = 0; for (int i = 0; i < 16; i++) in[i] = -1; *cube = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0;
    for (UINT i = 1; i < sz/4 && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } if (op == 0x1F) { DWORD u = a[i+1], v = a[i+2]; if ((v & 0x70001800) == 0x10000000 && (u & 31) == 5) in[u >> 16 & 15] = v & 0x7FF; if ((v & 0x70001800) == 0x20000800 && (u >> 27 & 15) == 3) *cube = 1; }
        if (op == 2 && !r) for (int q = 2; q < 4; q++) if ((a[i+q] & 0x700018FF) == 0x2000000C && (a[i+5-q] & 0x70001800) == 0x10000000) for (int j = 1; j < 4; j++) if (in[j] >= 0 && in[j] == (int)(a[i+5-q] & 0x7FF)) r = j; i += 1 + (a[i] >> 24 & 15); } return r; }
/* игра кладёт на некоторые лужи ещё и прозрачный квадрат «воды» для ряби, и его края видны. Своя рябь уже есть, поэтому квадрат рядом с лужей и на её высоте не рисуем */
typedef struct { void *v; UINT o, s; int x, y; float p[3]; int kind, fr, a, z; } Wpl; static Wpl Wp[96], *wpCur;
/* под многими лужами в той же сетке лежит отдельный прямоугольник-подложка. Родная краска его прячет, а отражение легло бы дважды: считаем такие пары треугольников в начале (a) и в конце (z) */
static int padQuad(const WORD *x, UINT n, UINT i) { for (UINT j = 0; j < 3*n; j++) if (j/3 != i && j/3 != i + 1) for (int k = 0; k < 6; k++) if (x[j] == x[3*i+k]) return 0; return 1; }
static void wetPad(Dev *d, Wpl *e, UINT s, UINT n) {
    e->a = e->z = 0; if (n < 10 || n > 600) return; IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; D3DINDEXBUFFER_DESC c; WORD *x; IDirect3DIndexBuffer9_GetDesc(ib, &c);
    if (c.Format == D3DFMT_INDEX16 && !IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { int a = 0, z = 0; while (a + 2 < (int)n && padQuad(x, n, a)) a += 2; while (a + z + 2 < (int)n && padQuad(x, n, n - z - 2)) z += 2; IDirect3DIndexBuffer9_Unlock(ib); if ((int)n - a - z >= 8) { e->a = a; e->z = z; } } IDirect3DIndexBuffer9_Release(ib);
}
static int wetSkip(Dev *d, const DWORD *key, INT b, UINT mi, UINT s, UINT n) {
    wpCur = 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return 0; IDirect3DPixelShader9_Release(ps); int kind = wetOf(key, samples(ps)); DWORD bl = 0;
#ifndef WETLOG
    if (kind == 1 && n > 60) return 0;
#endif
    if (!kind) return 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl); if (!bl) return 0;
    IDirect3DVertexBuffer9 *v = 0; UINT o = 0, st = 0; IDirect3DDevice9_GetStreamSource(d, 0, &v, &o, &st); if (!v) return 0; IDirect3DVertexBuffer9_Release(v); if (st < 8) return 0; float w[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, w, 3); o += (b + mi)*st; int x = (int)(w[3]*8), y = (int)(w[7]*8); Wpl *e = 0, *f = Wp;
    for (int i = 0; i < 96; i++) { if (Wp[i].v == v && Wp[i].o == o && Wp[i].s == s && Wp[i].x == x && Wp[i].y == y) { e = &Wp[i]; break; } if (Wp[i].fr < f->fr) f = &Wp[i]; }
    if (!e) { static int fr; if (fr == frameNo) return 0; fr = frameNo; Bdc *q = bushDecl(d); short *a; if (!q || q->p < 0 || IDirect3DVertexBuffer9_Lock(v, o, st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; short *c = (short *)((BYTE *)a + q->p); float k = (c[3] < 0 ? -c[3] : c[3])*3.81481e-06f, l[3] = { c[0]*k, c[1]*k, c[2]*k }; IDirect3DVertexBuffer9_Unlock(v); e = f; e->v = v; e->o = o; e->s = s; e->x = x; e->y = y; e->kind = kind; if (kind == 2) wetPad(d, e, s, n); for (int i = 0; i < 3; i++) e->p[i] = w[4*i]*l[0] + w[4*i+1]*l[1] + w[4*i+2]*l[2] + w[4*i+3];
#ifdef WETLOG
        { float bd = 1e9f, bz = 0; for (int i = 0; i < 96; i++) if (Wp[i].kind == 2 && &Wp[i] != e) { float X = Wp[i].p[0] - e->p[0], Y = Wp[i].p[1] - e->p[1], D2 = X*X + Y*Y; if (D2 < bd) { bd = D2; bz = e->p[2] - Wp[i].p[2]; } } Log("вода: вид %d, треугольников %d, картинки %08x %08x, точка %d %d %d см, до лужи %d см, выше неё на %d см, подложек %d+%d", kind, n, key[0], key[1], (int)(e->p[0]*100), (int)(e->p[1]*100), (int)(e->p[2]*100), bd < 1e8f ? (int)(sq(bd)*100) : -1, (int)(bz*100), e->a/2, e->z/2); }
#endif
    }
#ifdef WETLOG
    if (kind == 1 && n > 60) return 0;
#endif
    e->fr = frameNo;
#ifdef WETLOG
    { static int wf; if (cmF >= frameNo - 1 && frameNo - wf > 30) { wf = frameNo; float bd[3] = { 1e9f, 1e9f, 1e9f }; Wpl *bw[3] = {0}; for (int i = 0; i < 96; i++) if (Wp[i].v && frameNo - Wp[i].fr < 60) { float X = Wp[i].p[0] - cmE[0], Y = Wp[i].p[1] - cmE[1], D2 = X*X + Y*Y; int c = Wp[i].kind == 1 ? 0 : 1; if (D2 < bd[c]) { bd[c] = D2; bw[c] = &Wp[i]; } }
        Log("где: глаз %d %d %d дм, взгляд %d %d, квадрат %d %d (%d дм), лужа %d %d (%d дм)", (int)(cmE[0]*10), (int)(cmE[1]*10), (int)(cmE[2]*10), (int)(cmW[8]*100), (int)(cmW[9]*100), bw[0] ? (int)(bw[0]->p[0]*10) : 0, bw[0] ? (int)(bw[0]->p[1]*10) : 0, bw[0] ? (int)(sq(bd[0])*10) : -1, bw[1] ? (int)(bw[1]->p[0]*10) : 0, bw[1] ? (int)(bw[1]->p[1]*10) : 0, bw[1] ? (int)(sq(bd[1])*10) : -1); } }
#endif
    if (kind == 2) { wpCur = e; return 0; } for (int i = 0; i < 96; i++) if (Wp[i].kind == 2 && frameNo - Wp[i].fr < 600) { float X = Wp[i].p[0] - e->p[0], Y = Wp[i].p[1] - e->p[1], Z = Wp[i].p[2] - e->p[2]; if (X*X + Y*Y < 36 && Z*Z < .09f) return 1; } return 0;
}
typedef struct { IDirect3DPixelShader9 *ps; int pos; } Wsc; static Wsc Wc[64]; static int nwc;
#ifdef WETLOG
static void wetMesh(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {   /* один раз на сетку: сырые точки и треугольники в журнал */
    static UINT seen[40]; static int ns; for (int i = 0; i < ns; i++) if (seen[i] == n*65536 + nv) return; if (ns == 40) return; seen[ns++] = n*65536 + nv; IDirect3DVertexDeclaration9 *vd = 0; D3DVERTEXELEMENT9 el[32]; UINT ne = 32; IDirect3DDevice9_GetVertexDeclaration(d, &vd); if (!vd) return; IDirect3DVertexDeclaration9_GetDeclaration(vd, el, &ne); IDirect3DVertexDeclaration9_Release(vd);
    IDirect3DVertexBuffer9 *v = 0; UINT o = 0, st = 0; IDirect3DDevice9_GetStreamSource(d, 0, &v, &o, &st); if (!v) return; IDirect3DVertexBuffer9_Release(v); IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; IDirect3DIndexBuffer9_Release(ib); D3DINDEXBUFFER_DESC de; IDirect3DIndexBuffer9_GetDesc(ib, &de); if (de.Format != D3DFMT_INDEX16) return;
    DWORD q[6]; static const D3DRENDERSTATETYPE R[] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ZFUNC, D3DRS_DEPTHBIAS, D3DRS_CULLMODE, D3DRS_STENCILENABLE }; for (int i = 0; i < 6; i++) IDirect3DDevice9_GetRenderState(d, R[i], &q[i]); D3DSURFACE_DESC sd = {0}; if (aoDS) IDirect3DSurface9_GetDesc(aoDS, &sd);
    Log("сетка: треугольников %d точек %d шаг %d альфа-проверка %d порог %d глубина %d сдвиг %x обход %d трафарет %d формат глубины %d", n, nv, st, q[0], q[1], q[2], q[3], q[4], q[5], sd.Format); for (UINT i = 0; i < ne && el[i].Stream != 255; i++) Log("сетка-поле: смещение %d тип %d смысл %d номер %d", el[i].Offset, el[i].Type, el[i].Usage, el[i].UsageIndex);
    BYTE *a; WORD *x; char h[260]; if (!IDirect3DVertexBuffer9_Lock(v, o + (b + mi)*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { for (UINT i = 0; i < nv && i < 400; i++) { int k = 0; for (UINT j = 0; j < st && j < 64; j++) { h[k++] = "0123456789abcdef"[a[i*st+j] >> 4]; h[k++] = "0123456789abcdef"[a[i*st+j] & 15]; } h[k] = 0; Log("сетка-т %d %d %s", n, i, h); } IDirect3DVertexBuffer9_Unlock(v); }
    if (!IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { for (UINT i = 0; i < n; i++) Log("сетка-и %d %d %d %d", n, x[3*i] - mi, x[3*i+1] - mi, x[3*i+2] - mi); IDirect3DIndexBuffer9_Unlock(ib); }
}
#endif
static void wet(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {   /* зовётся сразу после родной лужи, все состояния ещё её */
    if (wtBad || wtOff || LB(11) || !aoR || !ltR || !ltR->r[lC] || !aoR->r[aZ] || !pnR || !pnR->r[8] || aoF < frameNo - 1 || aoDone < frameNo - 2 || frameNo - eagleFr < 3) return; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; IDirect3DPixelShader9_Release(ps);
    int kind = wetOf(key, samples(ps)); if (!kind) return;
#ifdef WETLOG
    if (kind == 2 && n < 400) wetMesh(d, b, mi, nv, s, n);
#endif
    Wsc *c = 0; for (int i = 0; i < nwc; i++) if (Wc[i].ps == ps) c = &Wc[i]; if (!c) { if (nwc == 64) return; int cu; c = &Wc[nwc++]; c->ps = ps; c->pos = wetScan(ps, &cu); int p0 = c->pos; if (!cu && kind == 2) c->pos = 0;      /* у реки кубической карты нет, а у лужи без неё место в мире не найти */ IDirect3DPixelShader9_AddRef(ps); Log("лужи: шейдер %x, вид %d, место в TEXCOORD%d, куб %d, треугольников %d", ps, kind, p0, cu, n); if (kind == 2) for (int i = 53; i < 153; i++) { if (i == 55) i = 128; float q[4]; IDirect3DDevice9_GetPixelShaderConstantF(d, i, q, 1); Log("река: c%d тысячных %d %d %d %d", i, (int)(q[0]*1000), (int)(q[1]*1000), (int)(q[2]*1000), (int)(q[3]*1000)); }      /* волна и блик солнца: по этим числам правится блик, очередь п. 36 */ } if (!c->pos) return;
    IDirect3DSurface9 *rt = 0; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) IDirect3DSurface9_Release(rt); if (rt != aoRT) return; cam(d); if (cmF != frameNo || cmPF < frameNo - 2) return;
    if (!wtN) { wtN = load(d, "gfx_hd\\\\2024434d.tex"); if (!wtN) { wtBad = 1; return; } } if (!wtPS[c->pos]) { static DWORD o[sizeof WetP/4]; for (UINT i = 0; i < sizeof WetP/4; i++) o[i] = WetP[i]; for (UINT i = 1; o[i] != 0xFFFF; ) { DWORD op = o[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (o[i] >> 16 & 0x7FFF); continue; } if (op == 0x1F && o[i+1] == 0x80010005) o[i+1] = 0x80000005 | c->pos << 16; i += 1 + (o[i] >> 24 & 15); } HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &wtPS[c->pos]); Log("лужи: отражение для TEXCOORD%d: %x", c->pos, h); if (h) { wtBad = 1; return; } } if (!ripe(wtPS[c->pos])) return;
#ifdef AOAB
    { static int of, cnt; static float mn; float w_[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 12, w_, 1); float v_[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, v_, 3); float x_ = v_[3] - cmE[0], y_ = v_[7] - cmE[1], r_ = sq(x_*x_ + y_*y_), P_[3]; for (int i = 0; i < 3; i++) P_[i] = cmW[4*i]*v_[3] + cmW[4*i+1]*v_[7] + cmW[4*i+2]*v_[11] + cmW[4*i+3]; if (P_[2] < 2.5f || P_[0] > .75f*P_[2] || P_[0] < -.75f*P_[2] || P_[1] > .6f*P_[2] || P_[1] < -.8f*P_[2]) r_ = 9999; if (frameNo - of > 30) { if (cnt) Log("лужи: рисований %d, ближняя %d дм, вид %d", cnt, (int)(mn*10), kind); of = frameNo; cnt = 0; mn = 1e6f; } cnt++; if (r_ < mn) mn = r_; char p_[MAX_PATH + 16]; static int ofo; if (frameNo - ofo > 12) { ofo = frameNo; aoPath(p_, "wet_off"); HANDLE f_ = CreateFileA(p_, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); wtSk = f_ != INVALID_HANDLE_VALUE; if (wtSk) CloseHandle(f_); } if (wtSk || wSnap) return; }
#endif
    int own1 = samples(ps) >> 1 & 1;      /* река вторую картинку не читает: в s1 остаётся чужая, прозрачность из неё брать нельзя */
    float k[7][4], old[7][4], fg[4]; for (int i = 0; i < 12; i++) k[i/4][i%4] = cmP[i]; IDirect3DDevice9_GetPixelShaderConstantF(d, 16, fg, 1); static float tm; static int tf; if (tf != frameNo) { tm += (frameNo - tf < 10 ? frameNo - tf : 1)/60.f; tf = frameNo; if (tm > 3000) tm = 0; }
    for (int i = 0; i < 3; i++) k[3][i] = cmE[i]; k[3][3] = tm; k[4][0] = aoP[0]; k[4][1] = aoP[1]; k[4][2] = kind == 2; { float q_[4]; IDirect3DDevice9_GetPixelShaderConstantF(d, 134, q_, 1); k[4][3] = own1 && q_[3] > 0 && q_[3] < 8 ? q_[3] : 1; } k[5][0] = kind == 2 ? .035f : LV(29, .1f); k[5][1] = kind == 2 ? .55f : .22f; k[5][2] = kind == 2 ? WETS : LV(28, 4.f)*WETS; k[5][3] = kind == 2 ? 1/45.f : 1/LV(27, 260.f);      /* река видна издалека, лужа — нет */ for (int i = 0; i < 4; i++) k[6][i] = fg[i];
    static const DWORD Q[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SRCBLEND, D3DBLEND_SRCALPHA }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_ZFUNC, D3DCMP_LESSEQUAL }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_COLORWRITEENABLE, 7 }, { D3DRS_COLORWRITEENABLE1, 0 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 } };
    enum { NQ = sizeof Q/8 }; DWORD q0[NQ], sm[7][7]; static const D3DSAMPLERSTATETYPE T[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE, D3DSAMP_MIPMAPLODBIAS }; IDirect3DBaseTexture9 *ot[7] = {0}; busy = 1;
    IDirect3DBaseTexture9 *mk = 0, *al = 0; IDirect3DDevice9_GetTexture(d, 2, &mk); IDirect3DDevice9_GetTexture(d, 1, &al); IDirect3DBaseTexture9 *nt[7] = { mk, (void *)aoR->r[aZ], (void *)ltR->r[lC], (void *)wtN, own1 ? al : (void *)wtN, (void *)pnR->r[pnA], (void *)pnR->r[2 + pnA] };
    for (UINT i = 0; i < NQ; i++) { IDirect3DDevice9_GetRenderState(d, Q[i][0], &q0[i]); IDirect3DDevice9_SetRenderState(d, Q[i][0], Q[i][1]); } for (int j = 0; j < 7; j++) { IDirect3DDevice9_GetTexture(d, j, &ot[j]); IDirect3DDevice9_SetTexture(d, j, nt[j]); for (int i = 0; i < 7; i++) { IDirect3DDevice9_GetSamplerState(d, j, T[i], &sm[j][i]); if (j) IDirect3DDevice9_SetSamplerState(d, j, T[i], i < 2 ? (j == 3 || j == 4 ? 1 : 3) : i < 4 ? (j == 1 ? 1 : 2) : i == 4 ? (j == 3 || j == 4 ? 2 : 0) : 0); } }
    IDirect3DDevice9_GetPixelShaderConstantF(d, 190, old[0], 7); IDirect3DDevice9_SetPixelShaderConstantF(d, 190, k[0], 7); IDirect3DDevice9_SetPixelShader(d, wtPS[c->pos]); { int q = kind == 2 && wpCur, a = q ? wpCur->a : 0, z = q ? wpCur->z : 0; base(d, t, b, mi, nv, s + 3*a, n - a - z); } IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 190, old[0], 7);
    for (int j = 0; j < 7; j++) { IDirect3DDevice9_SetTexture(d, j, ot[j]); if (ot[j]) IDirect3DBaseTexture9_Release(ot[j]); for (int i = 0; i < 7; i++) IDirect3DDevice9_SetSamplerState(d, j, T[i], sm[j][i]); } for (UINT i = 0; i < NQ; i++) IDirect3DDevice9_SetRenderState(d, Q[i][0], q0[i]); if (mk) IDirect3DBaseTexture9_Release(mk); if (al) IDirect3DBaseTexture9_Release(al); busy = 0;
}
