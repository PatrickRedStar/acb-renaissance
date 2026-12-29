/* Трава из отдельных травинок (blades), рельеф камней мостовой слоями (shells), мягкая тень облаков, светлое орлиное зрение. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
void *memset(void *d, int c, size_t n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
int _fltused;
#ifndef NL
#define NL 14
#endif
#ifndef FAR_
#define FAR_ 70.f   /* докуда растёт трава, метры */
#endif
#ifndef HG
#define HG 0.13f      /* метры */
#endif
typedef IDirect3DDevice9 Dev; typedef HRESULT (WINAPI *DIP)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
/* DXVK молча отдаёт только начало шейдера, если буфер мал. Обрезанный код нельзя ни разбирать, ни создавать: на двух шейдерах игры длиннее 4096 слов сборщик падал (27.12). При копировании размер остаётся входным — передаём уже измеренный. */
static HRESULT psCode(IDirect3DPixelShader9 *s, void *a, UINT *z) { UINT n = 0; HRESULT h = s->lpVtbl->GetFunction(s, 0, &n); return h ? h : n > *z || n < 8 || n % 4 ? E_FAIL : (*z = n, s->lpVtbl->GetFunction(s, a, z)); }
static HRESULT vsCode(IDirect3DVertexShader9 *s, void *a, UINT *z) { UINT n = 0; HRESULT h = s->lpVtbl->GetFunction(s, 0, &n); return h ? h : n > *z || n < 8 || n % 4 ? E_FAIL : (*z = n, s->lpVtbl->GetFunction(s, a, z)); }
#undef IDirect3DPixelShader9_GetFunction
#undef IDirect3DVertexShader9_GetFunction
#define IDirect3DPixelShader9_GetFunction(p, a, z) psCode(p, a, z)
#define IDirect3DVertexShader9_GetFunction(p, a, z) vsCode(p, a, z)
static DIP base; static DWORD (WINAPI *HdKey)(void *); static void (*Log)(const char *, ...); static struct { DWORD key; IDirect3DTexture9 *t; } M[] = { { 0 }, { 0x63a77228 }, { 0x584b42e4 }, { 0x6b26fbfc }, { 0xf7a68476 } };   /* [0] трава, дальше камни мостовых: карта gfx_hd\h_<ключ>.tex */
#define NM 5
#ifndef SNL
#define SNL 8
#endif
#define STEPS 14
#ifndef SHG
#define SHG 0.045f     /* высота камней, метры */
#endif
#ifndef SFAR
#define SFAR 40.f
#endif
#ifndef CLOUD
#define CLOUD 35       /* сила тени облаков, % от исходной */
#endif
static HRESULT psGet(Dev *d, IDirect3DPixelShader9 **p);
#undef IDirect3DDevice9_GetPixelShader
#define IDirect3DDevice9_GetPixelShader(d, p) psGet(d, p)      /* gfx/sun.h */
static char dir[MAX_PATH]; static int busy;
static const DWORD G[] = { 0x329d5179, 0xd4ecb66c, 0xeb175ca6, 0xa879af01, 0xaca683d3, 0x723e2b39, 0xc09da60f, 0xad2142e5, 0x69979322, 0xdf62f9c0, 0xc7a0b059, 0xb52b6b96 }; enum { NG = 12 };
/* время кадра на посадку травы (ftG) и разбор предметов (ftC), в тактах; пределы ниже держат кадр ровным */
static unsigned long long ftG, ftC; static unsigned long long tsc(void) { unsigned a, b; __asm__ volatile("rdtsc" : "=a"(a), "=d"(b)); return (unsigned long long)b << 32 | a; }
#define MS 4700000ull
#define T0 unsigned long long t0_ = tsc();
#define T1(x) x += tsc() - t0_;
#ifdef FT
static unsigned long long ftL; static int ftB[5], ftN, ftWorst, ftWG, ftWC; static int us(unsigned long long t) { return (int)((float)(unsigned)(t >> 8)*256/4700); }
static void ftTick(void) { unsigned long long t = tsc(); if (ftL) { int u = us(t - ftL), g = us(ftG), c = us(ftC); ftB[u < 18500 ? 0 : u < 22000 ? 1 : u < 30000 ? 2 : u < 50000 ? 3 : 4]++; if (u > ftWorst) { ftWorst = u; ftWG = g; ftWC = c; } if (u > 25000) Log("рывок: кадр %d мс, посадка травы %d мкс, предметы %d мкс", u/1000, g, c); if (++ftN == 300) { Log("кадры за 300: ровно %d, до 22 мс %d, до 30 мс %d, до 50 мс %d, дольше %d; худший %d мс (трава %d мкс, предметы %d мкс)", ftB[0], ftB[1], ftB[2], ftB[3], ftB[4], ftWorst/1000, ftWG, ftWC); ftN = ftWorst = 0; for (int i = 0; i < 5; i++) ftB[i] = 0; } } ftL = t; ftG = ftC = 0; }
#else
static void ftTick(void) { ftG = ftC = 0; }
#endif
static float sinf_(float x) { float k = x*.15915494f; int i = (int)k; if (i > k) i--; x = (k - i)*2 - 1; float a = x < 0 ? -x : x, y = 4*x*(1 - a); return -(.225f*(y*(y < 0 ? -y : y) - y) + y); }     /* погрешность 0,001; fsin на каждую травинку давал рывки */
static void soft(Dev *d) {   /* тень облаков: осветляем саму текстуру (DXT1), иначе день и ночь скачут каждые несколько секунд */
    static BYTE mark[64]; IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 14, &x); if (!x) return; IDirect3DTexture9 *t = (void *)x; D3DSURFACE_DESC q; D3DLOCKED_RECT r;
    if (IDirect3DBaseTexture9_GetType(x) != D3DRTYPE_TEXTURE || IDirect3DTexture9_GetLevelDesc(t, 0, &q) || q.Format != D3DFMT_DXT1 || q.Width != 256 || q.Height != 256 || q.Pool != D3DPOOL_MANAGED) goto end;
    if (IDirect3DTexture9_LockRect(t, 0, &r, 0, D3DLOCK_READONLY)) goto end; int same = 1; for (int i = 0; i < 64; i++) if (((BYTE *)r.pBits)[i] != mark[i]) same = 0; IDirect3DTexture9_UnlockRect(t, 0); if (same) goto end;
    for (UINT l = 0; l < IDirect3DTexture9_GetLevelCount(t); l++) { UINT s = (max(256u >> l, 1u) + 3)/4; if (IDirect3DTexture9_LockRect(t, l, &r, 0, 0)) break;
        for (UINT y = 0; y < s; y++) for (UINT i = 0; i < s; i++) { WORD *c = (WORD *)((BYTE *)r.pBits + y*r.Pitch + 8*i); int four = c[0] > c[1];
            for (int j = 0; j < 2; j++) { int R = c[j] >> 11, G_ = c[j] >> 5 & 63, B = c[j] & 31; R = 31 - (31 - R)*CLOUD/100; G_ = 63 - (63 - G_)*CLOUD/100; B = 31 - (31 - B)*CLOUD/100; c[j] = R << 11 | G_ << 5 | B; }
            if (four && c[0] <= c[1]) { c[1] = c[0]; *(DWORD *)(c + 2) = 0; } }      /* цвета слились: режим блока сменился бы, и вылезли бы чёрные точки */
        if (!l) memcpy(mark, r.pBits, 64); IDirect3DTexture9_UnlockRect(t, l); }
    Log("облака: тень смягчена до %d%%", CLOUD);
end: IDirect3DBaseTexture9_Release(x);
}
/* ---- травинки: растут на треугольниках земли, вершины в том же виде, что у игры, поэтому свет, тени и туман считает её собственный шейдер ---- */
typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;                          /* ao: R как в игре, G = насколько вершину качает ветер */
typedef struct { void *vb; UINT s, n; INT b; int nv; V *v; WORD *ix; float lo[3], hi[3], su, sv, W[12]; DWORD sum; int chk; } Patch;
typedef struct { int p; short l, x, y, cnt; DWORD at; int old; DWORD road[2]; BYTE rz[64]; } Cell;      /* rz: высота земли в пределах участка, 0 — нет проб */
#define NP 4096
#define NC 16384
#define RING 3000000u      /* 96 МБ адресов 32-битной игры; больше нельзя */
#ifndef DENS
#define DENS 1.f
#endif
static Patch Pt[NP]; static Cell Ce[NC]; static DWORD head = 0x100000, need; static float lod = 1;      /* need: вершин у видимых клеток; lod < 1, когда они не влезают в кольцо */ static IDirect3DVertexBuffer9 *ring; static IDirect3DIndexBuffer9 *bix; static IDirect3DVertexDeclaration9 *bd; static int frameNo, made, blades, bad;
#ifdef WHERE
static float best, bx_, by_, bd_, cam[3];
#endif
static const float CS[3] = { 4, 8, 16 }, R1[3] = { 9, 24, 55 }, R2[3] = { 17, 46, 95 }, DN[3] = { 340*DENS, 60*DENS, 11*DENS }, WD[3] = { .0042f, .0085f, .024f };
static DWORD rs; static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8)*(1.f/16777216); }
static float sq(float x) { __asm__("fsqrt" : "+t"(x)); return x; } static float ab(float x) { return x < 0 ? -x : x; }
static int fl(float x) { int i = (int)x; return i > x ? i - 1 : i; }
static DWORD mul(DWORD c, float k) { DWORD r = c & 0xFF000000; for (int i = 0; i < 24; i += 8) { int q = (int)((c >> i & 255)*k); r |= (DWORD)(q > 255 ? 255 : q) << i; } return r; }
static void unit(DWORD c, float *o) { for (int i = 0; i < 3; i++) o[i] = ((int)(c >> 8*i & 255) - 127)*.00787402f; }
static float dot(const float *a, const float *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
static void scale(Patch *p) {   /* сколько единиц развёртки в метре вдоль касательной и бинормали, среднее по площади */
    float U = 0, W = 0, A = 0; p->su = p->sv = 0; for (UINT i = 0; i < p->n; i++) { V *a = p->v + p->ix[3*i], *b = p->v + p->ix[3*i+1], *c = p->v + p->ix[3*i+2]; float e[3], f[3], T[3], N[3], B[3], q[2][2]; for (int k = 0; k < 3; k++) { e[k] = b->p[k] - a->p[k]; f[k] = c->p[k] - a->p[k]; }
        short *x = (short *)&a->uv, *y = (short *)&b->uv, *z = (short *)&c->uv; for (int k = 0; k < 2; k++) { q[0][k] = (y[k] - x[k])*(1.f/32767); q[1][k] = (z[k] - x[k])*(1.f/32767); }
        unit(a->t, T); unit(a->n, N); float sg = a->ao & 255 ? -1 : 1; B[0] = (N[1]*T[2] - N[2]*T[1])*sg; B[1] = (N[2]*T[0] - N[0]*T[2])*sg; B[2] = (N[0]*T[1] - N[1]*T[0])*sg;
        float ee = dot(e, e), ff = dot(f, f), ef = dot(e, f), D = ee*ff - ef*ef; if (D < 1e-6f) continue; float ar = sq(D), g[2][3]; for (int k = 0; k < 2; k++) { float s = (q[0][k]*ff - q[1][k]*ef)/D, r = (q[1][k]*ee - q[0][k]*ef)/D; for (int j = 0; j < 3; j++) g[k][j] = e[j]*s + f[j]*r; }      /* градиент u и v в метрах */
        U += dot(g[0], T)*ar; W += dot(g[1], B)*ar; A += ar; }
    if (A > 0) { p->su = U/A; p->sv = W/A; }
}
/* DXVK отдаёт указатель без проверки границ: от чужого короткого буфера чтение ушло бы за край */
static int vbFits(IDirect3DVertexBuffer9 *v, UINT o, UINT n) { D3DVERTEXBUFFER_DESC e; return !IDirect3DVertexBuffer9_GetDesc(v, &e) && o <= e.Size && n <= e.Size - o; }
static Patch *patchOf(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    IDirect3DVertexBuffer9 *vb = 0, *v1 = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st, of1 = 0, st1 = 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return 0; IDirect3DVertexBuffer9_Release(vb); if (st != 24 && st != 20) return 0;
    int oN = -1, oT = -1, oC = -1, oU = -1, s1 = 0; { D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1]; UINT ne_ = MAXD3DDECLLENGTH + 1; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DDevice9_GetVertexDeclaration(d, &dc); if (!dc) return 0; HRESULT hr = IDirect3DVertexDeclaration9_GetDeclaration(dc, el, &ne_); IDirect3DVertexDeclaration9_Release(dc); if (hr) return 0;
      for (UINT i = 0; i < ne_ && el[i].Stream != 0xFF; i++) s1 |= el[i].Stream == 1; for (UINT i = 0; i < ne_ && el[i].Stream != 0xFF; i++) if (!el[i].Stream && !el[i].UsageIndex) { int o = el[i].Offset/4; if (el[i].Usage == D3DDECLUSAGE_POSITION && (el[i].Type != D3DDECLTYPE_SHORT4 || o)) return 0; if (el[i].Usage == D3DDECLUSAGE_NORMAL && el[i].Type == D3DDECLTYPE_UBYTE4) oN = o; if (el[i].Usage == D3DDECLUSAGE_TANGENT && el[i].Type == D3DDECLTYPE_UBYTE4) oT = o; if (el[i].Usage == D3DDECLUSAGE_COLOR) oC = o; if (el[i].Usage == D3DDECLUSAGE_TEXCOORD) oU = o; } if (oN < 0 || oU < 0) return 0; }
    DWORD i = (((DWORD)vb >> 3)*2654435761u ^ s*40503u) % NP; int k = 0; for (; k < 64 && Pt[i].vb && !(Pt[i].vb == vb && Pt[i].s == s && Pt[i].n == n && Pt[i].b == b); k++) i = (i + 1) % NP; if (k == 64) return 0;
    Patch *p = &Pt[i]; if (p->vb && frameNo - p->chk < 90) return p->v ? p : 0;
    BYTE *a; if (IDirect3DVertexBuffer9_Lock(vb, of + (b + mi)*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; DWORD h = 0; for (UINT j = 0; j < nv*st/4; j += 1 + nv/16) h = h*31 + ((DWORD *)a)[j]; p->chk = frameNo + (int)(i & 31);
    if (p->vb && p->sum == h) { IDirect3DVertexBuffer9_Unlock(vb); return p->v ? p : 0; }                                       /* тот же участок; иначе игра загрузила на это место другой */
    if (p->v) { HeapFree(GetProcessHeap(), 0, p->v); p->v = 0; for (int j = 0; j < NC; j++) if (Ce[j].p == (int)i + 1) Ce[j].at = 0; }
    p->vb = vb; p->s = s; p->n = n; p->b = b; p->sum = h; p->nv = nv; V *v = HeapAlloc(GetProcessHeap(), 0, nv*sizeof(V) + n*6); if (!v) { IDirect3DVertexBuffer9_Unlock(vb); return 0; } p->ix = (WORD *)(v + nv);
    for (int j = 0; j < 3; j++) { p->lo[j] = 1e9f; p->hi[j] = -1e9f; }
    for (UINT j = 0; j < nv; j++) { short *q = (short *)(a + j*st); DWORD *w = (DWORD *)q; float m = ab(q[3]*3.81481e-6f); for (int e = 0; e < 3; e++) { float f = q[e]*m; v[j].p[e] = f; if (f < p->lo[e]) p->lo[e] = f; if (f > p->hi[e]) p->hi[e] = f; } v[j].n = w[oN]; v[j].t = oT < 0 ? 0x7F7F7FFF : w[oT]; v[j].c = oC < 0 ? ~0u : w[oC]; v[j].uv = w[oU]; v[j].ao = q[3] < 0 ? ~0u : 0xFFFFFF00; }
    IDirect3DVertexBuffer9_Unlock(vb);
    IDirect3DDevice9_GetStreamSource(d, 1, &v1, &of1, &st1); if (v1) { if (s1 && st1 >= 4 && vbFits(v1, of1 + (b + mi)*st1, nv*st1) && !IDirect3DVertexBuffer9_Lock(v1, of1 + (b + mi)*st1, nv*st1, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { for (UINT j = 0; j < nv; j++) v[j].ao = (*(DWORD *)(a + j*st1) & ~255u) | (v[j].ao & 255); IDirect3DVertexBuffer9_Unlock(v1); } IDirect3DVertexBuffer9_Release(v1); }
    IDirect3DDevice9_GetIndices(d, &ib); WORD *w; if (ib) { if (!IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&w, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { for (UINT j = 0; j < n*3; j++) p->ix[j] = w[j] - mi < nv ? w[j] - mi : 0; IDirect3DIndexBuffer9_Unlock(ib); p->v = v; } IDirect3DIndexBuffer9_Release(ib); }
    if (!p->v) { HeapFree(GetProcessHeap(), 0, v); return 0; } scale(p); return p;
}
/* ---- что лежит на земле: плиты, ступени, ящики — отдельные предметы поверх газона. Травинка под ними не растёт, иначе протыкает камень. Помним почти
   горизонтальные треугольники неподвижных предметов не дальше COVR от камеры, в мировых координатах. ---- */
#define NCV 8192
#define NTC 60000
#define COVR 40.f
typedef struct { DWORD id; int seen, born, st, at, n; float cam[2], lo[3], hi[3]; } Cov; static Cov Cv[NCV]; static float (*Tc)[9]; static int ntc, covF, covN, covOn;
static void wpos(const float *W, const float *q, float *o) { for (int i = 0; i < 3; i++) o[i] = W[4*i]*q[0] + W[4*i+1]*q[1] + W[4*i+2]*q[2] + W[4*i+3]; }
static void regrow(Cov *e, int first, float ox, float oy) {   /* клетки, выросшие до того, как предмет стал известен */
    for (int j = 0; j < NC; j++) { Cell *c = &Ce[j]; if (!c->p || !c->at) continue; Patch *p = &Pt[c->p - 1]; float S = CS[c->l], q[3] = { (c->x + .5f)*S, (c->y + .5f)*S, .5f*(p->lo[2] + p->hi[2]) }, o[3], h = .71f*S; wpos(p->W, q, o);
        if (o[0] + h < e->lo[0] || o[0] - h > e->hi[0] || o[1] + h < e->lo[1] || o[1] - h > e->hi[1]) continue; if (!first && (o[0]-ox)*(o[0]-ox) + (o[1]-oy)*(o[1]-oy) < (COVR - 18)*(COVR - 18)) continue;
        float zl = p->W[11] + p->lo[2] - .5f, zh = p->W[11] + p->hi[2] + .5f; for (int i = e->at; i < e->at + e->n; i++) { float *t = Tc[i]; if (max(t[2], max(t[5], t[8])) < zl || min(t[2], min(t[5], t[8])) > zh || max(t[0], max(t[3], t[6])) < o[0] - h || min(t[0], min(t[3], t[6])) > o[0] + h || max(t[1], max(t[4], t[7])) < o[1] - h || min(t[1], min(t[4], t[7])) > o[1] + h) continue; c->old = 1; break; } } }
static void coverNote(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    if (((frameNo ^ (s/3 + n + nv)) & 3) || n < 2 || nv > 20000 || !blades) return; IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return; IDirect3DVertexBuffer9_Release(vb); IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; IDirect3DPixelShader9_Release(ps);
    float W[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); DWORD h = (DWORD)vb*31 ^ (DWORD)ps*17 ^ s*40503u ^ (DWORD)b*7919u ^ n; for (int i = 0; i < 12; i++) h = (h ^ *(DWORD *)&W[i])*16777619u; h |= 1; Cov *e = 0; for (int i = 0; i < 12; i++) { Cov *q = &Cv[(h >> 8) + i & NCV - 1]; if (q->id == h) { e = q; break; } if (!e || q->seen < e->seen) e = q; }
    if (e->id != h) { if (e->seen >= frameNo - 8 && e->id) return; e->id = h; e->born = e->seen = frameNo; e->st = e->n = 0; return; } e->seen = frameNo; if (e->st > 1 || frameNo - e->born < 24) return; float cam[4]; IDirect3DDevice9_GetPixelShaderConstantF(d, 12, cam, 1); if (e->st == 1 && (cam[0]-e->cam[0])*(cam[0]-e->cam[0]) + (cam[1]-e->cam[1])*(cam[1]-e->cam[1]) < 14.f*14) return;
    if (covF != frameNo) { covF = frameNo; covN = 0; } if (covN >= 4 || ftC > MS/2) return;
    if (!e->st) { DWORD R[4]; static const DWORD Q[4] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_ZWRITEENABLE, D3DRS_COLORWRITEENABLE }; for (int i = 0; i < 4; i++) IDirect3DDevice9_GetRenderState(d, Q[i], &R[i]); IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC z = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &z); IDirect3DSurface9_Release(rt); }
        D3DVERTEXBUFFER_DESC v = {0}; IDirect3DVertexBuffer9_GetDesc(vb, &v); int ok = !R[0] && !R[1] && R[2] && R[3] && z.MultiSampleType && v.Pool == D3DPOOL_MANAGED && st >= 8; D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1]; UINT m = MAXD3DDECLLENGTH + 1; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DDevice9_GetVertexDeclaration(d, &dc); if (!dc) ok = 0; else { if (IDirect3DVertexDeclaration9_GetDeclaration(dc, el, &m)) ok = 0; IDirect3DVertexDeclaration9_Release(dc); }
        int pos = 0; for (UINT i = 0; ok && i < m && el[i].Stream != 0xFF; i++) { if (el[i].Usage == D3DDECLUSAGE_POSITION && !el[i].UsageIndex) pos = !el[i].Stream && !el[i].Offset && el[i].Type == D3DDECLTYPE_SHORT4; if (el[i].Usage == D3DDECLUSAGE_BLENDINDICES || el[i].Usage == D3DDECLUSAGE_BLENDWEIGHT) ok = 0; } if (!ok || !pos) { e->st = 2; return; } }
    if (!Tc && !(Tc = HeapAlloc(GetProcessHeap(), 0, NTC*sizeof *Tc))) return; if (ntc + (int)n > NTC) { static int rs_ = -9999; if (frameNo - rs_ < 1800) return; rs_ = frameNo; for (int i = 0; i < NCV; i++) if (Cv[i].st == 1) Cv[i].st = Cv[i].n = 0; ntc = 0; if (n > NTC) { e->st = 2; return; } }
    covN++; IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; BYTE *a; WORD *x; D3DINDEXBUFFER_DESC xd = {0}; IDirect3DIndexBuffer9_GetDesc(ib, &xd); if (xd.Format != D3DFMT_INDEX16 || xd.Pool != D3DPOOL_MANAGED) { IDirect3DIndexBuffer9_Release(ib); e->st = 2; return; }
    if (IDirect3DVertexBuffer9_Lock(vb, of + (b + mi)*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DIndexBuffer9_Release(ib); return; } if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); return; }
    for (int j = 0; j < NP; j++) if (Pt[j].vb == vb && Pt[j].s == s && Pt[j].n == n && Pt[j].b == b) { e->st = 2; break; } if (e->st == 2) { IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); return; }     /* сама земля */
    int first = e->st == 0; float ox = e->cam[0], oy = e->cam[1]; e->st = 1; e->at = ntc; e->cam[0] = cam[0]; e->cam[1] = cam[1]; for (int k = 0; k < 3; k++) { e->lo[k] = 1e9f; e->hi[k] = -1e9f; }
    for (UINT i = 0; i < n; i++) { float *t = Tc[ntc]; int ok = 1; for (int k = 0; k < 3; k++) { UINT j = x[3*i+k] - mi; if (j >= nv) { ok = 0; break; } short *q = (short *)(a + j*st); float m = ab(q[3]*3.81481e-6f), l[3] = { q[0]*m, q[1]*m, q[2]*m }; wpos(W, l, t + 3*k); } if (!ok) continue;
        float ux = t[3]-t[0], uy = t[4]-t[1], uz = t[5]-t[2], vx = t[6]-t[0], vy = t[7]-t[1], vz = t[8]-t[2], nx = uy*vz - uz*vy, ny = uz*vx - ux*vz, nz = ux*vy - uy*vx; if (nz*nz < .25f*(nx*nx + ny*ny + nz*nz) || ab(nz) < 1e-5f) continue; if (min(t[2], min(t[5], t[8])) > cam[2] + 3) continue;
        if (max(t[0], max(t[3], t[6])) < cam[0] - COVR || min(t[0], min(t[3], t[6])) > cam[0] + COVR || max(t[1], max(t[4], t[7])) < cam[1] - COVR || min(t[1], min(t[4], t[7])) > cam[1] + COVR) continue; for (int k = 0; k < 9; k++) { if (t[k] < e->lo[k%3]) e->lo[k%3] = t[k]; if (t[k] > e->hi[k%3]) e->hi[k%3] = t[k]; } ntc++; }
    IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); e->n = ntc - e->at; if (e->n) regrow(e, first, ox, oy); }
static short bh[256], bn[12000]; static int bt[12000], nbn; static float bx0, by0, bk_;   /* треугольники над клеткой, разложенные по сетке 16x16 */
static void coverCell(Cell *c, Patch *p) { float S = CS[c->l], q[3] = { (c->x + .5f)*S, (c->y + .5f)*S, 0 }, o[3], h = .71f*S; wpos(p->W, q, o); bx0 = o[0] - h; by0 = o[1] - h; bk_ = 16/(2*h); nbn = 0; for (int i = 0; i < 256; i++) bh[i] = -1; float zl = p->W[11] + p->lo[2], zh = p->W[11] + p->hi[2] + .5f;
    for (int j = 0; j < NCV; j++) { Cov *e = &Cv[j]; if (e->st != 1 || !e->n || e->hi[0] < bx0 || e->lo[0] > bx0 + 2*h || e->hi[1] < by0 || e->lo[1] > by0 + 2*h || e->hi[2] < zl || e->lo[2] > zh) continue;
        for (int i = e->at; i < e->at + e->n; i++) { float *t = Tc[i]; if (max(t[2], max(t[5], t[8])) < zl || min(t[2], min(t[5], t[8])) > zh) continue; int xa = max(fl((min(t[0], min(t[3], t[6])) - bx0)*bk_), 0), xb = min(fl((max(t[0], max(t[3], t[6])) - bx0)*bk_), 15), ya = max(fl((min(t[1], min(t[4], t[7])) - by0)*bk_), 0), yb = min(fl((max(t[1], max(t[4], t[7])) - by0)*bk_), 15);
            for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb && nbn < 12000; x++) { bt[nbn] = i; bn[nbn] = bh[y*16 + x]; bh[y*16 + x] = (short)nbn++; } } } }
static int covered(const float *W, float x, float y, float z, float h) {   /* есть ли над корнем поверхность не выше травинки */
    float q[3] = { x, y, z }, o[3]; wpos(W, q, o); int i = fl((o[0] - bx0)*bk_), j = fl((o[1] - by0)*bk_); if (i < 0 || j < 0 || i > 15 || j > 15) return 0;
    for (int k = bh[j*16 + i]; k >= 0; k = bn[k]) { float *t = Tc[bt[k]], D = (t[3]-t[0])*(t[7]-t[1]) - (t[6]-t[0])*(t[4]-t[1]), u = ((o[0]-t[0])*(t[7]-t[1]) - (t[6]-t[0])*(o[1]-t[1]))/D, v = ((t[3]-t[0])*(o[1]-t[1]) - (o[0]-t[0])*(t[4]-t[1]))/D; if (u < 0 || v < 0 || u + v > 1) continue; float zc = t[2] + u*(t[5]-t[2]) + v*(t[8]-t[2]) - o[2]; if (zc > .02f && zc < h + .03f) return 1; } return 0; }
static DWORD mix4(DWORD a, DWORD b, DWORD c, float x, float y, float z) { DWORD r = 0; for (int i = 0; i < 32; i += 8) r |= (DWORD)(int)((a >> i & 255)*x + (b >> i & 255)*y + (c >> i & 255)*z) << i; return r; }
/* ---- где на земле видна трава: та же смесь, что в шейдере земли (вес вершины + прозрачности обеих текстур), посчитанная в корне травинки ---- */
#include "soil_keys.h"
typedef struct { DWORD key; int w, h, pave; BYTE *a; } Alp; static Alp Al[64]; static int nal, alF = -1;
static Alp *alphaOf(DWORD key) {   /* прозрачность из gfx_hd на уровне шириной до 256; 0 — ещё не прочитана, читаем не больше одной за кадр */
    static Alp one; if (!key) return &one; for (int i = 0; i < nal; i++) if (Al[i].key == key) return &Al[i]; if (alF == frameNo) return 0; if (nal == 64) return &one; alF = frameNo; Alp *l = &Al[nal++]; l->key = key; l->a = 0; l->w = l->h = 0; l->pave = 1; for (UINT i = 0; i < sizeof SOIL/4; i++) if (SOIL[i] == key) l->pave = 0; for (int i = 0; i < NG; i++) if (G[i] == key) l->pave = 0;
    char q[MAX_PATH + 32], f[] = "gfx_hd\\00000000.tex"; int n = 0; for (int i = 0; i < 8; i++) f[7+i] = "0123456789abcdef"[key >> (28 - 4*i) & 15]; while (dir[n]) { q[n] = dir[n]; n++; } for (int i = 0; (q[n++] = f[i]); i++); HANDLE h = CreateFileA(q, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return l;
    DWORD H[5], g; if (ReadFile(h, H, 20, &g, 0) && g == 20 && H[0] == 0x31304448 && (H[3] == D3DFMT_DXT5 || H[3] == D3DFMT_DXT3)) { DWORD w = H[1], y = H[2], at = 20, m = H[4]; while (w > 256 && m > 1) { at += (w + 3)/4*((y + 3)/4)*16; w = max(w/2, 1); y = max(y/2, 1); m--; } DWORD z = (w + 3)/4*((y + 3)/4)*16; BYTE *b = w <= 256 && y <= 1024 && w >= 4 && y >= 4 ? HeapAlloc(GetProcessHeap(), 0, z + w*y) : 0;
        if (b && SetFilePointer(h, at, 0, 0) == at && ReadFile(h, b + w*y, z, &g, 0) && g == z) { for (DWORD by = 0; by < y/4; by++) for (DWORD bx = 0; bx < w/4; bx++) { BYTE *k = b + w*y + (by*((w + 3)/4) + bx)*16; int e[8] = { k[0], k[1] }; for (int i = 2; i < 8; i++) e[i] = k[0] > k[1] ? (k[0]*(8 - i) + k[1]*(i - 1))/7 : i < 6 ? (k[0]*(6 - i) + k[1]*(i - 1))/5 : i == 6 ? 0 : 255;
                for (int i = 0; i < 16; i++) { int v; if (H[3] == D3DFMT_DXT3) v = (k[i/2] >> (i & 1 ? 4 : 0) & 15)*17; else { int o = 3*i; v = e[((k[2 + o/8] | (o/8 < 5 ? k[3 + o/8] << 8 : 0)) >> (o & 7)) & 7]; } b[(by*4 + i/4)*w + bx*4 + i%4] = (BYTE)v; } } l->w = w; l->h = y; l->a = b; } else if (b) HeapFree(GetProcessHeap(), 0, b); }
    CloseHandle(h); Log("трава: маска %x %dx%d %s", key, l->w, l->h, l->a ? "прочитана" : "без прозрачности"); return l; }
static struct { Alp *a, *b; float k, bias, su, sv, tu, tv; } Bl;
static float alAt(Alp *l, float u, float v) { if (!l->a) return 1; u -= fl(u); v -= fl(v); int x = (int)(u*l->w), y = (int)(v*l->h); if (x >= l->w) x = l->w - 1; if (y >= l->h) y = l->h - 1; return l->a[y*l->w + x]*(1/255.f); }
static float shareAt(float g, float U, float W) { g = (1 + Bl.k)*(g - .5f) + Bl.k*((1 - alAt(Bl.a, U, W) + alAt(Bl.b, U*Bl.tu, W*Bl.tv))*.5f + Bl.bias - .5f) + .5f; return g < 0 ? 0 : g > 1 ? 1 : g; }
static int blendOf(Dev *d) {   /* 0 — подождать кадр */
    IDirect3DBaseTexture9 *x = 0; DWORD k2 = 0, k3 = 0; float c[12], u[4]; Bl.a = 0; IDirect3DDevice9_GetTexture(d, 2, &x); if (x) { k2 = HdKey(x); IDirect3DBaseTexture9_Release(x); } x = 0; IDirect3DDevice9_GetTexture(d, 3, &x); if (x) { k3 = HdKey(x); IDirect3DBaseTexture9_Release(x); }
    if (!k2 || !k3) return 1; Alp *a = alphaOf(k2), *b = a ? alphaOf(k3) : 0; if (!b) return 0; IDirect3DDevice9_GetPixelShaderConstantF(d, 128, c, 3); IDirect3DDevice9_GetVertexShaderConstantF(d, 100, u, 1); if (!(c[4] >= 0 && c[4] < 64 && ab(c[8]) < 8 && ab(u[0]) < 64 && ab(u[1]) < 64 && ab(c[0]) < 256 && ab(c[1]) < 256)) return 1;
    Bl.b = b; Bl.k = c[4]; Bl.bias = c[8]; Bl.su = 16*u[0]/32767; Bl.sv = 16*u[1]/32767; Bl.tu = c[0]; Bl.tv = c[1]; Bl.a = a; return 1; }
#include "blade.h"
static UINT cellH(int id, int x, int y, int L) { UINT h = (UINT)id*2654435761u ^ (UINT)x*73856093u ^ (UINT)y*19349663u ^ (UINT)L*83492791u; return h ^ h >> 15; }
static int roadPart(float a, float b) { return (fl(b*8) & 7)*8 + (fl(a*8) & 7); }
static float roadStep(const Patch *p) { return (p->hi[2] - p->lo[2] + .01f)/254; }
static void grow(Cell *c, Patch *p, int both, int slot) {   /* травинки одной клетки; порядок случайный, поэтому вдали можно рисовать только часть */
    const int paving = !both && Bl.a && (Bl.a->pave || Bl.b->pave);
    const float root = paving ? .48f : .38f, mid = paving ? .84f : .8f;   /* у плит тёмные основания разреженных травинок видны целиком */
    static V buf[9000*3]; int L = c->l, vs = L ? 3 : 5, cap = (int)(sizeof buf/sizeof *buf)/vs - 1, m = 0; if (!L && cap > 5000) cap = 5000; float x0 = c->x*CS[L], y0 = c->y*CS[L], x1 = x0 + CS[L], y1 = y0 + CS[L]; coverCell(c, p); UINT seen = 0; rs = ((DWORD)c->x*73856093u ^ (DWORD)c->y*19349663u ^ (L + 1)*83492791u ^ p->s) | 1; for (int i = 0; i < 4; i++) rnd();
    UINT rn[64] = {0}; float rg[64] = {0}, rz[64] = {0};      /* доля травы и высота под каждой из 8x8 частей клетки */
#define ROAD_(v) if (L < 2) { int k_ = roadPart(x/CS[L], y/CS[L]); rn[k_]++; rg[k_] += (v); rz[k_] += (a->p[2]-p->lo[2])*z + (b->p[2]-p->lo[2])*u + (q->p[2]-p->lo[2])*w; }
    for (UINT i = 0; i < p->n; i++) { V *a = p->v + p->ix[3*i], *b = p->v + p->ix[3*i+1], *q = p->v + p->ix[3*i+2]; float ax = a->p[0], ay = a->p[1], bx = b->p[0], by = b->p[1], qx = q->p[0], qy = q->p[1];
        if (max(ax, max(bx, qx)) < x0 || min(ax, min(bx, qx)) > x1 || max(ay, max(by, qy)) < y0 || min(ay, min(by, qy)) > y1) continue; if ((int)(a->n >> 16 & 255) - 127 < 60) continue;   /* обрыв */
        float want = .5f*ab((bx-ax)*(qy-ay) - (qx-ax)*(by-ay))*DN[L] + rnd(); if (want > 60000) want = 60000;
        for (int j = (int)want; j > 0; j--) { float u = rnd(), w = rnd(), h; if (u + w > 1) { u = 1 - u; w = 1 - w; } float z = 1 - u - w, x = ax*z + bx*u + qx*w, y = ay*z + by*u + qy*w; if (x < x0 || x >= x1 || y < y0 || y >= y1) continue;
            float g = ((a->n >> 24)*z + (b->n >> 24)*u + (q->n >> 24)*w)*(1.f/255); if (!both && Bl.a) { short *A = (short *)&a->uv, *B = (short *)&b->uv, *Q = (short *)&q->uv; float U = (A[0]*z + B[0]*u + Q[0]*w)*Bl.su, W = (A[1]*z + B[1]*u + Q[1]*w)*Bl.sv; float g0 = g; g = shareAt(g0, U, W); if (slot == 2) g = 1 - g; if (!paving) g = edgeG(g, x, y); ROAD_(g) if ((g - .5f)*3.f < rnd()) continue;
                if (paving) {   /* плиты: одиночное пятнышко травы травинку не даёт, нужен сплошной островок — средняя доля травы в круге 13 см */
                    float D = (bx-ax)*(qy-ay) - (qx-ax)*(by-ay), m9 = g; if (ab(D) < 1e-6f) continue; for (int i = 0; i < 8; i++) { float R = i & 1 ? .13f : .07f, ex = R*sinf_(i*.7854f), ey = R*sinf_(i*.7854f + 1.5708f), du = (ex*(qy-ay) - ey*(qx-ax))/D, dw = ((bx-ax)*ey - (by-ay)*ex)/D, k = shareAt(g0, U + ((B[0]-A[0])*du + (Q[0]-A[0])*dw)*Bl.su, W + ((B[1]-A[1])*du + (Q[1]-A[1])*dw)*Bl.sv); m9 += slot == 2 ? 1 - k : k; }
                    if ((m9/9 - .7f)*5.f < rnd()) continue; } } else {
                if (slot == 2) g = 1 - g; if (!both) g = edgeG(g, x, y); ROAD_(both ? 1 : g) if (!both && (g - .42f)*3.2f < rnd()) continue; } if (both) g = 1;
            float an = rnd()*6.2832f, dx = sinf_(an), dy = sinf_(an + 1.5708f), le = rnd()*6.2832f, lx = sinf_(le), ly = sinf_(le + 1.5708f); float cl = .5f + .27f*sinf_(x*1.7f + 1.3f*sinf_(y*.9f)) + .23f*sinf_(y*2.3f + 1.7f*sinf_(x*1.1f)); if (cl < .35f && rnd() > .45f + 1.5f*cl) continue; Bld B1; blade(&B1, x, y, g, cl, HG, root, mid); h = B1.h;      /* кочки: где-то выше и гуще, где-то ниже */ if (nbn && covered(p->W, x, y, a->p[2]*z + b->p[2]*u + q->p[2]*w, h)) { covOn++; continue; } float wd = WD[L]*(.7f + .6f*rnd()), ln = B1.ln, sw = .5f + .5f*rnd(), br = B1.br;
            /* В ближней клетке до 7344 кандидатов на 5000 мест. Оставляем равномерную
               выборку по всей клетке, иначе последние треугольники останутся лысыми. */
            seen++;
            UINT dst = m < cap ? (UINT)m++ : (UINT)(rnd()*seen);
            if (dst >= (UINT)cap) continue;
            V o; o.p[0] = x; o.p[1] = y; o.p[2] = a->p[2]*z + b->p[2]*u + q->p[2]*w - .015f; o.n = mix4(a->n, b->n, q->n, z, u, w); if (!both) o.n = (o.n & 0xFFFFFF) | (slot == 2 ? 0 : 0xFF000000); o.t = mix4(a->t, b->t, q->t, z, u, w); o.c = mix4(a->c, b->c, q->c, z, u, w); o.ao = mix4(a->ao, b->ao, q->ao, z, u, w) & 0xFFFF0000;
            { short *A = (short *)&a->uv, *B = (short *)&b->uv, *Q = (short *)&q->uv, *O = (short *)&o.uv; for (int e = 0; e < 2; e++) O[e] = (short)(int)(A[e]*z + B[e]*u + Q[e]*w); }
            V *e = buf + dst*vs; for (int k = 0; k < vs; k++) { static const float H5[] = { 0, 0, .55f, .55f, 1 }, S5[] = { -1, 1, -.75f, .75f, 0 }, H3[] = { 0, 0, 1 }, S3[] = { -1, 1, 0 }; float f = L ? H3[k] : H5[k], sd = (L ? S3[k] : S5[k])*wd, be = ln*f*f; V t = o;
                t.p[0] = (o.p[0] + dx*sd + lx*be)*262136.f; t.p[1] = (o.p[1] + dy*sd + ly*be)*262136.f; t.p[2] = (o.p[2] + h*f*(1 - .12f*f))*262136.f; t.c = mul(o.c, br*(f < .1f ? B1.root : f < .9f ? B1.mid : 1.f)); if (B1.dry && f > .1f) t.c = dryC(t.c, f > .9f ? 1.f : .45f); t.ao = o.ao | (DWORD)(int)(255*f*f*sw) << 8; e[k] = t; }
        } }
#undef ROAD_
    c->road[0] = c->road[1] = 0;
    if (L < 2) for (int i = 0; i < 64; i++) {
        c->rz[i] = rn[i] > 3 ? (BYTE)(1 + (int)(rz[i]/rn[i]/roadStep(p) + .5f)) : 0;
        if (c->rz[i] && rg[i] < .5f*rn[i]) c->road[i >> 5] |= 1u << (i & 31);
    }
    c->cnt = (short)m; c->at = 1; if (!m) return; for (int i = m - 1; i > 0; i--) { int j = (int)(rnd()*(i + 1)); V t[5]; memcpy(t, buf + i*vs, vs*sizeof(V)); memcpy(buf + i*vs, buf + j*vs, vs*sizeof(V)); memcpy(buf + j*vs, t, vs*sizeof(V)); }
    if (head % RING + m*vs > RING) head += RING - head % RING; void *w; if (IDirect3DVertexBuffer9_Lock(ring, head % RING*sizeof(V), m*vs*sizeof(V), &w, 0)) { c->at = 0; return; } memcpy(w, buf, m*vs*sizeof(V)); IDirect3DVertexBuffer9_Unlock(ring); c->at = head; head += m*vs; made++;
}
/* Таблицы ниже ищут шейдер по адресу. Пока адрес в таблице, держим и сам шейдер: иначе игра удалит его, на том же адресе создаст другой, и куст нарисуется шейдером земли (чёрные кляксы 26.12). */
/* Один шейдер бывает сразу в нескольких таблицах и в одной дважды (стены: без высоты и с ней). Раньше очистка ждала ровно одну ссылку и такие не отпускала никогда: таблица стен забивалась, адреса росли (проверка Codex 27.12). Поэтому считаем, сколько ссылок наши. */
static struct { void *p; int n; } Hl[8192]; static CRITICAL_SECTION hlL; static int hlN;
#define HL_H(p) (((DWORD)(p) >> 4)*2654435761u >> 19)
static int holdOf(void *p, int add) { EnterCriticalSection(&hlL); UINT i = HL_H(p); int r = 0; while (Hl[i].p && Hl[i].p != p) i = (i + 1) & 8191; if (add > 0 && !Hl[i].p && hlN < 7000) { Hl[i].p = p; Hl[i].n = 0; hlN++; } if (Hl[i].p) { r = Hl[i].n += add; if (r <= 0) { hlN--;
        for (UINT j = i;;) { j = (j + 1) & 8191; if (!Hl[j].p) break; UINT k = HL_H(Hl[j].p); if (i <= j ? i < k && k <= j : i < k || k <= j) continue; Hl[i] = Hl[j]; i = j; } Hl[i].p = 0; Hl[i].n = 0; r = 0; } } LeaveCriticalSection(&hlL); return r; }
#define KEEP(x) do { IUnknown_AddRef((IUnknown *)(x)); holdOf(x, 1); } while (0)
#define UNKEEP(x) do { if (x) { holdOf(x, -1); IUnknown_Release((IUnknown *)(x)); } } while (0)      /* пара к KEEP */
#define DROP(x) do { if (x) IUnknown_Release((IUnknown *)(x)); } while (0)      /* для своих, созданных нами */
static int lone(void *p) { IUnknown_AddRef((IUnknown *)p); int r = IUnknown_Release((IUnknown *)p), h = holdOf(p, 0); return h > 0 && r == h; }      /* остались только наши ссылки: игра его уже удалила */
#define SWEEP(T, n, key) for (int i_ = 0; i_ < n;) { if (lone(T[i_].key)) { DROP(T[i_].sh); UNKEEP(T[i_].key); T[i_] = T[--n]; } else i_++; }
static struct { IDirect3DVertexShader9 *vs, *sh; } VC[64]; static int nvc;
/* лаборатория (-DLAB): файл lab.txt в папке игры, числа через пробел — эффекты включаются и выключаются на ходу, без подгрузки модулей */
#include "people_keys.h"
#ifndef PPR
#define PPR 3.4f      /* радиус размытия тени на персонажах, у остального 1,3 */
#endif
#ifdef LAB
static float lb[64]; static void labRead(void) { static int of; if (frameNo - of < 15) return; of = frameNo; char p[MAX_PATH + 16], b[400]; int i = 0; DWORD g = 0; while (dir[i]) { p[i] = dir[i]; i++; } const char *q = "lab.txt"; while ((p[i++] = *q++)) {} HANDLE f = CreateFileA(p, GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return; ReadFile(f, b, 399, &g, 0); CloseHandle(f); b[g] = 0;
    char *c = b; for (int k = 1; k < 64; k++) { while (*c == ' ') c++; if (!*c || *c == '\n') { lb[k] = 0; continue; } float s = 1, v = 0, m = 1; if (*c == '-') { s = -1; c++; } while (*c >= '0' && *c <= '9') v = v*10 + *c++ - '0'; if (*c == '.') { c++; while (*c >= '0' && *c <= '9') v += (*c++ - '0')*(m *= .1f); } lb[k] = s*v; } }
#define LB(i) (lb[i] != 0)
#define LV(i, d) (lb[i] != 0 ? lb[i] : (d))
#include "swap.h"
#define SWAP_ if (!busy) swapTex(d);
#else
#define LB(i) 0
#define LV(i, d) (d)
#endif
#ifndef RIPE
#define RIPE 30     /* кадров ожидания */
#endif
/* Новый шейдер DXVK собирает в фоне 50–150 мс; показать его сразу — остановить на это время всю игру (замерено 27.12: все подвисания длиннее 50 мс были такими). Первые полсекунды рисует родной. */
static struct { void *sh; int fr; } Rp[2048]; static int ripe(void *sh) { if (!sh) return 0; UINT h = ((DWORD)sh >> 4)*2654435761u >> 21; for (int i = 0; i < 16; i++, h = (h + 1) & 2047) { if (Rp[h].sh == sh) return frameNo - Rp[h].fr >= RIPE; if (!Rp[h].sh) { Rp[h].sh = sh; Rp[h].fr = frameNo; return RIPE <= 0; } } return 1; }
static IDirect3DVertexShader9 *wind(Dev *d, IDirect3DVertexShader9 *vs) {   /* перед умножением на матрицу: положение += c240 * v4.y */
    for (int i = 0; i < nvc; i++) if (VC[i].vs == vs) return VC[i].sh; if (nvc == 64) SWEEP(VC, nvc, vs) static DWORD a[4096], o[4200]; UINT sz = sizeof a; IDirect3DVertexShader9 *r = 0; if (nvc == 64 || IDirect3DVertexShader9_GetFunction(vs, a, &sz)) return 0; UINT n = sz/4, at = 0, v4 = 0, fd = 0; DWORD used = 0;
    for (UINT i = 1; i + 3 < n;) { DWORD t = a[i], op = t & 0xFFFF; if (op == 0xFFFE) { i += 1 + (t >> 16 & 0x7FFF); continue; } if (op == 0xFFFF) break; if (op == 0x1F && (a[i+2] & 0x70001800) == 0x10000000) { used |= 1u << (a[i+2] & 31); fd = i + 3; if (a[i+1] == 0x80040005) v4 = 1 + (a[i+2] & 31); } if (!at && op == 9 && (a[i+1] & 0x700F07FF) == 0x60010000 && a[i+2] == 0x80E40000 && a[i+3] == 0xA0E40000) at = i; i += 1 + (t >> 24 & 15); }
    if (at && fd && fd <= at) { UINT m = fd; memcpy(o, a, fd*4); if (!v4) { while (used >> v4 & 1) v4++; v4++; o[m++] = 0x0200001F; o[m++] = 0x80040005; o[m++] = 0x900F0000 | (v4 - 1); } memcpy(o + m, a + fd, (at - fd)*4); m += at - fd; o[m++] = 0x04000004; o[m++] = 0x80070000; o[m++] = 0x90550000 | (v4 - 1); o[m++] = 0xA0E40000 | 240; o[m++] = 0x80E40000; memcpy(o + m, a + at, (n - at)*4); if (IDirect3DDevice9_CreateVertexShader(d, o, &r)) r = 0; }
    Log("трава: шейдер вершин %x -> %x (место %d, v4 %d)", vs, r, at, v4); KEEP(vs); VC[nvc].vs = vs; VC[nvc++].sh = r; return r;
}
static void grassy(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, int both, int slot) { if (LB(9)) return;
    if (!ring || bad) return; if (!both && !blendOf(d)) return; Patch *p = patchOf(d, b, mi, nv, s, n); if (!p) return; float w[48], ey[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 0, w, 12); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); if (ab(w[42]) < .95f) return; memcpy(p->W, w + 32, 48);
    float e[3], dv[3] = { ey[0] - w[35], ey[1] - w[39], ey[2] - w[43] }; for (int i = 0; i < 3; i++) e[i] = w[32+i]*dv[0] + w[36+i]*dv[1] + w[40+i]*dv[2];      /* камера в координатах участка */
    { float q = 0; for (int i = 0; i < 3; i++) { float t = e[i] < p->lo[i] ? p->lo[i] - e[i] : e[i] > p->hi[i] ? e[i] - p->hi[i] : 0; q += t*t; } if (q > 95.f*95.f) return; }
    IDirect3DVertexShader9 *ovs = 0, *nvs; IDirect3DDevice9_GetVertexShader(d, &ovs); if (!ovs) return; nvs = wind(d, ovs); IDirect3DVertexShader9_Release(ovs); if (!ripe(nvs)) return;
    int on = 0; IDirect3DVertexBuffer9 *ovb = 0; UINT oo, os; IDirect3DIndexBuffer9 *oib = 0; IDirect3DVertexDeclaration9 *od = 0; DWORD oc = 0, om[4], zw = 0, zf = 0; float ow[4], zc = .5f*(p->lo[2] + p->hi[2]), zr = .5f*(p->hi[2] - p->lo[2]); float lx = sq(w[0]*w[0] + w[1]*w[1] + w[2]*w[2]), ly = sq(w[4]*w[4] + w[5]*w[5] + w[6]*w[6]), tm = (GetTickCount() % 6283185)*.001f;
    for (int L = 0; L < 3; L++) { float S = CS[L], r2 = R2[L]*lod, r1 = R1[L]*lod, R = r2 + S; int xa = fl(max(p->lo[0], e[0] - R)/S), xb = fl(min(p->hi[0], e[0] + R)/S), ya = fl(max(p->lo[1], e[1] - R)/S), yb = fl(min(p->hi[1], e[1] + R)/S);
        for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) { float cx = (x + .5f)*S, cy = (y + .5f)*S, ax = cx - e[0], ay = cy - e[1], az = ab(e[2] - zc) - zr; if (az < 0) az = 0; float ds = sq(ax*ax + ay*ay + az*az), fr = (r2 - ds)/(r2 - r1); if (fr <= 0) continue; if (fr > 1) fr = 1; if (L) { float nr = L == 2 ? (ds - 12)/12 : (ds - 4)/5; if (nr <= 0) continue; if (nr < 1) fr *= nr; }     /* широкие дальние травинки вблизи выглядят клиньями */
            float r = .71f*S + zr + .3f, X = w[0]*cx + w[1]*cy + w[2]*zc + w[3], Y = w[4]*cx + w[5]*cy + w[6]*zc + w[7], W = w[12]*cx + w[13]*cy + w[14]*zc + w[15]; if (W < -r || ab(X) > W + r*(lx + 1) || ab(Y) > W + r*(ly + 1)) continue;
            int id = (int)(p - Pt) + 1; DWORD h = cellH(id, x, y, L); Cell *c = 0, *fre = 0; for (int k = 0; k < 24; k++) { Cell *q = &Ce[(h + k) % NC]; if (q->p == id && q->l == L && q->x == x && q->y == y) { c = q; break; } if (!fre && (!q->p || !q->at || (q->at > 1 && head - q->at > RING - 40000))) fre = q; }
            if (c) need += c->cnt*(L ? 3 : 5); if (!c) { if (!fre) continue; c = fre; c->p = id; c->l = (short)L; c->x = (short)x; c->y = (short)y; c->at = 0; c->cnt = 0; c->old = 0; }
            if (!c->at || (c->at > 1 && head - c->at > RING - 40000)) { if (made >= 6 || ftG > MS*3/2) { c->at = 0; continue; } c->old = 0; { T0 grow(c, p, both, slot); T1(ftG) } } else if (c->old && made < 6 && ftG < MS) { c->old = 0; { T0 grow(c, p, both, slot); T1(ftG) } }     /* пока не пересажена, рисуем прежнюю */ if (c->at < 2) continue; int m = (int)(c->cnt*fr); if (m < 1) continue;
            if (!on) { on = 1; IDirect3DDevice9_GetStreamSource(d, 0, &ovb, &oo, &os); IDirect3DDevice9_GetIndices(d, &oib); IDirect3DDevice9_GetVertexDeclaration(d, &od); IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &oc); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); IDirect3DDevice9_GetRenderState(d, D3DRS_ZFUNC, &zf); IDirect3DDevice9_GetVertexShaderConstantF(d, 240, ow, 1);
                static const DWORD ML[4] = { 8, 8, 6, 6 }; for (int i = 0; i < 4; i++) { IDirect3DDevice9_GetSamplerState(d, i, D3DSAMP_MAXMIPLEVEL, &om[i]); IDirect3DDevice9_SetSamplerState(d, i, D3DSAMP_MAXMIPLEVEL, ML[i]); }      /* у травинки один цвет: средний цвет земли под ней */
                IDirect3DDevice9_SetVertexDeclaration(d, bd); IDirect3DDevice9_SetVertexShader(d, nvs); IDirect3DDevice9_SetIndices(d, bix); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, 1); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, D3DCMP_LESSEQUAL); }
            float ph = (cx + w[35])*.21f + (cy + w[39])*.13f, a = HG*(.22f + .16f*sinf_(tm*.7f + ph*.4f)), wv[4] = { a*(sinf_(tm*2.1f + ph) + .4f*sinf_(tm*4.7f + 2*ph)), a*.7f*sinf_(tm*1.6f + ph*1.3f), 0, 0 }; IDirect3DDevice9_SetVertexShaderConstantF(d, 240, wv, 1);
            IDirect3DDevice9_SetStreamSource(d, 0, ring, c->at % RING*sizeof(V), sizeof(V)); if (L) IDirect3DDevice9_DrawPrimitive(d, D3DPT_TRIANGLELIST, 0, m); else base(d, D3DPT_TRIANGLELIST, 0, 0, m*5, 0, m*3); blades += m;
#ifdef WHERE
            if (L == 2 && c->cnt/(ds + 10) > best) { best = c->cnt/(ds + 10); bx_ = cx*w[32] + cy*w[33] + zc*w[34] + w[35]; by_ = cx*w[36] + cy*w[37] + zc*w[38] + w[39]; bd_ = ds; } cam[0] = ey[0]; cam[1] = ey[1]; cam[2] = ey[2];
#endif
        } }
    if (!on) return; IDirect3DDevice9_SetVertexDeclaration(d, od); if (od) IDirect3DVertexDeclaration9_Release(od); IDirect3DDevice9_SetVertexShader(d, ovs); IDirect3DDevice9_SetStreamSource(d, 0, ovb, oo, os); if (ovb) IDirect3DVertexBuffer9_Release(ovb); IDirect3DDevice9_SetIndices(d, oib); if (oib) IDirect3DIndexBuffer9_Release(oib);
    IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, oc); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, zw); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, zf); IDirect3DDevice9_SetVertexShaderConstantF(d, 240, ow, 1); for (int i = 0; i < 4; i++) IDirect3DDevice9_SetSamplerState(d, i, D3DSAMP_MAXMIPLEVEL, om[i]);
}
/* ---- орлиное зрение: проход, который складывает кадр и сияние (StarFilter), получает кадр светлее: x -> 1-(1-x)^5 ---- */
typedef HRESULT (WINAPI *DUP)(Dev *, D3DPRIMITIVETYPE, UINT, const void *, UINT); static DUP baseU; static struct { IDirect3DPixelShader9 *ps, *sh; } E[64]; static int ne;
static IDirect3DPixelShader9 *eagle(Dev *d, IDirect3DPixelShader9 *ps) {
    for (int i = 0; i < ne; i++) if (E[i].ps == ps) return E[i].sh; if (ne == 64) SWEEP(E, ne, ps) if (ne == 64) return 0; static DWORD a[2048], o[2080]; UINT sz = sizeof a; IDirect3DPixelShader9 *r = 0; if (!IDirect3DPixelShader9_GetFunction(ps, a, &sz)) { UINT n = sz/4, st = 0, at = 0; for (UINT i = 0; i + 2 < n; i++) { if (a[i] == 0x72617453 || (a[i] >> 8) == 0x617453) st = 1; }      /* "Star" */
        { const char *c = (const char *)a; for (UINT i = 0; i + 10 < sz && !st; i++) if (c[i] == 'S' && c[i+1] == 't' && c[i+2] == 'a' && c[i+3] == 'r' && c[i+4] == 'F') st = 1; }
        for (UINT i = 1; i + 3 < n; i++) if (a[i] == 0x03000002 && a[i+1] == 0x80170800 && a[i+2] == 0x80E40000 && a[i+3] == 0x80E40001) at = i;
        if (st && at) { static const DWORD k[] = { 0x03000002, 0x80070001, 0xA0AA0002, 0x81E40001, 0x03000005, 0x80070002, 0x80E40001, 0x80E40001, 0x03000005, 0x80070002, 0x80E40002, 0x80E40002, 0x04000004, 0x80070001, 0x80E40002, 0x81E40001, 0xA0AA0002 }; memcpy(o, a, at*4); memcpy(o + at, k, sizeof k); memcpy(o + at + 17, a + at, (n - at)*4); HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); Log("орлиное зрение: светлее, шейдер %x -> %x (%x)", ps, r, h); if (h) r = 0; } }
    KEEP(ps); E[ne].ps = ps; E[ne++].sh = r; return r;
}
/* ---- проходы цветокоррекции узнаются по FNV-хешу байткода, как в gfx_sh ---- */
static DWORD psHash(IDirect3DPixelShader9 *ps) { static struct { IDirect3DPixelShader9 *ps; DWORD h; } C[64]; static int n; for (int i = 0; i < 64; i++) if (C[i].ps == ps) return C[i].h; static BYTE a[16384]; UINT sz = sizeof a; DWORD h = 2166136261u; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) h = 0; else { DWORD *c = (DWORD *)a; UINT e = 1; while (e*4 < sz && c[e] != 0xFFFF) e += (c[e] & 0xFFFF) == 0xFFFE ? 1 + (c[e] >> 16 & 0x7FFF) : 1 + (c[e] >> 24 & 15); e = (e + 1)*4; for (UINT i = 0; i < e && i < sizeof a; i++) h = (h ^ a[i])*16777619u; } UNKEEP(C[n & 63].ps); KEEP(ps); C[n & 63].ps = ps; C[n++ & 63].h = h; return h; }
/* Таблица цветокоррекции игры — крутая S-кривая (17 -> 3, 204 -> 253): тени в чёрное, света в белое. Смешиваем её результат с исходным кадром. */
#ifndef SOFT
#define SOFT .5f
#endif
static int eagleFr = -99, skOn = -99; static int grade(Dev *d, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s, HRESULT *res);
static IDirect3DPixelShader9 *softLut(Dev *d) { static IDirect3DPixelShader9 *r; static int done; if (done) return r; done = 1; union { float f; DWORD u; } k = { SOFT };
    DWORD o[] = { 0xFFFF0300, 0x0200001F, 0x80000005, 0x900F0000, 0x0200001F, 0x90000000, 0xA00F0800, 0x0200001F, 0xA0000000, 0xA00F0801, 0x05000051, 0xA00F0003, k.u, 0, 0, 0,
        0x03000042, 0x800F0000, 0x90E40000, 0xA0E40800,  0x02000001, 0x800F0001, 0xA0E40000,  0x04000004, 0x800F0001, 0x80E40000, 0x80E40001, 0xA0E40001,  0x03000042, 0x800F0001, 0x80E40001, 0xA0E40801,
        0x04000012, 0x80070000, 0xA0000003, 0x80E40000, 0x80E40001,  0x02000001, 0x80080000, 0xA0550003,  0x02000001, 0x800F0800, 0x80E40000, 0xFFFF };
    HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); Log("контраст: мягкая цветокоррекция %d%%, шейдер %x (%x)", (int)(SOFT*100), r, h); if (h) r = 0; return r; }
#ifdef PROBE
static void hist(Dev *d, const char *name) {   /* яркость кадра в s0: среднее и доли тёмного, светлого */
    IDirect3DBaseTexture9 *b = 0; IDirect3DSurface9 *q = 0, *rt = 0, *m = 0; D3DSURFACE_DESC e; D3DLOCKED_RECT l; IDirect3DDevice9_GetTexture(d, 0, &b); if (!b) return; if (IDirect3DTexture9_GetSurfaceLevel((IDirect3DTexture9 *)b, 0, &q)) { IDirect3DBaseTexture9_Release(b); return; }
    IDirect3DSurface9_GetDesc(q, &e); HRESULT h = IDirect3DDevice9_CreateRenderTarget(d, 320, 180, e.Format, 0, 0, 0, &rt, 0); if (!h) h = IDirect3DDevice9_CreateOffscreenPlainSurface(d, 320, 180, e.Format, D3DPOOL_SYSTEMMEM, &m, 0); if (!h) h = IDirect3DDevice9_StretchRect(d, q, 0, rt, 0, D3DTEXF_LINEAR); if (!h) h = IDirect3DDevice9_GetRenderTargetData(d, rt, m); if (!h) h = IDirect3DSurface9_LockRect(m, &l, 0, D3DLOCK_READONLY);
    if (!h && (e.Format == 21 || e.Format == 22)) { int H[8] = {0}, sum = 0; static const int T[7] = { 8, 16, 32, 64, 128, 192, 240 }; for (int y = 0; y < 180; y++) for (int x = 0; x < 320; x++) { BYTE *c = (BYTE *)l.pBits + y*l.Pitch + x*4; int Y = (c[0]*7 + c[1]*72 + c[2]*21)/100, i = 0; sum += Y; while (i < 7 && Y >= T[i]) i++; H[i]++; }
        Log("тон %s: среднее %d, промилле <8 %d, <16 %d, <32 %d, <64 %d, <128 %d, <192 %d, <240 %d, выше %d", name, sum/57600, H[0]*10/576, H[1]*10/576, H[2]*10/576, H[3]*10/576, H[4]*10/576, H[5]*10/576, H[6]*10/576, H[7]*10/576); IDirect3DSurface9_UnlockRect(m); } else Log("тон %s: формат %d, %dx%d, ошибка %x", name, e.Format, e.Width, e.Height, h);
    if (m) IDirect3DSurface9_Release(m); if (rt) IDirect3DSurface9_Release(rt); IDirect3DSurface9_Release(q); IDirect3DBaseTexture9_Release(b); }
static void probe(Dev *d, DWORD h) { static int fr = -9999, on; int f = frameNo/PROBE; if (h == 0xc16c765e) { on = f != fr; fr = f; } if (!on) return;
    if (h == 0xc16c765e) { hist(d, "до таблицы"); IDirect3DBaseTexture9 *b = 0; IDirect3DDevice9_GetTexture(d, 1, &b); if (b) { IDirect3DVolumeTexture9 *v = (void *)b; D3DVOLUME_DESC e; D3DLOCKED_BOX l; if (IDirect3DBaseTexture9_GetType(b) == D3DRTYPE_VOLUMETEXTURE && !IDirect3DVolumeTexture9_GetLevelDesc(v, 0, &e)) { HRESULT r = IDirect3DVolumeTexture9_LockBox(v, 0, &l, 0, D3DLOCK_READONLY); if (r) Log("таблица %dx%dx%d формат %d пул %d: не читается %x", e.Width, e.Height, e.Depth, e.Format, e.Pool, r); else { for (UINT i = 0; i < e.Width && i < 32; i++) { DWORD c = *(DWORD *)((BYTE *)l.pBits + i*l.SlicePitch + i*l.RowPitch + i*4); Log("таблица формат %d: серый %d -> %d %d %d", e.Format, i*255/(e.Width - 1), c >> 16 & 255, c >> 8 & 255, c & 255); } IDirect3DVolumeTexture9_UnlockBox(v, 0); } } IDirect3DBaseTexture9_Release(b); } }
    if (h == 0x2a58c40c) { hist(d, "после таблицы"); IDirect3DBaseTexture9 *b = 0; float c[12]; IDirect3DDevice9_GetPixelShaderConstantF(d, 0, c, 3); IDirect3DDevice9_GetTexture(d, 1, &b); if (b) { D3DSURFACE_DESC e; D3DLOCKED_RECT l; IDirect3DTexture9 *t = (void *)b; IDirect3DTexture9_GetLevelDesc(t, 0, &e); Log("наложение: %dx%d формат %x пул %d ключ %x, сила %d%%", e.Width, e.Height, e.Format, e.Pool, HdKey(b), (int)(c[0]*100)); IDirect3DBaseTexture9_Release(b); } }
    if (h == 0xca5031d5) { D3DSURFACE_DESC e; IDirect3DSurface9 *q = 0; IDirect3DDevice9_GetRenderTarget(d, 0, &q); if (q) { IDirect3DSurface9_GetDesc(q, &e); IDirect3DSurface9_Release(q); if (e.Width > 1280) { hist(d, "итог"); on = 0; } } } }
#endif
#ifdef VEGDBG
static void qDraw(Dev *d, const char *w, UINT n, UINT nv);
#endif
/* Глубина резкости выключена по просьбе игрока (27.12): игра подмешивает копию кадра 640x360, в заставках мылом шли лица, на ходу — даль. c1 — доли этой копии вблизи, в резкости и вдали. Орлиное зрение не трогаем */
static int dofCut(Dev *d, IDirect3DPixelShader9 *ps, float *o) {
    DWORD h = psHash(ps); if ((h != 0xbb35ca11 && h != 0xda125f71) || frameNo - eagleFr < 3) return 0;
    static const float z[4]; static int said;
    if (FAILED(IDirect3DDevice9_GetPixelShaderConstantF(d, 1, o, 1))) return 0;
    if (FAILED(IDirect3DDevice9_SetPixelShaderConstantF(d, 1, z, 1))) return 0;
    if (!said) { said = 1; Log("глубина резкости: выключена"); }
    return 1;
}
/* Смаз при беге: игра тянет кадр от середины восемью копиями, шаг между ними виден полосами на полэкрана. Четверть длины на тех же восьми пробах гладкая. Похожий тёмный проход a80dd309 — сюжетный, его не трогаем */
#ifndef RBLUR
#define RBLUR .25f
#endif
static int blurCut(Dev *d, IDirect3DPixelShader9 *ps, float *o) { if (psHash(ps) != 0x111bda61) return 0; IDirect3DDevice9_GetPixelShaderConstantF(d, 2, o, 1); float c[4] = { o[0]*LV(55, RBLUR), o[1], o[2], o[3] }; IDirect3DDevice9_SetPixelShaderConstantF(d, 2, c, 1); static int l; if (!l++) Log("смаз при беге: длина %d/1000 -> убавлена", (int)(o[0]*1000)); return 1; }
static HRESULT WINAPI DrawU(Dev *d, D3DPRIMITIVETYPE t, UINT n, const void *v, UINT s) {
    float dofc[4], blc[4]; int dofk = 0, blk = 0; HRESULT gr;
#ifdef VEGDBG
    qDraw(d, "UP", n, s);
#endif
    IDirect3DPixelShader9 *ps = 0, *sh = 0; if (n <= 2) { IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { sh = eagle(d, ps); if (sh) eagleFr = frameNo; else if (frameNo - eagleFr > 1 && psHash(ps) == 0xc16c765e) { if (!busy && grade(d, t, n, v, s, &gr)) { IDirect3DPixelShader9_Release(ps); return gr; } sh = softLut(d); } if (!sh && !busy) { dofk = dofCut(d, ps, dofc); if (!dofk) blk = blurCut(d, ps, blc); }
#ifdef PROBE
        probe(d, psHash(ps));
#endif
        IDirect3DPixelShader9_Release(ps); } } if (sh) IDirect3DDevice9_SetPixelShader(d, sh); HRESULT r = baseU(d, t, n, v, s); if (sh) IDirect3DDevice9_SetPixelShader(d, ps); if (dofk) IDirect3DDevice9_SetPixelShaderConstantF(d, 1, dofc, 1); if (blk) IDirect3DDevice9_SetPixelShaderConstantF(d, 2, blc, 1); return r;
}
static int qSaved;
static HRESULT (WINAPI *basePr)(Dev *, const RECT *, const RECT *, HWND, const RGNDATA *);
static void checkSwap(Dev *d);
#ifndef NOAO
static void trNext(void);
static void trClear(void);
#endif
static void hzForget(void);
static HRESULT WINAPI Pres(Dev *d, const RECT *a, const RECT *b, HWND h, const RGNDATA *g) {
#ifdef WHERE
    if (frameNo % 60 == 0) { Log("где: камера %d %d %d, трава %d %d, дальше %d м, плотность %d, всего %d", (int)cam[0], (int)cam[1], (int)cam[2], (int)bx_, (int)by_, (int)bd_, (int)(best*100), blades); best = 0; }
#endif
    ftTick(); if (++frameNo % 1200 == 0) Log("предметов на земле: треугольников %d, скрыто под ними травинок %d; видимость: придержано ответов %d за 1200 кадров; трава: травинок %d в кадре, клеток выращено за кадр %d, видимые занимают %d%% кольца, дальность %d%%", ntc, covOn, qSaved, blades, made, (int)(need/(RING/100)), (int)(lod*100)); if (frameNo % 1200 == 0) qSaved = 0; lod = need > RING*3/4 ? lod*.98f : lod*1.004f; if (lod > 1) lod = 1; if (lod < .4f) lod = .4f; need = 0; blades = made = 0;
#ifndef NOAO
    trNext();
#endif
    hzForget();
    HRESULT r = basePr(d, a, b, h, g);
    if (d->lpVtbl->Present != Pres) checkSwap(d);
    return r;
}
#include "lit.h"
/* ---- рельеф камней (parallax occlusion): в начале шейдера земли луч взгляда идёт вглубь карты высоты и сдвигает координату текстур ---- */
static struct { IDirect3DPixelShader9 *ps, *sh; int sl; } PC[64]; static int npc;      /* sl — слот карты высоты: 13 отдан карте мягкости теней */
#define SW(r, s) (0x80000000 | (s) << 16 | (r))
enum { XYZW = 0xE4, XX = 0, YY = 0x55, ZZ = 0xAA, WW = 0xFF }; enum { mX = 0x10000, mY = 0x20000, mZ = 0x40000, mW = 0x80000 };
static IDirect3DPixelShader9 *pom(Dev *d, IDirect3DPixelShader9 *ps, int *sl) {
    for (int i = 0; i < npc; i++) if (PC[i].ps == ps) { *sl = PC[i].sl; return PC[i].sh; } if (npc == 64) SWEEP(PC, npc, ps) if (npc == 64) return 0; static DWORD a[8192], o[12288]; UINT sz = sizeof a; IDirect3DPixelShader9 *r = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0;
    UINT n = sz/4, m = 1, first = 0, T = 0; int in[16], pos = -1, us = -1, used = 0, H = -1; for (int i = 0; i < 16; i++) in[i] = -1;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (op == 0x1F) { DWORD u = a[i+1], v = a[i+2]; if ((v & 0x70001800) == 0x10000000 && (u & 31) == 5) in[u >> 16 & 15] = v & 0x7FF; if ((v & 0x70001800) == 0x20000800) used |= 1 << (v & 15); }
        else if (op != 0x51 && op != 0x30 && op != 0x2F) { if (!first) first = i; for (UINT q = 1; q <= l; q++) if (!(a[i+q] & 0x70001800) && (a[i+q] & 0x7FF) >= T) T = (a[i+q] & 0x7FF) + 1; if (op == 2 && pos < 0 && (a[i+2] & 0x7F0018FF) == 0x2000000C && (a[i+3] & 0x7F001800) == 0x11000000) pos = a[i+3] & 0x7FF; }
        i += 1 + l; }
    { static const BYTE F[] = { 7, 5, 4, 10, 9, 8, 11, 14, 15 }; for (UINT i = 0; i < sizeof F && H < 0; i++) if (!(used >> F[i] & 1)) H = F[i]; } if (H < 0) goto end;
    for (int i = 0; i < 12; i++) if (pos >= 0 && in[i] == pos) us = i; if (!first || in[0] < 0 || us < 1 || in[us+1] < 0 || in[us+2] < 0 || in[us+3] < 0 || T + 3 > 32) goto end;
    { DWORD A = T, S = T + 1, B = T + 2, uv = 0x10000000 | in[0], P = 0x10000000 | pos, c0 = 0x20000000 | 220, c1 = 0x20000000 | 221, c2 = 0x20000000 | 222, c3 = 0x20000000 | 223, NEG = 0x01000000, SAT = 0x00100000;
      #define OP2(op, ds, s0) { o[m++] = 0x02000000 | (op); o[m++] = 0x80000000 | (ds); o[m++] = s0; }
      #define OP3(op, ds, s0, s1) { o[m++] = 0x03000000 | (op); o[m++] = 0x80000000 | (ds); o[m++] = s0; o[m++] = s1; }
      #define OP4(op, ds, s0, s1, s2) { o[m++] = 0x04000000 | (op); o[m++] = 0x80000000 | (ds); o[m++] = s0; o[m++] = s1; o[m++] = s2; }
      UINT lf, ls[3]; DWORD lm; int lr = litFind(a, n, first, &lf, ls, &lm); o[0] = a[0]; memcpy(o + 1, a + 1, (first - 1)*4); m = first; o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F0800 | H; if (lr >= 0) m = litDef(o, m);
      OP3(2, B | mX | mY | mZ, SW(0x2000000C, XYZW), SW(P | NEG, XYZW))                       /* взгляд: камера - точка */
      OP3(8, S | mX, SW(B, XYZW), SW(0x10000000 | in[us+1], XYZW)) OP3(8, S | mY, SW(B, XYZW), SW(0x10000000 | in[us+2], XYZW)) OP3(8, S | mZ, SW(B, XYZW), SW(0x10000000 | in[us+3], XYZW))
      OP3(8, B | mW, SW(B, XYZW), SW(B, XYZW)) OP2(7, B | mW, SW(B, WW)) OP3(5, S | mX | mY | mZ, SW(S, XYZW), SW(B, WW)) OP3(11, S | mZ, SW(S, ZZ), SW(c2, XX)) OP2(6, S | mZ, SW(S, ZZ))
      OP4(4, B | mZ | SAT, SW(B, WW), SW(c2, YY), SW(c2 | NEG, ZZ)) OP3(5, S | mZ, SW(S, ZZ), SW(B, ZZ)) OP3(5, S | mX | mY, SW(S, XYZW), SW(S, ZZ)) OP3(5, S | mX | mY, SW(S, XYZW), SW(c0 | NEG, XYZW)) OP2(1, S | mZ | mW, SW(c0, XYZW))
      OP3(5, A | mX | mY, SW(uv, XYZW), SW(c3, XYZW)) OP2(1, A | mZ | mW, SW(c1, XYZW))
      for (int q = 0; q < STEPS; q++) { OP3(0x5F, B | 0xF0000, SW(A, XYZW), 0xA0E40800 | H) OP3(2, B | mW, SW(A, ZZ), SW(B | NEG, WW)) OP4(0x58, B | mX | mY | mZ, SW(B | NEG, WW), SW(c0, WW), SW(S, XYZW)) OP3(2, A | mX | mY | mZ, SW(A, XYZW), SW(B, XYZW)) }
      OP3(5, A | mX | mY, SW(A, XYZW), SW(c3, 0xEE))
      for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (lr >= 0 && i == lf) m = litOut(o, m, lr, S, B, lm); o[m++] = a[i]; for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (q > 1 && (w & 0x70001FFF) == (0x10000000 | (DWORD)in[0])) w = (w & ~0x70001FFF) | A; if (q == 1 && lr >= 0 && (i == ls[0] || i == ls[1] || i == ls[2])) w &= ~SAT; o[m++] = w; } i += 1 + l; }
      o[m++] = 0xFFFF; HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); if (h) r = 0; Log("камни: шейдер %x -> %x (%x), регистры с %d, слов %d", ps, r, h, T, m); }
end: if (!r) Log("камни: шейдер %x не подходит (позиция %d, место %d, регистров %d)", ps, pos, first, T); KEEP(ps); PC[npc].ps = ps; PC[npc].sl = *sl = H; PC[npc++].sh = r; return r;
}
/* Даль: плитка земли, повторённая сотни раз, складывается в волны. Дальше 25 м цвет и рельеф плавно переходят в сумму двух повёрнутых
   увеличенных копий (a + b - среднее). Только природные текстуры: кладку крутить нельзя. */
#ifndef WNEAR
#define WNEAR 25.f
#endif
static const DWORD NAT[] = { 0xc09da60f, 0x329d5179, 0xad2142e5, 0x723e2b39, 0xaca683d3, 0xa879af01, 0xeb175ca6, 0xd4ecb66c, 0xc7a0b059, 0xb52b6b96, 0x27c15320, 0x69979322, 0xdf62f9c0, 0x3e141609, 0xa81d52d0, 0xa094a34c, 0x3ed40cce, 0xaf208280, 0x3308f373, 0x7c23e4c6, 0x0f5a27ea, 0x136c6e20, 0xbe73b9d5, 0x6b576465, 0x9ca4b1c7, 0x25beef0d, 0xcc702ae9, 0xf84795ef, 0xf283843f, 0x29d49bed, 0xd8f61d43, 0x5bdd6e89, 0x232044f6, 0x2d38ef06, 0x63477050, 0x252c6af6, 0xaecb618d, 0x14018d0d, 0xb8d0a822, 0x967ed74d, 0xf81b6a2a, 0xab480e98, 0xe57fbd8f, 0xf69976ab, 0x17152215, 0xa8bb96f7, 0x492c5b97, 0x750f97e0, 0xd35c0687, 0xaf8e6135, 0x2b078fc6, 0x47499509 };
#define NNAT (sizeof NAT/sizeof *NAT)
static BYTE natf[4096]; static int nat(DWORD k) { if (!natf[k & 4095]) return 0; for (UINT i = 0; i < NNAT; i++) if (NAT[i] == k) return 1; return 0; }
static struct { IDirect3DPixelShader9 *ps, *sh; int two; } WC[256]; static int nwc;
static IDirect3DPixelShader9 *wide(Dev *d, IDirect3DPixelShader9 *ps, int *two) {
    for (int i = 0; i < nwc; i++) if (WC[i].ps == ps) { *two = WC[i].two; return WC[i].sh; } if (nwc == 256) SWEEP(WC, nwc, ps) if (nwc == 256) return 0; static DWORD a[4600], o[9216]; UINT sz = sizeof a; IDirect3DPixelShader9 *r = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0;
    UINT n = sz/4, m, first = 0, T = 0; int pos = -1, used = 0, bad = a[0] != 0xFFFF0300;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (op != 0x1F && op != 0x51 && op != 0x30 && op != 0x2F) { if (!first) first = i; for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (!(w & 0x70001800) && (w & 0x7FF) >= T) T = (w & 0x7FF) + 1; if ((w & 0x70001800) == 0x20000000 && (w & 0x7FF) >= 215 && (w & 0x7FF) < 220) bad = 1; }
            if (op == 2 && pos < 0) { DWORD u = a[i+2] & 0x700018FF, v = a[i+3] & 0x700018FF; if (u == 0x2000000C && (v & ~0xFFu) == 0x10000000) pos = v & 31; if (v == 0x2000000C && (u & ~0xFFu) == 0x10000000) pos = u & 31; }
            if (a[i] == 0x03000042 && (a[i+3] & 0x700018FF) >= 0x20000800 && (a[i+3] & 0x7FF) < 4) used |= 1 << (a[i+3] & 3); }
        i += 1 + l; }
    *two = (used & 12) == 12; if (bad || !first || pos < 0 || (used & 3) != 3 || T + 5 > 32) goto end;
    { DWORD W = T, A = T + 1, X = T + 2, Y = T + 3, Z = T + 4, P = 0x10000000 | pos; const DWORD C = 0x20000000, NEG = 0x01000000, ALL = 0xF0000; const DWORD XYXY = 0x440000, ZWZW = 0xEE0000, ID = 0xE40000;
      #define SR(reg, sw) (0x80000000 | (reg) | (sw))
      static const float K[4][4] = { { .5f, .5f, .65f, 12 }, { 1/60.f, WNEAR/60, .37f, 0 }, { .184485f, -.139019f, .139019f, .184485f }, { .023799f, .069117f, -.069117f, .023799f } }; static const int KN[4] = { 215, 217, 218, 219 };
      memcpy(o, a, first*4); m = first; for (int k = 0; k < 4; k++) { o[m++] = 0x05000051; o[m++] = 0xA00F0000 | KN[k]; memcpy(o + m, K[k], 16); m += 4; }
      OP3(2, X | 0x70000, SR(C | 12, ID), SR(P | NEG, ID)) OP3(8, X | 0x80000, SR(X, ID), SR(X, ID)) OP2(7, X | 0x80000, SR(X, 0xFF0000)) OP2(6, X | 0x80000, SR(X, 0xFF0000)) OP4(4, X | 0x80000 | 0x00100000, SR(X, 0xFF0000), SR(C | 217, 0), SR(C | 217 | NEG, 0x550000)) OP3(5, W | ALL, SR(X, 0xFF0000), SR(C | 216, ID))
      for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; int hit = a[i] == 0x03000042 && (a[i+3] & 0x700018FF) >= 0x20000800 && (a[i+3] & 0x7FF) < 4; DWORD u = a[i+2], S = a[i+3], D = a[i+1];
        if (m + 80 > sizeof o/4) goto end;
        if (hit) for (int k = 0; k < 4; k++) OP4(0x5A, A | 0x10000 << k, u, SR(C | (218 + k/2), k & 1 ? ZWZW : ID), SR(C | 217, 0xAA0000))
        for (UINT q = 0; q <= l; q++) o[m++] = a[i+q];
        if (hit) { OP3(0x42, X | ALL, SR(A, XYXY), S) OP3(0x42, Y | ALL, SR(A, ZWZW), S) OP3(0x5F, Z | ALL, SR(C | 215, ID), S) OP3(2, X | ALL, SR(X, ID), SR(Y, ID)) OP3(2, Y | ALL, SR(Z, ID), SR(Z, ID)) OP3(2, X | ALL, SR(X, ID), SR(Y | NEG, ID)) OP4(4, X | ALL, SR(X, ID), SR(C | 215, 0xAA0000), SR(Z, ID)) OP4(0x12, (D & 0xF07FF), SR(W, (S & 3)*0x550000), SR(X, ID), SR(D & 0x7FF, ID)) }
        i += 1 + l; }
      o[m++] = 0xFFFF; HRESULT h = IDirect3DDevice9_CreatePixelShader(d, o, &r); if (h) r = 0; Log("даль: шейдер %x -> %x (%x), место %d, регистры с %d, слов %d, материалов %d", ps, r, h, pos, T, m, 1 + *two);
#ifdef WDUMP
      { static int nd; char q[] = "wide0.ps"; q[4] += nd++; DWORD g; HANDLE f = CreateFileA(q, GENERIC_WRITE, 0, 0, 2, 0, 0); WriteFile(f, o, m*4, &g, 0); CloseHandle(f); }
#endif
    }
end: if (!r) Log("даль: шейдер %x не подходит (место %d, текстуры %x, регистров %d)", ps, pos, used, T); KEEP(ps); WC[nwc].ps = ps; WC[nwc].two = *two; WC[nwc++].sh = r; return r;
}
/* ---- инерция волос и плащей: верх сетки держится за кость, свободный край отстаёт маятником и колышется. Смещение добавляется в шейдере после костей,
   во всех проходах одинаково (тени, глубина, цвет). Сетка узнаётся по текстуре в цветном проходе, дальше по буферу вершин. ---- */
#include "sway_keys.h"
typedef struct { IDirect3DVertexBuffer9 *vb; UINT at, nv; DWORD sum; int kind, chk; float zt, len, p[3]; BYTE bi[4]; float w[4]; } Mesh; static Mesh Me[64]; static int nme;
typedef struct { int m, fr; DWORD ms; float p[3], q[3], v[3], ph, sp; } Sway; static Sway Sw[96]; static struct { IDirect3DVertexShader9 *vs, *sh; int R; } SC[64]; static int nsc; static BYTE swf[4096];
static int kindOf(DWORD k) { if (!swf[k & 4095]) return 0; for (UINT i = 0; i < sizeof CAPE/4; i++) if (CAPE[i] == k) return 2; for (UINT i = 0; i < sizeof HAIR/4; i++) if (HAIR[i] == k) return 1; return 0; }
static IDirect3DVertexShader9 *skinned(Dev *d, IDirect3DVertexShader9 *vs, int *R) {
    for (int i = 0; i < nsc; i++) if (SC[i].vs == vs) { *R = SC[i].R; return SC[i].sh; } if (nsc == 64) SWEEP(SC, nsc, vs) if (nsc == 64) return 0; static DWORD a[4096], o[4200]; UINT sz = sizeof a; IDirect3DVertexShader9 *r = 0; if (IDirect3DVertexShader9_GetFunction(vs, a, &sz)) return 0;
    UINT n = sz/4, at = 0, T = 0, m; int pos = -1, bw = -1, rel = 0; BYTE cu[256]; memset(cu, 0, 256); *R = -1;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (op == 0x1F) { if ((a[i+2] & 0x70001800) == 0x10000000) { if ((a[i+1] & 0xF001F) == 0) pos = a[i+2] & 31; if ((a[i+1] & 0xF001F) == 1) bw = a[i+2] & 31; } }
        else if (op == 0x51) cu[a[i+1] & 255] = 1;
        else for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (!(w & 0x80000000)) continue; if (!(w & 0x70001800) && (w & 0x7FF) >= T) T = (w & 0x7FF) + 1; if ((w & 0x70001800) == 0x20000000) { cu[w & 255] = 1; if (w & 0x2000) rel = 1; } }
        if (op == 4 && !at && bw >= 0 && l == 4 && a[i+3] == (0x90FF0000 | (DWORD)bw) && (a[i+1] & 0x70000) == 0x70000 && (a[i+1] & 31) == (a[i+4] & 31)) at = i + 5;
        i += 1 + l; }
    for (int c = 13; c < 100 && *R < 0; c++) if (!(cu[c] | cu[c+1] | cu[c+2] | cu[c+3])) *R = c;
    if (a[0] == 0xFFFE0300 && at && rel && pos >= 0 && T + 2 <= 32 && *R >= 0) { DWORD D = a[at-4] & 31, H = T, X = T + 1, P = 0x10000000 | pos, A = 0x20000000 | *R; memcpy(o, a, at*4); m = at;
        OP4(4, H | mW | 0x00100000, SW(P, ZZ), SW(A, XX), SW(A, YY)) OP3(5, H | mW, SW(H, WW), SW(H, WW)) OP3(8, X | mX, SW(P, XYZW), SW(A + 1, XYZW)) OP3(2, X | mX, SW(X, XX), SW(A + 1, WW)) OP2(0x13, X | mX, SW(X, XX)) OP4(4, X | mX, SW(X, XX), SW(A, ZZ), SW(A, WW))
        OP2(0x25, H | mX | mY, SW(X, XX)) OP4(4, X | mX | mY | mZ, SW(A + 2, XYZW), SW(H, YY), SW(A + 3, XYZW)) OP4(4, D | mX | mY | mZ, SW(H, WW), SW(X, XYZW), SW(D, XYZW))
        memcpy(o + m, a + at, (n - at)*4); if (IDirect3DDevice9_CreateVertexShader(d, o, &r)) r = 0; }
    Log("волосы: шейдер вершин %x -> %x (место %d, регистров %d, константы с %d)", vs, r, at, T, *R); KEEP(vs); SC[nsc].vs = vs; SC[nsc].R = *R; SC[nsc++].sh = r; return r;
}
static struct { IDirect3DPixelShader9 *ps; DWORD m; } SM[256]; static DWORD samples(IDirect3DPixelShader9 *ps) {   /* какие s0..s15 объявлены в шейдере; бит 16 — есть второй выход */
    int i = ((DWORD)ps >> 3) & 255; if (SM[i].ps == ps) return SM[i].m; static DWORD a[4600]; UINT sz = sizeof a; DWORD m = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0; UINT n = sz/4;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } if (op == 0x1F && (a[i+2] & 0x70001800) == 0x20000800) m |= 1u << (a[i+2] & 15); else if (op != 0x51 && op != 0x1F && (a[i+1] & 0xF0001FFF) == 0x80000801) m |= 0x10000; i += 1 + (a[i] >> 24 & 15); } UNKEEP(SM[i].ps); KEEP(ps); SM[i].ps = ps; SM[i].m = m; return m; }
static DWORD sumOf(BYTE *a, UINT nv, UINT st) { DWORD h = nv; for (UINT j = 0; j < nv; j += 1 + nv/16) h = h*31 + *(DWORD *)(a + j*st) + ((DWORD *)(a + j*st))[1]; return h; }
static void learn(Dev *d, IDirect3DVertexBuffer9 *vb, UINT of, UINT at, UINT nv, int kind) {
    if (nme == 64) return; D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; int ok = 0; IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return; HRESULT hr = IDirect3DVertexDeclaration9_GetDeclaration(dc, e, &ne); IDirect3DVertexDeclaration9_Release(dc); if (hr) return;
    for (UINT i = 0; i < ne && e[i].Stream != 0xFF; i++) ok |= e[i].Usage == 0 && e[i].Type == 10 && !e[i].Offset ? 1 : e[i].Usage == 2 && e[i].Type == 5 && e[i].Offset == 24 ? 2 : e[i].Usage == 1 && e[i].Type == 8 && e[i].Offset == 28 ? 4 : 0; if (ok != 7) return;
    BYTE *a; if (IDirect3DVertexBuffer9_Lock(vb, of + at*32, nv*32, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return; Mesh *m = &Me[nme]; float lo = 1e9f, hi = -1e9f; UINT top = 0; for (UINT j = 0; j < nv; j++) { float z = ((short *)(a + j*32))[2]*(10/32767.f); if (z < lo) lo = z; if (z > hi) { hi = z; top = j; } }
    m->sum = sumOf(a, nv, 32); short *q = (short *)(a + top*32); for (int i = 0; i < 3; i++) m->p[i] = q[i]*(10/32767.f); for (int i = 0; i < 4; i++) { m->bi[i] = a[top*32 + 24 + i]; m->w[i] = a[top*32 + 28 + i]/255.f; } IDirect3DVertexBuffer9_Unlock(vb);
    m->vb = vb; m->at = at; m->nv = nv; m->kind = kind; m->chk = frameNo; m->zt = kind == 2 ? hi - (hi - lo)*.12f : hi - .03f; m->len = kind == 2 ? (hi - lo)*.88f : .40f; if (m->len < .05f) m->len = .05f; nme++; Log("волосы: %s, вершин %d, высота %d..%d мм", kind == 2 ? "плащ" : "причёска", nv, (int)(lo*1000), (int)(hi*1000));
}
#ifndef HAIRMAX
#define HAIRMAX .075f
#endif
#ifndef CAPEMAX
#define CAPEMAX .16f
#endif
static float sinf2(float x) { __asm__("fsin" : "+t"(x)); return x; }
static Sway *step(int mi, const float *p) {
    Mesh *m = &Me[mi]; Sway *s = 0, *f = &Sw[0]; for (int i = 0; i < 96; i++) { Sway *q = &Sw[i]; if (q->m == mi + 1 && frameNo - q->fr < 30) { float a = q->p[0] - p[0], b = q->p[1] - p[1], c = q->p[2] - p[2]; if (a*a + b*b + c*c < .5f) { s = q; break; } } if (q->fr < f->fr) f = q; }
    if (!s) { s = f; memset(s, 0, sizeof *s); s->m = mi + 1; s->fr = frameNo; s->ms = GetTickCount(); s->ph = (float)(mi*37 % 100)/100; for (int i = 0; i < 3; i++) s->p[i] = s->q[i] = p[i]; return s; }
    if (s->fr == frameNo) return s; DWORD now = GetTickCount(); float dt = (now - s->ms)*.001f; if (dt < .004f) dt = .004f; if (dt > .05f) dt = .05f; s->ms = now; s->fr = frameNo;
    float w = m->kind == 2 ? 7.f : 12.f, K = w*w, C = (m->kind == 2 ? .7f : .55f)*w, L = 0, V = 0; for (int i = 0; i < 3; i++) { float d0 = (p[i] - s->p[i])/dt; V += d0*d0; }
    for (int j = 0; j < 4; j++) for (int i = 0; i < 3; i++) { float t = s->p[i] + (p[i] - s->p[i])*(j + 1)*.25f, vt = (p[i] - s->p[i])/dt; s->v[i] += (K*(t - s->q[i]) + C*(vt*.6f - s->v[i]))*dt*.25f; s->q[i] += s->v[i]*dt*.25f; }
    for (int i = 0; i < 3; i++) { s->p[i] = p[i]; float l = s->q[i] - p[i]; L += l*l; } if (L > 1.f) for (int i = 0; i < 3; i++) { s->q[i] = p[i]; s->v[i] = 0; }
    s->sp += (sq(V) - s->sp)*(dt*4); if (s->sp > 8) s->sp = 8; s->ph += dt*(m->kind == 2 ? .55f + .22f*s->sp : .8f + .25f*s->sp); s->ph -= fl(s->ph); return s;
}
static int swayCheck(Dev *d, UINT at, UINT nv, int learnKind) {   /* номер сетки или -1 */
    int maybe = learnKind; for (int i = 0; i < nme && !maybe; i++) maybe = Me[i].nv == nv && Me[i].at == at; if (!maybe) return -1; IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return -1; IDirect3DVertexBuffer9_Release(vb); if (st != 32) return -1;
    for (int i = 0; i < nme; i++) if (Me[i].vb == vb && Me[i].at == at && Me[i].nv == nv) { if (frameNo - Me[i].chk > 90) { BYTE *a; Me[i].chk = frameNo; if (IDirect3DVertexBuffer9_Lock(vb, of + at*32, nv*32, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return -1; DWORD h = sumOf(a, nv, 32); IDirect3DVertexBuffer9_Unlock(vb); if (h != Me[i].sum) { Me[i] = Me[--nme]; for (int j = 0; j < 96; j++) Sw[j].m = 0; return -1; } } return i; }
    if (learnKind) { int k = nme; learn(d, vb, of, at, nv, learnKind); if (nme > k) return k; } return -1;
}
static int worldOf(Dev *d, const float *v, const BYTE *bi, const float *w, float *pw) {   /* кости в осях персонажа, c8..c10 переносят в мир */
    float p[3] = {0}, W[12]; for (int j = 0; j < 4; j++) if (w[j] > 0) { float c[12]; if (120 + 3*bi[j] + 3 > 256) return 0; IDirect3DDevice9_GetVertexShaderConstantF(d, 120 + 3*bi[j], c, 3); for (int i = 0; i < 3; i++) p[i] += w[j]*(c[4*i]*v[0] + c[4*i+1]*v[1] + c[4*i+2]*v[2] + c[4*i+3]); }
    IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); for (int i = 0; i < 3; i++) pw[i] = W[4*i]*p[0] + W[4*i+1]*p[1] + W[4*i+2]*p[2] + W[4*i+3]; return 1; }
static IDirect3DVertexShader9 *sway(Dev *d, int mi, float *old, int *R) {   /* ставит шейдер и константы, возвращает прежний шейдер */
    IDirect3DVertexShader9 *vs = 0, *sh; IDirect3DDevice9_GetVertexShader(d, &vs); if (!vs) return 0; IDirect3DVertexShader9_Release(vs); if (!ripe(sh = skinned(d, vs, R))) return 0; Mesh *m = &Me[mi]; float W[12], pw[3], lw[3]; if (!worldOf(d, m->p, m->bi, m->w, pw)) return 0; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3);      /* кости в осях персонажа, инерция считается в мире */
    Sway *s = step(mi, pw); float mx = m->kind == 2 ? CAPEMAX : HAIRMAX, l[3], L = 0; for (int i = 0; i < 3; i++) lw[i] = (s->q[i] - pw[i])*(i == 2 ? .5f : 1.f); for (int i = 0; i < 3; i++) { l[i] = W[i]*lw[0] + W[4+i]*lw[1] + W[8+i]*lw[2]; L += l[i]*l[i]; } L = sq(L); float g = mx/(mx + L), am = m->kind == 2 ? .012f + .006f*s->sp : .003f + .0018f*s->sp, th = 6.2832f*s->ph;
    float c[16] = { -10/m->len, m->zt/m->len, 6.28319f, -3.14159f, m->kind == 2 ? 5.f : 25.f, m->kind == 2 ? 6.f : 25.f, m->kind == 2 ? 13.f : 40.f, s->ph, am, am*sinf2(th*.5f), am*.25f, 0, l[0]*g, l[1]*g, l[2]*g, 0 };
#ifdef SWDBG
    { static int fr; static float mL, mS; if (L*g > mL) mL = L*g; if (s->sp > mS) mS = s->sp; if (frameNo - fr > 180) { fr = frameNo; Log("волосы: сетка %d (%d), отставание до %d мм, скорость до %d см/с", mi, m->kind, (int)(mL*1000), (int)(mS*100)); mL = mS = 0; } }
#endif
    IDirect3DDevice9_GetVertexShaderConstantF(d, *R, old, 4); IDirect3DDevice9_SetVertexShaderConstantF(d, *R, c, 4); IDirect3DDevice9_SetVertexShader(d, sh); return vs;
}
#ifndef NOCLOTH
#include "cloth.h"
#else
#include "cape.h"      /* cl_wave нужен огню и без ткани */
#endif
static int fireKey(DWORD z); static int fire(Dev *d, int f, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r);
#ifdef FIRELOG   /* каким шейдером, как смешивается и где горит */
#include "fire_keys.h"
static void fireLog(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static struct { void *p; DWORD k; int x, y; } L[300]; static int nl; DWORD key = 0; int at = 0; for (int i = 0; i < 3 && !key; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD y = HdKey(x); IDirect3DBaseTexture9_Release(x); for (UINT j = 0; y && j < sizeof FIREK/4; j++) if (FIREK[j] == y) { key = y; at = i; } } if (!key) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DVertexShader9 *vs = 0; IDirect3DDevice9_GetPixelShader(d, &ps); IDirect3DDevice9_GetVertexShader(d, &vs); if (ps) IDirect3DPixelShader9_Release(ps); if (vs) IDirect3DVertexShader9_Release(vs); if (!ps || !(samples(ps) >> at & 1)) return; float W[12], c[4], e[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 128, c, 1); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1); int X = (int)W[3], Y = (int)W[7]; for (int i = 0; i < nl; i++) if (L[i].p == ps && L[i].k == key && L[i].x == X && L[i].y == Y) return; if (nl == 300) return; L[nl].p = ps; L[nl].k = key; L[nl].x = X; L[nl++].y = Y;
    DWORD q[5]; static const DWORD Q[] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_ZWRITEENABLE, D3DRS_CULLMODE }; for (int i = 0; i < 5; i++) IDirect3DDevice9_GetRenderState(d, Q[i], &q[i]); IDirect3DVertexBuffer9 *vb = 0; UINT o, st = 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &o, &st); if (vb) IDirect3DVertexBuffer9_Release(vb);
    Log("огонь: %08x в s%d ps %x vs %x тр %d верш %d шаг %d смеш %d %d %d глуб %d отсеч %d цвет %d %d %d %d место %d %d %d глаз %d %d %d", key, at, ps, vs, n, nv, st, q[0], q[1], q[2], q[3], q[4], (int)(c[0]*100), (int)(c[1]*100), (int)(c[2]*100), (int)(c[3]*100), X, Y, (int)W[11], (int)e[0], (int)e[1], (int)e[2]);
}
#endif
#define EZC(k) (k[2] == 0xec919741 || k[1] == 0xec919741 || nv == 536 || nv == 686)
#ifdef CAPEDUMP   /* захват ткани: игра считает её на процессоре и кладёт готовые точки (float3) в буфер. Сетка, потом точки каждый кадр -> capes.bin */
static void capeDump(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static struct { UINT nv, n; DWORD k; int fr, x, y; } C[24]; static int nc, sz, ldc; static HANDLE f; static IDirect3DVertexDeclaration9 *dcs[64]; static BYTE dck[64], dnr[64]; static int ndc; DWORD g; if (sz > 260000000 || nv > 1500 || nv < 20) return;
    IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return; int q = -1; for (int i = 0; i < ndc; i++) if (dcs[i] == dc) q = i; if (q < 0 && ndc < 64) { D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; int ok = 0; IDirect3DVertexDeclaration9_GetDeclaration(dc, e, &ne); for (UINT i = 0; i < ne && e[i].Stream != 0xFF; i++) { if (!e[i].Stream && !e[i].Usage && e[i].Type == 2 && !e[i].Offset) ok |= 1; if (!e[i].Stream && e[i].Usage == 3) { ok |= 2; dnr[ndc] = (BYTE)e[i].Offset; } if (e[i].Usage == 1) ok |= 4; } dcs[ndc] = dc; dck[ndc] = ok == 3; q = ndc++; } IDirect3DVertexDeclaration9_Release(dc); if (q < 0 || !dck[q]) return;
    IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return; IDirect3DVertexBuffer9_Release(vb); D3DVERTEXBUFFER_DESC vd; IDirect3DVertexBuffer9_GetDesc(vb, &vd); if (!(vd.Usage & D3DUSAGE_DYNAMIC)) return; IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); } if (e.MultiSampleType != 4) return;
    DWORD k[3] = {0}; for (int i = 0; i < 3; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (x) { k[i] = HdKey(x); IDirect3DBaseTexture9_Release(x); } } float W[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); if (!EZC(k)) return; int c = -1; for (int i = 0; i < nc; i++) if (C[i].nv == nv && C[i].n == n && C[i].k == (k[1] ^ k[2])) c = i; if (c >= 0 && C[c].fr == frameNo) return;
    if (!f) { char p[MAX_PATH + 16]; int i = 0; while (dir[i]) { p[i] = dir[i]; i++; } const char *w = "capes.bin"; while ((p[i++] = *w++)) {} f = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) { f = 0; return; } }
    if (c < 0) { if (nc == 24) return; IDirect3DIndexBuffer9 *ib = 0; WORD *x; DWORD cu, y; IDirect3DDevice9_GetIndices(d, &ib); IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &cu); if (!ib) return; if (!IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { c = nc++; C[c].nv = nv; C[c].n = n; C[c].k = k[1] ^ k[2]; DWORD h[10] = { 1, c, nv, n, k[0], k[1], k[2], cu, st, mi }; y = dnr[q]; WriteFile(f, h, 40, &g, 0); WriteFile(f, &y, 4, &g, 0); WriteFile(f, x, n*6, &g, 0); IDirect3DIndexBuffer9_Unlock(ib); Log("ткань: сетка %d, вершин %d, треугольников %d, шаг %d, картинки %08x %08x %08x", c, nv, n, st, k[0], k[1], k[2]); } IDirect3DIndexBuffer9_Release(ib); if (c < 0) return; }
    BYTE *a; if (IDirect3DVertexBuffer9_Lock(vb, of + (b + mi)*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return; C[c].fr = frameNo; DWORD h[10] = { 2, c, frameNo, GetTickCount(), nv*st }; WriteFile(f, h, 40, &g, 0); WriteFile(f, W, 48, &g, 0); WriteFile(f, a, nv*st, &g, 0); IDirect3DVertexBuffer9_Unlock(vb); sz += 88 + nv*st;
}
#endif
#ifdef SOWN
static IDirect3DBaseTexture9 *gt;
#define SOW(x) gt = x;
#else
#define SOW(x)
#endif
static int wall(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r);
#include "wet_keys.h"
static int wetKey(const DWORD *k) { for (UINT j = 0; j < sizeof WETK/sizeof *WETK; j++) if ((k[0] && k[0] == WETK[j].k) || (k[1] && k[1] == WETK[j].k)) return 1; return 0; }
static int wetSkip(Dev *d, const DWORD *key, INT b, UINT mi, UINT s, UINT n);
static void wet(Dev *d, const DWORD *key, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n);
static HRESULT Draw0(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static int cnt; int gr = 0, st = 0, mt = 0, na = 0; DWORD wk_[4] = {0}; if (busy || t != D3DPT_TRIANGLELIST) return base(d, t, b, mi, nv, s, n); if (++cnt % 5000 == 0) { busy = 1; soft(d); busy = 0; }
    for (int i = 0; i < 4; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD y = HdKey(x); IDirect3DBaseTexture9_Release(x); if (!y) continue; wk_[i] = y; na |= nat(y) << i; for (int j = 0; j < NG; j++) if (y == G[j]) { gr |= 1 << i; SOW(x) } for (int j = 1; j < NM; j++) if (i > 1 && y == M[j].key && M[j].t) { st = i; mt = j; } }
    { static BYTE pf[4096]; static int pi, in; if (!pi) { pi = 1; for (UINT i = 0; i < sizeof PPL/4; i++) pf[PPL[i] & 4095] = 1; } if (!in) for (int i = 0; i < 4; i++) if (wk_[i] && pf[wk_[i] & 4095]) { int A = 0, B = sizeof PPL/4 - 1, hit = 0; while (A <= B) { int m = (A + B)/2; if (PPL[m] == wk_[i]) { hit = 1; break; } if (PPL[m] < wk_[i]) A = m + 1; else B = m - 1; }      /* персонажи: тень мягче, иначе от головы на плечах рваное пятно */
        float o_[4]; if (hit && !IDirect3DDevice9_GetPixelShaderConstantF(d, 77, o_, 1) && o_[0] > 1.2f && o_[0] < 1.4f) { float n_[4] = { LV(47, PPR), LV(47, PPR), LV(47, PPR), LV(47, PPR) }; IDirect3DDevice9_SetPixelShaderConstantF(d, 77, n_, 1); in = 1; HRESULT r_ = Draw0(d, t, b, mi, nv, s, n); in = 0; IDirect3DDevice9_SetPixelShaderConstantF(d, 77, o_, 1); return r_; } if (hit) break; } }
#ifdef WHERE
    { static DWORD seen[600]; static int ns; IDirect3DVertexBuffer9 *vb = 0; UINT of, sd = 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &sd); if (vb) IDirect3DVertexBuffer9_Release(vb); float c[16], ey[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, c, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); DWORD k[4] = {0}; for (int i = 0; i < 4; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (x) { k[i] = HdKey(x); IDirect3DBaseTexture9_Release(x); } }
      float dx = c[3] - ey[0], dy = c[7] - ey[1]; DWORD h = k[0]*31 ^ k[1]*7 ^ k[2]*3 ^ k[3] ^ sd << 20; int f = 0; for (int i = 0; i < ns; i++) f |= seen[i] == h; if (!f && ns < 600 && (k[0] | k[1] | k[2]) && dx*dx + dy*dy < 900) { seen[ns++] = h; Log("какие: %08x %08x %08x %08x шаг %d тр %d место %d %d %d", k[0], k[1], k[2], k[3], sd, n, (int)c[3], (int)c[7], (int)c[11]); } }
#endif
#ifdef WETLOG   /* где в игре лужи и вода и чем рисуются */
    { static struct { void *p; int x, y; } W_[400]; static int nw; int h = -1; for (int i = 0; i < 4; i++) for (UINT j = 0; j < sizeof WETK/sizeof *WETK; j++) if (wk_[i] && wk_[i] == WETK[j].k) h = j; if (h >= 0) { IDirect3DPixelShader9 *p_ = 0; IDirect3DVertexShader9 *v_ = 0; IDirect3DDevice9_GetPixelShader(d, &p_); IDirect3DDevice9_GetVertexShader(d, &v_); float w[52], e[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 0, w, 13); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1); int X = (int)w[35], Y = (int)w[39], f = 0; for (int i = 0; i < nw; i++) f |= W_[i].p == p_ && W_[i].x == X && W_[i].y == Y; if (!f && nw < 400) { W_[nw].p = p_; W_[nw].x = X; W_[nw++].y = Y; DWORD bl; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl);
        Log("мокрое: ps %x vs %x тр %d смеш %d картинки %08x %08x %08x %08x место %d %d %d глаз %d %d %d", p_, v_, n, bl, wk_[0], wk_[1], wk_[2], wk_[3], X, Y, (int)w[43], (int)e[0], (int)e[1], (int)e[2]); } if (p_) IDirect3DPixelShader9_Release(p_); if (v_) IDirect3DVertexShader9_Release(v_); } }
#endif
    if (wetKey(wk_)) { HRESULT wr; if (wetSkip(d, wk_, b, mi, s, n)) return D3D_OK; if (!wall(d, wk_, t, b, mi, nv, s, n, &wr)) wr = base(d, t, b, mi, nv, s, n); wet(d, wk_, t, b, mi, nv, s, n); return wr; }      /* лужа и вода: родная картинка, поверх отражение */
    na &= 14; if (!st && !gr && !na) { HRESULT wr; return wall(d, wk_, t, b, mi, nv, s, n, &wr) ? wr : base(d, t, b, mi, nv, s, n); } DWORD ab_, ce; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &ab_); IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce); if (!ce) return base(d, t, b, mi, nv, s, n); HRESULT r; busy = 1; Patch *p;
    IDirect3DPixelShader9 *ps = 0, *sh = 0, *cur; float fo[4]; int wd = 0, hs_ = 0; if (st || na) { IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); if (st && (LB(6) || !ripe(sh = pom(d, ps, &hs_)))) sh = 0; } }
    #define WIDE(q) if (na && (q) && !LB(5)) { int two = 0; IDirect3DPixelShader9 *wq = wide(d, q, &two); if (!ripe(wq)) wq = 0; float f[4] = { two ? na >> 2 & 1 : na >> 1 & 1, two ? na >> 3 & 1 : na >> 1 & 1, two ? na >> 2 & 1 : 0, two ? na >> 3 & 1 : 0 }; if (wq && f[0] + f[1] > 0) { cur = wq; wd = 1; IDirect3DDevice9_GetPixelShaderConstantF(d, 216, fo, 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 216, f, 1); } }
    if (sh && (p = patchOf(d, b, mi, nv, s, n)) && p->su) { float k[4], c[16], old[16]; IDirect3DDevice9_GetVertexShaderConstantF(d, 100, k, 1); float su = p->su*16*k[0], sv = p->sv*16*k[1], lx = 1, ly = 1; if (st == 3) { IDirect3DDevice9_GetPixelShaderConstantF(d, 128, k, 1); if (k[0] && k[1]) { lx = k[0]; ly = k[1]; } }
        c[0] = su*lx*SHG/STEPS; c[1] = sv*ly*SHG/STEPS; c[2] = -1.f/STEPS; c[3] = 0; c[4] = c[5] = 0; c[6] = 1; c[7] = 1; c[8] = .24f; c[9] = 20; c[10] = .5f; c[11] = 0; c[12] = lx; c[13] = ly; c[14] = 1/lx; c[15] = 1/ly;
        IDirect3DBaseTexture9 *ot = 0; DWORD sv_[6]; static const D3DSAMPLERSTATETYPE S[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE }; static const DWORD U[] = { 1, 1, 2, 2, 1, 0 };
        IDirect3DDevice9_GetPixelShaderConstantF(d, 220, old, 4); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 4); IDirect3DDevice9_GetTexture(d, hs_, &ot); IDirect3DDevice9_SetTexture(d, hs_, (void *)M[mt].t); for (int i = 0; i < 6; i++) { IDirect3DDevice9_GetSamplerState(d, hs_, S[i], &sv_[i]); IDirect3DDevice9_SetSamplerState(d, hs_, S[i], U[i]); }
        cur = sh; WIDE(sh) IDirect3DDevice9_SetPixelShader(d, cur); r = base(d, t, b, mi, nv, s, n); IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetTexture(d, hs_, ot); if (ot) IDirect3DBaseTexture9_Release(ot); for (int i = 0; i < 6; i++) IDirect3DDevice9_SetSamplerState(d, hs_, S[i], sv_[i]); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, old, 4);
        static int once; if (once < 4) { once++; Log("камни: участок, uv на метр x1000: %d %d, слой s%d x%d", (int)(su*1000), (int)(sv*1000), st, (int)(lx*1000)); } }
    else { cur = ps; WIDE(ps) if (wd) IDirect3DDevice9_SetPixelShader(d, cur); r = base(d, t, b, mi, nv, s, n); if (wd) IDirect3DDevice9_SetPixelShader(d, ps); }
    if (wd) IDirect3DDevice9_SetPixelShaderConstantF(d, 216, fo, 1);
    if (gr) { IDirect3DPixelShader9 *q = 0; IDirect3DDevice9_GetPixelShader(d, &q); if (q) { IDirect3DPixelShader9_Release(q); gr &= samples(q); } }     /* в s2/s3 может висеть земля от прошлого вызова */
    if (!r && !ab_ && gr) grassy(d, b, mi, nv, s, n, (gr & 12) == 12 || !(gr & 12), gr & 8 ? 3 : 2);      /* в s0/s1 трава лежит у отдельных предметов: клумбы, газоны */
#ifdef SOWN   /* отладка: трава на мостовой */
    if (gt && st && !(gr & 12)) { IDirect3DBaseTexture9 *q[4]; for (int i = 0; i < 4; i++) { IDirect3DDevice9_GetTexture(d, i, &q[i]); } IDirect3DDevice9_SetTexture(d, 0, gt); IDirect3DDevice9_SetTexture(d, st, gt); grassy(d, b, mi, nv, s, n, 1, 2); for (int i = 0; i < 4; i++) { IDirect3DDevice9_SetTexture(d, i, q[i]); if (q[i]) IDirect3DBaseTexture9_Release(q[i]); } }
#endif
    busy = 0; return r;
}
/* ---- пряди: волосы нарисованы на гладкой голове, поэтому поверх неё рисуются ещё слои той же сетки, каждый чуть дальше от кожи. Карта s_<ключ>.tex хранит высоту
   волоска, слой оставляет только те, что до него дорастают, нижние слои темнее. Вершинный шейдер сдвигает точку вдоль нормали до костей, поэтому пряди движутся с головой. ---- */
#include "strand_keys.h"
#ifndef HTH
#define HTH .006f   /* толщина шевелюры на голове, м */
#endif
#ifndef CTH
#define CTH .003f   /* то же у отдельных причёсок */
#endif
#ifndef HFAR
#define HFAR 14.f
#endif
#ifndef SHELLS
#define SHELLS 14
#endif
#ifndef LEAD
#define LEAD .0008f   /* настолько пряди всё же ближе кожи, иначе слои мерцают */
#endif
/* Сено: те же слои, но толще и с дальностью больше; картинка у него в s1. Карты делает ai_textures/hay.py. */
#ifndef HAYTH
#define HAYTH .010f   /* толщина соломы над стогом, м */
#endif
#ifndef HAYFAR
#define HAYFAR 30.f
#endif
#ifndef HAYN
#define HAYN 6
#endif
#ifndef STFAR
#define STFAR 24.f     /* дальше соломинки не рисуются, с 8 м редеют */
#endif
static const DWORD HAYK[] = { 0xc7f31236, 0x464f1673, 0x78102db4, 0xa04336a9, 0x1131b5bd };
static struct { DWORD key; int cut; IDirect3DTexture9 *t; int hay; } Hm[168]; static int nhm; static BYTE stf[4096]; static int strOf(DWORD k) {   /* номер карты + 1 */
    if (!k || !stf[k & 4095]) return 0; for (int i = 0; i < nhm; i++) if (Hm[i].key == k) return i + 1; return 0; }
static IDirect3DTexture9 *load(Dev *d, const char *q);
typedef struct { void *src, *sh; int R; float sc; } Pat;      /* sc: сколько метров в единице координат; у статичных сеток она ещё делится на |w| вершины */ static Pat Sv[128], Sp[128]; static int nsv, nsp;
static IDirect3DVertexShader9 *shellVS(Dev *d, IDirect3DVertexShader9 *vs, int *R, float *sc) {
    for (int i = 0; i < nsv; i++) if (Sv[i].src == vs) { *R = Sv[i].R; *sc = Sv[i].sc; return Sv[i].sh; } if (nsv == 128) SWEEP(Sv, nsv, src) if (nsv == 128) return 0; static DWORD a[4300], o[4400]; UINT sz = sizeof a; IDirect3DVertexShader9 *r = 0; if (IDirect3DVertexShader9_GetFunction(vs, a, &sz)) return 0;
    UINT n = sz/4, first = 0, T = 0, m; int pos = -1, nr = -1, raw = 0; float un = 0; static DWORD dv[256][4]; BYTE cu[256]; memset(cu, 0, 256); memset(dv, 0, sizeof dv); *R = -1;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (op == 0x1F) { if ((a[i+2] & 0x70001800) == 0x10000000) { if ((a[i+1] & 0xF001F) == 0) pos = a[i+2] & 31; if ((a[i+1] & 0xF001F) == 3) nr = a[i+2] & 31; } }
        else if (op == 0x51) { cu[a[i+1] & 255] = 1; memcpy(dv[a[i+1] & 255], a + i + 2, 16); }
        else if (op != 0x30 && op != 0x2F) { if (!first) first = i; for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (!(w & 0x80000000)) continue; if (!(w & 0x70001800) && (w & 0x7FF) >= T) T = (w & 0x7FF) + 1; if ((w & 0x70001800) == 0x20000000) cu[w & 255] = 1; }
            if (op == 2 && nr >= 0 && l == 3 && (a[i+2] & 0x70001800) == 0x20000000 && (a[i+3] & 0x7000181F) == (0x10000000 | (DWORD)nr)) raw = 1;      /* нормаль лежит байтами 0..255 */
            if (op == 5 && pos >= 0 && !un && (a[i+2] & 0x70001800) == 0x20000000 && (a[i+3] & 0x70FF1FFF) == (0x10FF0000 | (DWORD)pos)) memcpy(&un, &dv[a[i+2] & 255][a[i+2] >> 16 & 3], 4); }      /* статичная сетка: xyz множатся на c*|w| */
        i += 1 + l; }
    for (int c = 99; c >= 13 && *R < 0; c--) if (!cu[c]) *R = c;
    if (a[0] == 0xFFFE0300 && first && raw && pos >= 0 && T < 27 && *R >= 0 && un >= 0) { DWORD ln = 0;      /* тень слой берёт от самой поверхности (K.z = подъём в метрах), иначе верхушки светлеют пятнами */ DWORD P = 0x10000000 | pos, V_ = 0x10000000 | nr, K = 0x20000000 | *R; memcpy(o, a, first*4); m = first;
        OP2(1, T | 0xF0000, SW(P, XYZW))
        if (un > 0) { DWORD U = T + 1; OP2(6, U | mW, SW(P, WW) | 0x0B000000) OP4(4, U | mX | mY | mZ, SW(V_, XYZW), SW(K, XX), SW(K, YY)) OP4(4, T | mX | mY | mZ, SW(U, XYZW), SW(U, WW), SW(T, XYZW)) }
        else { OP4(4, T | mX | mY | mZ, SW(V_, XYZW), SW(K, XX), SW(T, XYZW)) OP3(2, T | mX | mY | mZ, SW(T, XYZW), SW(K, YY)) }
        for (UINT i = first; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15, sh = l == 3 && (a[i+3] & 0x700018FF) >= 0x20000054 && (a[i+3] & 0x700018FF) <= 0x20000056 ? (a[i+3] & 255) - 83 : 0; if (sh == 1 && op == 8 && !(a[i+2] & 0x70001800)) ln = a[i+2];
            if (sh && op == 9 && ln && (a[i+1] & 0x70001800) == 0x60000000) { DWORD A = T + 2, B = T + 3, C = T + 4, k = 0x10000u << (sh - 1); if (sh == 1) OP2(0x24, A | mX | mY | mZ, ln) OP3(8, B | k, SW(A, XYZW), a[i+3]) OP3(9, C | k, a[i+2], a[i+3]) if (sh == 3) OP4(4, (a[i+1] & 0x7FF0FFFF) | mX | mY | mZ, SW(B, XYZW), SW(K, ZZ) | 0x01000000, SW(C, XYZW)) i += 1 + l; continue; }
            o[m++] = a[i]; for (UINT q = 1; q <= l; q++) { DWORD w = a[i+q]; if (q > 1 && (w & 0xF0001FFF) == (0x80000000 | P)) w = (w & ~0x70001FFFu) | T; o[m++] = w; } i += 1 + l; }
        o[m++] = 0xFFFF; if (IDirect3DDevice9_CreateVertexShader(d, o, &r)) r = 0; }
    Log("пряди: вершинный %x -> %x (нормаль %d %d, регистров %d, константа %d)", vs, r, nr, raw, T, *R); KEEP(vs); Sv[nsv].src = vs; Sv[nsv].R = *R; Sv[nsv].sc = *sc = un > 0 ? un : 10; Sv[nsv++].sh = r; return r;
}
static IDirect3DPixelShader9 *shellPS(Dev *d, IDirect3DPixelShader9 *ps, DWORD st) {   /* перед чтением цвета (st: 2 у людей, 1 у сена) сверяется с картой прядей, после — затемняет корни */
    for (int i = 0; i < nsp; i++) if (Sp[i].src == ps && Sp[i].R == (int)st) return Sp[i].sh; if (nsp == 128) SWEEP(Sp, nsp, src) if (nsp == 128) return 0; static DWORD a[4600], o[5200]; UINT sz = sizeof a; IDirect3DPixelShader9 *r = 0; if (IDirect3DPixelShader9_GetFunction(ps, a, &sz)) return 0;
    UINT n = sz/4, first = 0, T = 0, m, at = 0; int dep = 0, used = 0;
    for (UINT i = 1; i < n && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15;
        if (op == 0x1F) used |= (a[i+2] & 0x70001FFF) == 0x2000080D; else if (op != 0x51 && op != 0x30 && op != 0x2F) { if (!first) first = i; if (op == 0x28 || op == 0x29 || op == 0x26 || op == 0x1B) dep++; if (op == 0x2B || op == 0x27 || op == 0x1D) dep--;
            for (UINT q = 1; q <= l; q++) if ((a[i+q] & 0x80000000) && !(a[i+q] & 0x70001800) && (a[i+q] & 0x7FF) >= T) T = (a[i+q] & 0x7FF) + 1; if (op == 0x42 && !at && !dep && l == 3 && (a[i+3] & 0x70001FFF) == (0x20000800 | st) && !(a[i+1] & 0x70001800)) at = i; }
        i += 1 + l; }
    if (a[0] == 0xFFFF0300 && at && !used && T < 32) { DWORD K = 0x20000000 | 220, E = 0x20000000 | 221, D = a[at+1] & 0x7FF; memcpy(o, a, first*4); m = first; o[m++] = 0x0200001F; o[m++] = 0x90000000; o[m++] = 0xA00F080D;
        memcpy(o + m, a + first, (at - first)*4); m += at - first; OP3(0x42, T | 0xF0000, a[at+2], 0xA0E4080D) o[m++] = 0x03000002; o[m++] = 0x80000000 | T | mW; o[m++] = SW(T, XX); o[m++] = SW(K | 0x01000000, XX);
        OP2(1, T | mY, SW(T, XX)) OP2(1, T | mX | mZ, SW(T, WW)) { o[m++] = 0x01000041; o[m++] = 0x80000000 | T | 0xF0000; }   /* маска только полная: на неполной сборщик шейдеров DXVK обрывает игру; y >= 0 всегда */ OP3(5, T | mY | 0x00100000, SW(T, YY), SW(K, ZZ)) OP4(4, T | mY, SW(T, YY), SW(K, WW), SW(E, XX))
        o[m++] = a[at]; o[m++] = a[at+1]; o[m++] = a[at+2]; o[m++] = a[at+3]; OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(T, YY)) memcpy(o + m, a + at + 4, (n - at - 4)*4); if (IDirect3DDevice9_CreatePixelShader(d, o, &r)) r = 0; }
    Log("пряди: пиксельный %x -> %x (цвет в слове %d, регистров %d)", ps, r, at, T); KEEP(ps); Sp[nsp].src = ps; Sp[nsp].R = st; Sp[nsp++].sh = r; return r;
}
static HRESULT Draw0(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n);
/* Капюшон или шляпа: у персонажа есть деталь не ниже макушки, кроме головы и волос. Под ней пряди прижимаются, иначе протыкают ткань. */
typedef struct { IDirect3DVertexBuffer9 *vb; UINT at, nv; DWORD sum; int chk; float p[3]; BYTE bi[4]; float w[4]; } Top; static Top Tp[512]; static float Ht[2][64][3]; static int nht[2], htf = -1, htc;
static int skinDecl(Dev *d) { static struct { void *dc; int ok; } C[16]; static int nc; IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return 0; int ok = 0; for (int i = 0; i < 16; i++) if (C[i].dc == dc) { IDirect3DVertexDeclaration9_Release(dc); return C[i].ok; }
    D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; HRESULT hr = IDirect3DVertexDeclaration9_GetDeclaration(dc, e, &ne); IDirect3DVertexDeclaration9_Release(dc); if (hr) return 0;
    for (UINT i = 0; i < ne && e[i].Stream != 0xFF; i++) ok |= e[i].Usage == 0 && e[i].Type == 10 && !e[i].Offset ? 1 : e[i].Usage == 2 && e[i].Type == 5 && e[i].Offset == 24 ? 2 : e[i].Usage == 1 && e[i].Type == 8 && e[i].Offset == 28 ? 4 : 0;
    UNKEEP(C[nc & 15].dc); KEEP(dc); C[nc & 15].dc = dc; C[nc++ & 15].ok = ok == 7; return ok == 7; }
static Top *topOf(Dev *d, UINT at, UINT nv) {
    static int fr = -1, left; if (fr != frameNo) { fr = frameNo; left = 6; } IDirect3DVertexBuffer9 *vb = 0; UINT of, st; if (!skinDecl(d)) return 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return 0; IDirect3DVertexBuffer9_Release(vb); if (st != 32) return 0;
    UINT h = ((DWORD)vb >> 4 ^ at*31 ^ nv*7)*2654435761u >> 23; Top *t = 0, *f = &Tp[h]; for (UINT i = 0; i < 8; i++) { Top *q = &Tp[(h + i) & 511]; if (q->vb == vb && q->at == at && q->nv == nv) { t = q; break; } if (q->chk < f->chk) f = q; }
    if (t && frameNo - t->chk <= 90) return t; if (!left--) { left = 0; return t; } BYTE *a; if (IDirect3DVertexBuffer9_Lock(vb, of + at*32, nv*32, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0;
    DWORD sum = sumOf(a, nv, 32); if (!t || t->sum != sum) { UINT top = 0; short z = -32768; for (UINT j = 0; j < nv; j++) { short q = ((short *)(a + j*32))[2]; if (q > z) { z = q; top = j; } } t = t ? t : f; t->vb = vb; t->at = at; t->nv = nv; t->sum = sum; short *q = (short *)(a + top*32); for (int i = 0; i < 3; i++) t->p[i] = q[i]*(10/32767.f); for (int i = 0; i < 4; i++) { t->bi[i] = a[top*32 + 24 + i]; t->w[i] = a[top*32 + 28 + i]/255.f; } }
    IDirect3DVertexBuffer9_Unlock(vb); t->chk = frameNo; return t; }
static void hatNote(Dev *d, UINT at, UINT nv) {   /* верх детали одежды в этом кадре */
    Top *t = topOf(d, at, nv); float p[3], ey[4]; if (htf != frameNo) { htf = frameNo; htc ^= 1; nht[htc] = 0; } if (!t || nht[htc] == 64 || !worldOf(d, t->p, t->bi, t->w, p)) return; IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); float x = p[0] - ey[0], y = p[1] - ey[1], z = p[2] - ey[2]; if (x*x + y*y + z*z > HFAR*HFAR) return; memcpy(Ht[htc][nht[htc]++], p, 12); }
static int hatOver(Dev *d, UINT at, UINT nv) { Top *t = topOf(d, at, nv); float p[3]; if (!t || !worldOf(d, t->p, t->bi, t->w, p)) return 0;
    for (int f = 0; f < 2; f++) for (int i = 0; i < nht[f]; i++) { float *h = Ht[f][i], x = h[0] - p[0], y = h[1] - p[1], z = h[2] - p[2]; if (x*x + y*y < .0625f && z > -.03f && z < .35f) return 1; } return 0; }
#ifndef STTOP
#define STTOP LV(22, -.045f)      /* тон верхнего слоя соломин */
#define STLOW LV(23, -.08f)       /* нижнего */
#define STBAS LV(24, .2f)       /* затемнение самого стога под ними */
#endif
#include "straws.h"
static void *gstGet(Dev *d, DWORD key, INT b, UINT mi, UINT nv, UINT s, UINT n, float *k); static HRESULT gstPut(Dev *d, void *t, float k, INT b, UINT mi, UINT nv);
static HRESULT furry(Dev *d, int hi, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    DWORD ab_, ce, zf, zw; float W[12], ey[4]; IDirect3DVertexShader9 *vs = 0, *sv; IDirect3DPixelShader9 *ps = 0, *sp; int R; hi--; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &ab_); IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &ce);
    IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); float x = W[3] - ey[0], y = W[7] - ey[1], z = W[11] - ey[2], D = sq(x*x + y*y + z*z), sc; int hay = Hm[hi].hay; float hf = LV(14, HAYFAR), sf_ = LV(15, STFAR), fade = ((hay ? hf : HFAR) - D)*(hay ? LV(17, .1f) : .25f); if (fade > 1) fade = 1;
    if (ab_ || !ce || fade <= .05f || LB(hay ? 2 : 10)) return Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
    if (Hm[hi].cut < 2) { static int fr = -1; if (fr == frameNo) return Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n); fr = frameNo; char q[] = "gfx_hd\\s_00000000.tex"; for (int i = 0; i < 8; i++) q[9+i] = "0123456789abcdef"[Hm[hi].key >> (28 - 4*i) & 15]; Hm[hi].t = load(d, q); Hm[hi].cut += 2; }   /* не больше одной карты за кадр */
    IDirect3DDevice9_GetVertexShader(d, &vs); IDirect3DDevice9_GetPixelShader(d, &ps); if (vs) IDirect3DVertexShader9_Release(vs); if (ps) IDirect3DPixelShader9_Release(ps);
    if (!Hm[hi].t || !vs || !ps || !(sv = shellVS(d, vs, &R, &sc)) || !(sp = shellPS(d, ps, hay ? 1 : 2)) || !(ripe(sv) & ripe(sp))) return Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
#ifdef EARLY
    return Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
#endif
#ifdef NOVS
    sv = vs;
#endif
#ifdef NOPS
    sp = ps;
#endif
    int hat = hay ? 0 : hatOver(d, b + mi, nv);
#ifdef HATDBG
    { static int fr; if (frameNo - fr > HATDBG) { fr = frameNo; Log("шляпы: голова %x %s, деталей наверху %d", Hm[hi].key, hat ? "накрыта" : "открыта", nht[htc ^ 1]); } }
#endif
    if (hat && !(Hm[hi].cut & 1)) return Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
    busy = 1; float old[8], ov[4], c[8] = { -1, 0, 6, (Hm[hi].key == 0x608397b8 ? -.24f : -.34f)*fade, 1, 0, 0, 0 }, th = (hay ? HAYTH : Hm[hi].cut & 1 ? CTH : HTH)*fade*(hat ? .2f : 1.f);   /* здесь hat только у отдельных причёсок */ IDirect3DBaseTexture9 *ot = 0; DWORD sv_[7]; static const D3DSAMPLERSTATETYPE S[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE, D3DSAMP_MIPMAPLODBIAS }; static const DWORD U[] = { 1, 1, 2, 2, 2, 0, 0xBF400000 };
    IDirect3DDevice9_GetPixelShaderConstantF(d, 220, old, 2); IDirect3DDevice9_GetVertexShaderConstantF(d, R, ov, 1); IDirect3DDevice9_GetTexture(d, 13, &ot); IDirect3DDevice9_SetTexture(d, 13, (void *)Hm[hi].t); for (int i = 0; i < 7; i++) { IDirect3DDevice9_GetSamplerState(d, 13, S[i], &sv_[i]); IDirect3DDevice9_SetSamplerState(d, 13, S[i], U[i]); }
    if (hay) { float bs = (D - 12)*.09375f; if (bs < -.75f) bs = -.75f; if (bs > 0) bs = 0; IDirect3DDevice9_SetSamplerState(d, 13, D3DSAMP_MIPMAPLODBIAS, *(DWORD *)&bs); }      /* вблизи резче, с 12 м без поправки: иначе рябит */
#ifdef LAB
    if (hay && LB(16)) for (int i = 0; i < 2; i++) IDirect3DDevice9_SetSamplerState(d, i, D3DSAMP_MIPMAPLODBIAS, *(DWORD *)&lb[16]);
    if (hay && LB(3)) IDirect3DDevice9_SetSamplerState(d, 13, D3DSAMP_MIPMAPLODBIAS, *(DWORD *)&lb[3]);
#endif

    IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 2); IDirect3DDevice9_SetPixelShader(d, sp); HRESULT r = hay ? 0 : base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
    IDirect3DDevice9_GetRenderState(d, D3DRS_ZFUNC, &zf); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, D3DCMP_LESSEQUAL); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, 1); IDirect3DDevice9_SetVertexShader(d, sv);
    /* глубина прядей почти как у самой кожи: иначе капюшон и шляпа, лежащие на голове вплотную, оказываются проткнуты. z/w = A + B/w, поэтому сдвиг на метр вдаль = -B/w^2 */
    float m[8], db, L2, B, w2; DWORD ob, nb; IDirect3DDevice9_GetVertexShaderConstantF(d, 2, m, 2); L2 = m[4]*m[4] + m[5]*m[5] + m[6]*m[6]; B = L2 > 0 ? m[3] - (m[0]*m[4] + m[1]*m[5] + m[2]*m[6])/L2*m[7] : 0; w2 = D > .3f ? D*D : .09f; IDirect3DDevice9_GetRenderState(d, D3DRS_DEPTHBIAS, &ob);
    Stk *t = hay && !LB(1) && sc == 10 && D < sf_ ? sticks(d, Hm[hi].key, b, mi, nv, s, n) : 0; float sq_ = t && t->want > 0 && t->cnt == t->want ? (sf_ - D)*(1.5f/sf_) : 0; if (sq_ > 1) sq_ = 1;      /* стог целиком закрывают соломинки, слои нужны только россыпи: на стогу вплотную они стоили 2 мс */
    float gk = 0; void *gt = hay && !LB(1) && sc != 10 ? gstGet(d, Hm[hi].key, b, mi, nv, s, n, &gk) : 0;
    int N = hay ? sc == 10 || gt ? 0 : HAYN : D < 4 ? SHELLS : D < 8 ? 9 : 6; float Nf = N;
#ifndef OLDN
    if (!hay) { float q = (D - 3)*(1/6.f); Nf = q <= 0 ? SHELLS : q >= 1 ? 6 : SHELLS + (6 - SHELLS)*q; N = (int)(Nf + .999f); }      /* слои волос убывают плавно: верхний на месте, нижний уходит в кожу; скачки на 4 и 8 м были видны */
#endif
    for (int j = 1; j <= N && !r; j++) { int i = hay ? N + 1 - j : j;      /* солома занимает пол-экрана: сверху вниз видеокарта отбрасывает закрытое */
        float h = hay ? (float)i/N : 1 - (N - i)/Nf, q[4] = { th*h/(sc*127.f), -th*h/sc, hay ? th*h : 0, 0 }; c[0] = .10f + .84f*h; c[3] = hay ? -.17f + .23f*h : Hm[hi].key == 0x608397b8 ? -.22f + .46f*h : -.31f + .55f*h; if (fade < 1) c[3] *= fade; db = !hay && th*h > LEAD ? -B*(th*h - LEAD)/w2 : 0; memcpy(&nb, &db, 4); IDirect3DDevice9_SetRenderState(d, D3DRS_DEPTHBIAS, nb); IDirect3DDevice9_SetVertexShaderConstantF(d, R, q, 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 1); r = base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n); }
    if (hay) { static int fr; if (D < 25 && frameNo - fr > 90) { fr = frameNo; Log("сено рядом: %d см, слоёв %d, треугольников %d, %s", (int)(D*100), N, n, sc == 10 ? "стог" : "россыпь"); } }
    if (hay) { c[0] = -1; c[3] = sc == 10 ? -STBAS*sq_ : gt ? -LV(25, .10f)*gk : -.24f*fade; IDirect3DDevice9_SetVertexShader(d, vs); IDirect3DDevice9_SetVertexShaderConstantF(d, R, ov, 1); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 1); r = base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
        if (!r && gt && gk > 0) { c[3] = LV(26, -.03f); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, c, 1); r = gstPut(d, gt, gk, b, mi, nv); }
        if (!r && sq_ > 0) { IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st; DWORD cu; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); IDirect3DDevice9_GetIndices(d, &ib); IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &cu);
            IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE); IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, 32); IDirect3DDevice9_SetIndices(d, stix); stDraw(d, t, sq_, c);
            IDirect3DDevice9_SetStreamSource(d, 0, vb, of, st); IDirect3DDevice9_SetIndices(d, ib); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, cu); if (vb) IDirect3DVertexBuffer9_Release(vb); if (ib) IDirect3DIndexBuffer9_Release(ib); } }
    IDirect3DDevice9_SetRenderState(d, D3DRS_DEPTHBIAS, ob); IDirect3DDevice9_SetRenderState(d, D3DRS_ZFUNC, zf); IDirect3DDevice9_SetRenderState(d, D3DRS_ZWRITEENABLE, zw); IDirect3DDevice9_SetVertexShader(d, vs); IDirect3DDevice9_SetPixelShader(d, ps); IDirect3DDevice9_SetPixelShaderConstantF(d, 220, old, 2); IDirect3DDevice9_SetVertexShaderConstantF(d, R, ov, 1);
    IDirect3DDevice9_SetTexture(d, 13, ot); if (ot) IDirect3DBaseTexture9_Release(ot); for (int i = 0; i < 7; i++) IDirect3DDevice9_SetSamplerState(d, 13, S[i], sv_[i]); busy = 0; return r;
}
/* ---- мигание листвы: игра рисует предмет внутри запроса видимости и по нулю точек перестаёт его рисовать, пока не увидит его коробку. У сквозной листвы
   ноль выпадает случайно, и дерево моргает. Если предмет был виден меньше HOLDV кадров назад, вместо нуля отдаём прошлый ответ. ---- */
#ifndef HOLDV
#define HOLDV 0     /* проверено на видео 26.12: пропадают только растения за стенами, на экране это не видно; оставлено для опытов */
#endif
typedef HRESULT (WINAPI *QGD)(IDirect3DQuery9 *, void *, DWORD, DWORD); typedef HRESULT (WINAPI *QIS)(IDirect3DQuery9 *, DWORD); static QGD qgd; static QIS qis; static void *qOn; static DWORD qk; static int qnd;
static struct { void *q; DWORD k; } Qm[4096]; static struct { DWORD k; int fr; DWORD cnt; } Vo[8192];
static int qSlot(void *q) { UINT h = ((DWORD)q >> 4)*2654435761u >> 20; for (int i = 0; i < 16; i++, h = (h + 1) & 4095) if (Qm[h].q == q || !Qm[h].q) { Qm[h].q = q; return h; } return -1; }
static void qSeen(Dev *d, UINT n, UINT nv) {   /* предмет = место + сетка; коробка (12 треугольников, 8 вершин) не в счёт */
    if (!qOn) return; qnd++; if (n == 12 && nv == 8) { qk = 0; return; } float W[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); DWORD h = n*31 + nv; for (int i = 0; i < 12; i++) h = (h ^ *(DWORD *)&W[i])*16777619u; qk = h | 1; }
static HRESULT WINAPI QIssue(IDirect3DQuery9 *q, DWORD f) { if (IDirect3DQuery9_GetType(q) == D3DQUERYTYPE_OCCLUSION) { if (f & D3DISSUE_BEGIN) { qOn = q; qk = 0; qnd = 0; } else { int i = qSlot(q); if (i >= 0) Qm[i].k = qOn == q && qnd == 1 ? qk : 0; qOn = 0; } } return qis(q, f); }
static HRESULT WINAPI QGetData(IDirect3DQuery9 *q, void *o, DWORD z, DWORD f) { HRESULT r = qgd(q, o, z, f); if (r || !o || z != 4 || IDirect3DQuery9_GetType(q) != D3DQUERYTYPE_OCCLUSION) return r; int i = qSlot(q); if (i < 0 || !Qm[i].k) return r; DWORD k = Qm[i].k, *v = o; UINT h = (k ^ k >> 15) & 8191; int w = -1;
    for (int j = 0; j < 8; j++) { int e = (h + j) & 8191; if (Vo[e].k == k) { w = e; break; } if (w < 0 || Vo[e].fr < Vo[w].fr) w = e; } if (*v) { Vo[w].k = k; Vo[w].fr = frameNo; Vo[w].cnt = *v; } else if (Vo[w].k == k && frameNo - Vo[w].fr < HOLDV) { *v = Vo[w].cnt; qSaved++; } return r; }
static void slotIn(void **sl, void **b, void *n, const char *ev) { char e[16]; DWORD o; if (GetEnvironmentVariableA(ev, e, 16) == 8) { DWORD v = 0; for (int i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); *b = (void *)v; } else { *b = *sl; for (int i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)*b >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA(ev, e); } VirtualProtect(sl, 4, PAGE_EXECUTE_READWRITE, &o); *sl = n; VirtualProtect(sl, 4, o, &o); }
static void queries(Dev *d) { IDirect3DQuery9 *q = 0; if (IDirect3DDevice9_CreateQuery(d, D3DQUERYTYPE_OCCLUSION, &q) || !q) return; slotIn((void **)&q->lpVtbl->Issue, (void **)&qis, QIssue, "GFX_QI"); slotIn((void **)&q->lpVtbl->GetData, (void **)&qgd, QGetData, "GFX_QG"); IDirect3DQuery9_Release(q); }
#ifdef VEGDBG   /* листва: какие предметы пропадают и появляются, где слетает HD */
#include "leaf_keys.h"
typedef struct { DWORD id; int seen, tog, fr0; short p[3], n; void *ps; } Vg; static Vg Vt[4096]; static struct { void *vs, *ps; } Vs_[64]; static int nvs_, vgF = -1, vgN, vgNo, vgA; static struct { void *t; int fr; } Vno[32];
static struct { short p[3]; int fr, left; } Wt; typedef HRESULT (WINAPI *GDF)(IDirect3DQuery9 *, void *, DWORD, DWORD); static GDF gd0; typedef struct { DWORD k; int cnt, fr, max, mfr; } Ob; static Ob Ob_[4096]; static DWORD qKey, qLen; static struct { void *q; DWORD k; } Qk[2048]; static Ob *obj(DWORD k, int mk) { for (int i = 0; i < 16; i++) { Ob *o = &Ob_[(k + i) & 4095]; if (o->k == k) return o; } if (!mk) return 0; Ob *w = &Ob_[k & 4095]; for (int i = 0; i < 16; i++) { Ob *o = &Ob_[(k + i) & 4095]; if (o->fr < w->fr) w = o; } memset(w, 0, sizeof *w); w->k = k; return w; }
static DWORD obKey(Dev *d, UINT n, UINT nv) { float W[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); DWORD h = n*31 + nv; for (int i = 0; i < 12; i++) h = (h ^ *(DWORD *)&W[i])*16777619u; return h | 1; }
static int blinkBig, blinkSmall; typedef struct { void *q; int last, tog, pf; } Qr; static Qr Qt[1024]; static int qCall, qWait, qZero, qPos, qTog;
static HRESULT WINAPI GetDataH(IDirect3DQuery9 *q, void *o, DWORD z, DWORD f) { HRESULT r = gd0(q, o, z, f); if (IDirect3DQuery9_GetType(q) != D3DQUERYTYPE_OCCLUSION) return r; qCall++; if (r == S_FALSE) qWait++; else if (!r && o && z == 4) { int v = *(DWORD *)o != 0; { for (int i = 0; i < 8; i++) { UINT h = (((DWORD)q >> 4)*2654435761u >> 21) + i & 2047; if (Qk[h].q == q) { if (Qk[h].k) { Ob *b = obj(Qk[h].k, 1); b->cnt = *(DWORD *)o; b->fr = frameNo; if (b->cnt > b->max || frameNo - b->mfr > 30) { b->max = b->cnt; b->mfr = frameNo; } } break; } } } if (v) qPos++; else qZero++; Qr *e = &Qt[((DWORD)q >> 4)*2654435761u >> 22]; if (e->q != q) { e->q = q; e->tog = 0; } else if (e->last != v) { if (frameNo - e->pf < 12) qTog++; e->pf = frameNo; } e->last = v; } return r; }
static HRESULT (WINAPI *is0)(IDirect3DQuery9 *, DWORD); static void *curQ; static int qLog, qDraws; static HRESULT WINAPI IssueH(IDirect3DQuery9 *q, DWORD f) { if (IDirect3DQuery9_GetType(q) == D3DQUERYTYPE_OCCLUSION) { if (f & 2) { curQ = q; qDraws = 0; qKey = 0; } else { for (int i = 0; i < 8; i++) { UINT h = (((DWORD)q >> 4)*2654435761u >> 21) + i & 2047; if (Qk[h].q == q || !Qk[h].q || i == 7) { Qk[h].q = q; Qk[h].k = qDraws == 1 ? qKey : 0; break; } } static int k[4]; k[qDraws > 2 ? 3 : qDraws]++; static int f0; if (frameNo - f0 > 300) { f0 = frameNo; Log("в запросе рисований: 0 — %d, 1 — %d, 2 — %d, больше — %d", k[0], k[1], k[2], k[3]); } curQ = 0; } } return is0(q, f); }
static void qDraw(Dev *d, const char *w, UINT n, UINT nv) { if (!curQ) return; qDraws++; if (n != 12 || nv != 8) qKey = obKey(d, n, nv); static int sk; if (++sk % 97 || qLog >= 14) return; qLog++; float c[80]; IDirect3DVertexShader9 *vs = 0; IDirect3DDevice9_GetVertexShader(d, &vs); if (vs) IDirect3DVertexShader9_Release(vs); IDirect3DDevice9_GetVertexShaderConstantF(d, 0, c, 20); DWORD cw = 0, z = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &cw); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &z); D3DVIEWPORT9 v; IDirect3DDevice9_GetViewport(d, &v); Log("запрос %x: %s треуг. %d вершин %d шейдер %x цвет %x глубина %d область %dx%d", curQ, w, n, nv, vs, cw, z, v.Width, v.Height); for (int i = 0; i < 20; i += 4) Log("   c%d: %d %d %d %d | %d %d %d %d | %d %d %d %d | %d %d %d %d (x100)", i, (int)(c[4*i]*100), (int)(c[4*i+1]*100), (int)(c[4*i+2]*100), (int)(c[4*i+3]*100), (int)(c[4*i+4]*100), (int)(c[4*i+5]*100), (int)(c[4*i+6]*100), (int)(c[4*i+7]*100), (int)(c[4*i+8]*100), (int)(c[4*i+9]*100), (int)(c[4*i+10]*100), (int)(c[4*i+11]*100), (int)(c[4*i+12]*100), (int)(c[4*i+13]*100), (int)(c[4*i+14]*100), (int)(c[4*i+15]*100)); }
static void qHook(Dev *d) { static int done; if (done) return; done = 1; IDirect3DQuery9 *q = 0; HRESULT h = IDirect3DDevice9_CreateQuery(d, D3DQUERYTYPE_OCCLUSION, &q); if (h || !q) { Log("запросы видимости: %x", h); return; } void **sl = (void **)&q->lpVtbl->GetData; DWORD o; gd0 = (GDF)*sl; VirtualProtect(sl, 4, PAGE_EXECUTE_READWRITE, &o); *sl = GetDataH; VirtualProtect(sl, 4, o, &o); sl = (void **)&q->lpVtbl->Issue; is0 = (void *)*sl; VirtualProtect(sl, 4, PAGE_EXECUTE_READWRITE, &o); *sl = IssueH; VirtualProtect(sl, 4, o, &o); IDirect3DQuery9_Release(q); }
/* дерево = место; подпись = что нарисовано на нём за кадр в основном проходе (4 выборки). Считаем смены подписи и пропажи, пока место в середине экрана. */
static int trV, trU; static struct { short p[3]; int fr, chg, cnt, cn; DWORD sig, now, prev; float x, y, w; } Tr[1024]; static int trN, trSwap, trFlap, trGone, trBack, trF = -1;
static void treeEnd(void) { for (int i = 0; i < 1024; i++) if (Tr[i].fr) { int in = Tr[i].w > 1 && ab(Tr[i].x) < .7f && ab(Tr[i].y) < .7f; if (Tr[i].fr == trF) trN++; else if (trF - Tr[i].fr > 240) { Tr[i].fr = 0; continue; } DWORD q = Tr[i].fr == trF ? Tr[i].now : 0;
        if (q != Tr[i].sig) { if (in) Log("СМЕНА t=%d x=%d y=%d w=%d было %x стало %x точек %d", GetTickCount(), (int)(Tr[i].x*1000), (int)(Tr[i].y*1000), (int)Tr[i].w, Tr[i].sig, q, Tr[i].cnt); if (in) { int g = trF - Tr[i].chg; if (!q) { trGone++; if (Tr[i].cnt > 300) { trV++; static int lv; if (lv++ < 80) Log("ДЕРЕВО видимое пропало: место %d %d %d, точек %d, было на экране %d кадров, удаление %d м, кадр %d", Tr[i].p[0], Tr[i].p[1], Tr[i].p[2], Tr[i].cnt, g, (int)Tr[i].w, trF); } else if (Tr[i].cnt < 0) trU++; } else if (Tr[i].sig) trSwap++; if (q == Tr[i].prev && g < 60) { trFlap++; if (!Tr[i].sig) trBack++; static int lg; if (lg++ < 60) Log("ДЕРЕВО туда-обратно: место %d %d %d, было %x стало %x, через %d кадров, удаление %d м, кадр %d", Tr[i].p[0], Tr[i].p[1], Tr[i].p[2], Tr[i].sig, q, g, (int)Tr[i].w, trF); } } Tr[i].prev = Tr[i].sig; Tr[i].sig = q; Tr[i].chg = trF; } Tr[i].now = 0; if (Tr[i].fr == trF) Tr[i].cnt = Tr[i].cn; Tr[i].cn = -1; }
    static int f0; if (trF - f0 >= 300) { Log("деревья за 300 кадров: в кадре %d, смен сетки %d, пропаж %d, туда-обратно %d, из них пропало и вернулось %d; видимых пропаж %d, без данных %d", trN/300, trSwap, trGone, trFlap, trBack, trV, trU); f0 = trF; trV = trU = trN = trSwap = trGone = trFlap = trBack = 0; } }
static void treeNote(Dev *d, UINT n, UINT nv) { if (trF != frameNo) { if (trF >= 0) treeEnd(); trF = frameNo; }
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; IDirect3DPixelShader9_Release(ps); DWORD m = samples(ps); int leaf = 0; for (int s = 0; s < 2; s++) if (m >> s & 1) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, s, &x); if (x) { DWORD y = HdKey(x); IDirect3DBaseTexture9_Release(x); for (UINT i = 0; y && i < sizeof LEAF/4 && !leaf; i++) leaf = LEAF[i] == y; } } if (!leaf) return;
    IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); } if (e.MultiSampleType != 4) return; DWORD cw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &cw); if (!cw) return;
    float W[12], V[16]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); IDirect3DDevice9_GetVertexShaderConstantF(d, 0, V, 4); short p[3] = { (short)(W[3]*4), (short)(W[7]*4), (short)(W[11]*4) }; UINT h = (p[0]*73856093u ^ p[1]*19349663u ^ p[2]*83492791u) & 1023; int j = -1; for (int i = 0; i < 16; i++) { UINT q = (h + i) & 1023; if (Tr[q].fr && Tr[q].p[0] == p[0] && Tr[q].p[1] == p[1] && Tr[q].p[2] == p[2]) { j = q; break; } if (j < 0 && !Tr[q].fr) j = q; } if (j < 0) return;
    if (!Tr[j].fr) { for (int i = 0; i < 3; i++) Tr[j].p[i] = p[i]; Tr[j].sig = Tr[j].prev = Tr[j].now = 0; Tr[j].chg = frameNo - 999; } Tr[j].fr = frameNo; Tr[j].now += n*2654435761u | 1; { Ob *b = obj(obKey(d, n, nv), 0); if (b && frameNo - b->fr < 10) Tr[j].cn = max(Tr[j].cn, 0) + b->cnt; } Tr[j].w = V[15]; Tr[j].x = V[3]/(V[15] ? V[15] : 1); Tr[j].y = V[7]/(V[15] ? V[15] : 1); }
static void vegNote(Dev *d, UINT nv, UINT n) {
    qHook(d); { static int f0; if (frameNo - f0 >= 300) { f0 = frameNo; Log("запросы видимости за 300 кадров: спрошено %d, не готово %d, видно %d, не видно %d, быстрых смен %d", qCall, qWait, qPos, qZero, qTog); qCall = qWait = qPos = qZero = qTog = 0; } }
    if (vgF != frameNo) { static DWORD ar; if (frameNo % 60 == 0) Log("листва: предметов %d, без HD %d, площадь %d", vgN, vgNo, vgA); (void)ar; vgF = frameNo; vgN = vgNo = vgA = 0; }
    D3DVIEWPORT9 vp; IDirect3DDevice9_GetViewport(d, &vp); if (vp.Width != 2560) return; IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 0, &x); if (!x) return; DWORD y = HdKey(x); IDirect3DVertexShader9 *vs = 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetVertexShader(d, &vs); IDirect3DDevice9_GetPixelShader(d, &ps); if (vs) IDirect3DVertexShader9_Release(vs); if (ps) IDirect3DPixelShader9_Release(ps); int leaf = 0, kn = 0; if (!ps || !(samples(ps) & 1)) goto out;
    for (UINT i = 0; y && i < sizeof LEAF/4 && !leaf; i++) leaf = LEAF[i] == y; for (int i = 0; i < nvs_; i++) kn |= Vs_[i].vs == vs && Vs_[i].ps == ps; if (leaf && !kn && nvs_ < 64) { Vs_[nvs_].vs = vs; Vs_[nvs_++].ps = ps; }
    if (!leaf) { if (kn && !y) { vgNo++; for (int i = 0; i < 32; i++) if (Vno[i].t == x) goto out; { static int q; D3DSURFACE_DESC e = {0}; if (IDirect3DBaseTexture9_GetType(x) == D3DRTYPE_TEXTURE) IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)x, 0, &e); Vno[q & 31].t = x; q++; Log("листва без HD: кадр %d, картинка %x %dx%d формат %x, треугольников %d", frameNo, x, e.Width, e.Height, e.Format, n); } } goto out; }
    { DWORD R[7]; static const DWORD Q[7] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, D3DRS_ALPHABLENDENABLE, D3DRS_ZFUNC, D3DRS_COLORWRITEENABLE, D3DRS_MULTISAMPLEANTIALIAS }; DWORD h7 = 0; for (int i = 0; i < 7; i++) { IDirect3DDevice9_GetRenderState(d, Q[i], &R[i]); h7 = h7*31 + R[i]; } static DWORD sn[24]; static int ns; int f = 0; for (int i = 0; i < ns; i++) f |= sn[i] == h7; if (!f && ns < 24) { sn[ns++] = h7; IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); } Log("состояние листвы: ключ %x, альфа-тест %d порог %d вид %d, смешивание %d, глубина %d, цвет %x, сглаживание %d, цель формат %d выборок %d", y, R[0], R[1], R[2], R[3], R[4], R[5], R[6], e.Format, e.MultiSampleType); } }
    vgN++; { Ob *b = obj(obKey(d, n, nv), 0); if (b && frameNo - b->fr < 10) vgA += b->cnt; } float W[12]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); short p[3] = { (short)(W[3]*10), (short)(W[7]*10), (short)(W[11]*10) }; if (Wt.left > 0 && p[0] == Wt.p[0] && p[1] == Wt.p[1] && p[2] == Wt.p[2]) { if (Wt.fr != frameNo) { Wt.fr = frameNo; Wt.left--; } float c[8]; IDirect3DDevice9_GetPixelShaderConstantF(d, 0, c, 2); D3DVIEWPORT9 v2; IDirect3DDevice9_GetViewport(d, &v2); DWORD cw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &cw); Log("  след: кадр %d, треуг. %d, пс %x, цвет %x, глубина %d..%d", frameNo, n, ps, cw, (int)(v2.MinZ*1000), (int)(v2.MaxZ*1000)); } DWORD h = (DWORD)(p[0]*73856093 ^ p[1]*19349663 ^ p[2]*83492791 ^ n*2654435761u ^ nv*40503u ^ (DWORD)ps*31); if (!h) h = 1; Vg *g = 0;
    for (int i = 0; i < 8; i++) { Vg *q = &Vt[(h + i) & 4095]; if (q->id == h) { g = q; break; } if (!g || q->seen < g->seen) g = q; } if (g->id != h) { g->id = h; g->tog = 0; g->seen = g->fr0 = frameNo; for (int i = 0; i < 3; i++) g->p[i] = p[i]; g->n = n; g->ps = ps; goto out; }
    { int gap = frameNo - g->seen; if (gap > 1 && gap < 90) { if (!g->tog || frameNo - g->fr0 > 240) { g->tog = 0; g->fr0 = frameNo; } g->tog++; static int lg, lf; if (frameNo - lf > 600) { lf = frameNo; lg = 0; } { Ob *b = obj(obKey(d, n, nv), 0); int c = b && frameNo - b->mfr < 60 ? b->max : -1; if (c > 400) blinkBig++; else blinkSmall++; static int lb, fb; if (frameNo - fb > 300) { fb = frameNo; Log("пропадания листвы: видимой %d, спрятанной %d", blinkBig, blinkSmall); lb = 0; blinkBig = blinkSmall = 0; } if (c > 400 && lb < 12) { lb++; Log("ВИДИМАЯ пропала: %x треуг. %d в %d %d %d, точек %d, пауза %d, кадр %d", y, n, p[0], p[1], p[2], c, gap, frameNo); } } if (g->tog >= 4 && Wt.left <= 0 && frameNo - Wt.fr > 900) { for (int i = 0; i < 3; i++) Wt.p[i] = p[i]; Wt.left = 40; } if (g->tog >= 2 && lg < 40) { lg++; Log("листва мигает: %x в %d %d %d дм, треуг. %d, пс %x, раз %d, пауза %d кадров, кадр %d", y, p[0], p[1], p[2], n, ps, g->tog, gap, frameNo); } } g->seen = frameNo; }
out: IDirect3DBaseTexture9_Release(x); }
#endif
/* ---- кусты и кроны. Куст в игре — 5 больших плоскостей; ближе BUFAR м на их месте рисуются веточки: точка берётся там, где на плоскости есть листва, ветка идёт от корня куста наружу и отклоняется от плоскости.
   Зерно случайности — от самих вершин, поэтому у ближней и дальней сетки одного куста ветки совпадают и подмены не видно. Крона SpeedTree: каждая карточка заменяется несколькими вдвое меньшими. ---- */
#ifndef BUD
#define BUD 14.f      /* веток на м2 плоскости */
#endif
#ifndef BUL
#define BUL .60f      /* длина ветки, м. При .70 ближние листья, видные ребром, вытягивались в полосы (Codex 27.12) */
#endif
#ifndef BUFAR
#define BUFAR 75.f
#endif
#ifndef NOCROWN
#define NOCROWN 0
#endif
#ifndef TRK
#define TRK 6         /* карточек вместо одной */
#endif
#ifndef TRS
#define TRS .52f      /* их размер от исходной */
#endif
#define KBUSH 0x35783006
#ifdef FTEST   /* проверить новую картинку FakeTree без перезапуска игры */
#define FTEST_ || z == 0x8d5faeec
#else
#define FTEST_
#endif
#define KTREE 0xdf55fd95
#define BUMAX 1400    /* веток в сетке */
typedef struct { void *vb; UINT at, s, n; DWORD sum; int chk, cnt, no; IDirect3DVertexBuffer9 *v; IDirect3DIndexBuffer9 *ib; BYTE *ao; } Bsh;      /* ib, no: треугольники исходной сетки, которые ветками не заменяются */ static Bsh Bs[64];
typedef struct { void *v1; UINT at; Bsh *b; DWORD sum; int chk; IDirect3DVertexBuffer9 *w; } Bin; static Bin Bi[256]; static IDirect3DIndexBuffer9 *buix, *trix;
typedef struct { void *dc; int p, n, t, u, l, c; } Bdc; static Bdc Bd[16];
static Bdc *bushDecl(Dev *d) { static int nc; IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return 0; for (int i = 0; i < 16; i++) if (Bd[i].dc == dc) { IDirect3DVertexDeclaration9_Release(dc); return &Bd[i]; }
    D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; HRESULT hr = IDirect3DVertexDeclaration9_GetDeclaration(dc, e, &ne); IDirect3DVertexDeclaration9_Release(dc); if (hr) return 0; Bdc *q = &Bd[nc++ & 15]; UNKEEP(q->dc); KEEP(dc); q->dc = dc; q->p = q->n = q->t = q->u = q->l = q->c = -1;
    for (UINT i = 0; i < ne && e[i].Stream != 0xFF; i++) { if (e[i].Stream == 0 && e[i].Usage == 0 && e[i].Type == 7) q->p = e[i].Offset; if (e[i].Stream == 0 && e[i].Usage == 3 && e[i].Type == 5) q->n = e[i].Offset; if (e[i].Stream == 0 && e[i].Usage == 6) q->t = e[i].Offset; if (e[i].Stream == 0 && e[i].Usage == 10 && !e[i].UsageIndex) q->c = e[i].Offset; if (e[i].Stream == 0 && e[i].Usage == 5 && !e[i].UsageIndex && e[i].Type == 9) q->u = e[i].Offset; if (e[i].Stream == 1 && e[i].Usage == 5 && e[i].UsageIndex == 4 && !e[i].Offset) q->l = 0; } return q; }
static BYTE enc(float x) { int i = (int)(x*127 + 127.5f); return i < 0 ? 0 : i > 254 ? 254 : i; }
static DWORD vhash(const short *a) { DWORD h = 0; for (int i = 0; i < 3; i++) h = h*1000003u + (WORD)a[i]; return h*2654435761u; }
static int buIx(Dev *d) { WORD *x; if (IDirect3DDevice9_CreateIndexBuffer(d, BUMAX*48, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buix, 0) || IDirect3DIndexBuffer9_Lock(buix, 0, 0, (void **)&x, 0)) { buix = 0; return 0; } static const BYTE Q[6] = { 0, 1, 3, 3, 1, 4 }; for (int j = 0; j < BUMAX; j++) for (int i = 0; i < 24; i++) *x++ = (WORD)(9*j + Q[i%6] + (i/6 & 1) + (i/12)*3); IDirect3DIndexBuffer9_Unlock(buix); return 1; }
static Bsh *bushOf(Dev *d, Bdc *q, INT b, UINT mi, UINT nv, UINT s, UINT n) {   /* 0 — рисовать как было */
    static int fr = -1; IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st; if (nv > 4000 || n > 1200) return 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return 0; IDirect3DVertexBuffer9_Release(vb); if (st != 20 && st != 24) return 0; UINT at = of + (b + mi)*st;
    Bsh *t = 0, *f = Bs; for (int i = 0; i < 64; i++) { if (Bs[i].vb == vb && Bs[i].at == at && Bs[i].s == s && Bs[i].n == n) t = &Bs[i]; if (Bs[i].chk < f->chk) f = &Bs[i]; } if (t && frameNo - t->chk <= 90) return t; if (fr == frameNo) return t; Alp *al = alphaOf(KBUSH); if (!al) return t; fr = frameNo;
    BYTE *a, *w; WORD *x; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return 0; IDirect3DIndexBuffer9_Release(ib); if (IDirect3DVertexBuffer9_Lock(vb, at, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; DWORD h = sumOf(a, nv, st); if (t && t->sum == h) { IDirect3DVertexBuffer9_Unlock(vb); t->chk = frameNo; return t; }
    if (!buix && !buIx(d)) { IDirect3DVertexBuffer9_Unlock(vb); return 0; }
    if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); return 0; } if (!t) { t = f; for (int i = 0; i < 256; i++) if (Bi[i].b == t) Bi[i].v1 = 0; } if (t->v) { IDirect3DVertexBuffer9_Release(t->v); t->v = 0; } if (t->ao) { HeapFree(GetProcessHeap(), 0, t->ao); t->ao = 0; } t->vb = 0; t->cnt = 0; t->chk = frameNo; for (int i = 0; i < 256; i++) if (Bi[i].b == t) Bi[i].sum = 0;
    static struct { UINT t; float o, u, y; DWORD r; } S[BUMAX]; int m = 0; DWORD keep = rs; int other = 0; static WORD ot[3600];
    #define BP(j, c) (((short *)(a + (j)*st + q->p))[c]*ab(((short *)(a + (j)*st + q->p))[3])*3.81481e-06f)
    #define BU(j, c) (((short *)(a + (j)*st + q->u))[c]*(16/32767.f))
    for (UINT j = 0; j < n; j++) { UINT v[3] = { x[3*j] - mi, x[3*j+1] - mi, x[3*j+2] - mi }; if (v[0] >= nv || v[1] >= nv || v[2] >= nv) { m = 0; other = 0; break; } float mu = 0; for (int i = 0; i < 3; i++) if (BU(v[i], 0) > mu) mu = BU(v[i], 0); if (mu > .69f) { for (int i = 0; i < 3; i++) ot[3*other + i] = x[3*j + i]; other++; continue; }      /* справа на текстуре травинки и цветы — они остаются как есть */
        float e[3], g[3], c[3]; for (int i = 0; i < 3; i++) { e[i] = BP(v[1], i) - BP(v[0], i); g[i] = BP(v[2], i) - BP(v[0], i); } crs(c, e, g); float ar = .5f*sq(c[0]*c[0] + c[1]*c[1] + c[2]*c[2]); rs = (vhash((short *)(a + v[0]*st + q->p)) ^ vhash((short *)(a + v[1]*st + q->p)) ^ vhash((short *)(a + v[2]*st + q->p))) | 1; for (int i = 0; i < 4; i++) rnd();
        int k = (int)(ar*BUD + rnd()); for (int i = 0; i < k && m < BUMAX; i++) for (int z = 0; z < 6; z++) { float u = rnd(), y = rnd(); if (u + y > 1) { u = 1 - u; y = 1 - y; } float o = 1 - u - y; if (alAt(al, o*BU(v[0], 0) + u*BU(v[1], 0) + y*BU(v[2], 0), o*BU(v[0], 1) + u*BU(v[1], 1) + y*BU(v[2], 1)) < .5f) continue; S[m].t = j; S[m].o = o; S[m].u = u; S[m].y = y; S[m++].r = rs; break; } }
    if (t->ib) { IDirect3DIndexBuffer9_Release(t->ib); t->ib = 0; } t->no = 0; if (m && other) { WORD *y; if (!IDirect3DDevice9_CreateIndexBuffer(d, other*6, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &t->ib, 0) && !IDirect3DIndexBuffer9_Lock(t->ib, 0, 0, (void **)&y, 0)) { memcpy(y, ot, other*6); IDirect3DIndexBuffer9_Unlock(t->ib); t->no = other; } }
    t->ao = m ? HeapAlloc(GetProcessHeap(), 0, m*9*4) : 0; if (m && t->ao && !IDirect3DDevice9_CreateVertexBuffer(d, m*9*st, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->v, 0) && !IDirect3DVertexBuffer9_Lock(t->v, 0, 0, (void **)&w, 0)) {
        float zl = 1e9f, zh = -1e9f; for (UINT j = 0; j < nv; j++) { float z = BP(j, 2); if (z < zl) zl = z; if (z > zh) zh = z; }
        for (int j = 0; j < m; j++) { UINT v[3]; for (int i = 0; i < 3; i++) v[i] = x[3*S[j].t + i] - mi; rs = S[j].r; float o = S[j].o, u = S[j].u, y = S[j].y, P[3], e[3], g[3], N[3], U = o*BU(v[0], 0) + u*BU(v[1], 0) + y*BU(v[2], 0), V_ = o*BU(v[0], 1) + u*BU(v[1], 1) + y*BU(v[2], 1); for (int i = 0; i < 3; i++) { P[i] = o*BP(v[0], i) + u*BP(v[1], i) + y*BP(v[2], i); e[i] = BP(v[1], i) - BP(v[0], i); g[i] = BP(v[2], i) - BP(v[0], i); } crs(N, e, g); nrm3(N);
            float u1 = BU(v[1], 0) - BU(v[0], 0), w1 = BU(v[1], 1) - BU(v[0], 1), u2 = BU(v[2], 0) - BU(v[0], 0), w2 = BU(v[2], 1) - BU(v[0], 1), dt = u1*w2 - u2*w1, a_ = U - .33f, b_ = V_ + .12f, D_[3]; if (ab(dt) < 1e-7f) dt = 1e-7f; for (int i = 0; i < 3; i++) D_[i] = (a_*(w2*e[i] - w1*g[i]) + b_*(u1*g[i] - u2*e[i]))/dt; nrm3(D_);      /* от корня куста к этой точке */
            float ti = (rnd() - .5f)*2.3f, ro = (rnd() - .5f)*2.6f, ct = sinf_(ti + 1.5708f), si = sinf_(ti), W[3], C[3], L = BUL*(.65f + .7f*rnd()); for (int i = 0; i < 3; i++) D_[i] = D_[i]*ct + N[i]*si; D_[2] += .12f; nrm3(D_); crs(W, D_, N); if (W[0]*W[0] + W[1]*W[1] + W[2]*W[2] < .01f) { W[0] = -D_[1]; W[1] = D_[0]; W[2] = 0; } nrm3(W); crs(C, W, D_); float cr = sinf_(ro + 1.5708f), sr = sinf_(ro); for (int i = 0; i < 3; i++) { float z = W[i]*cr + C[i]*sr; C[i] = C[i]*cr - W[i]*sr; W[i] = z; }
            float hw = L*.31f, fo = .62f*hw, dr = (.10f + .30f*rnd())*L; int mir = rnd() < .5f; UINT src = o >= u && o >= y ? v[0] : u >= y ? v[1] : v[2]; float sc = ab(((short *)(a + src*st + q->p))[3])*1.5f + 1; if (sc > 32000) sc = 32000; int sg = ((short *)(a + src*st + q->p))[3] < 0 ? -1 : 1; float iq = 1/((int)sc*3.81481e-06f);
            for (int r = 0; r < 3; r++) for (int c = -1; c < 2; c++, w += st) { memcpy(w, a + src*st, st); short *p = (short *)(w + q->p); float l = L*(r*.5f - .5f), X[3], M[3]; for (int i = 0; i < 3; i++) { X[i] = P[i] + D_[i]*l + W[i]*hw*c + C[i]*(c ? 0 : fo) - (i == 2 ? dr*r*r*.25f : 0); float z = X[i]*iq; p[i] = (short)(z > 32767 ? 32767 : z < -32767 ? -32767 : z); M[i] = D_[i]*.55f + (i == 2 ? .45f : 0) + W[i]*.35f*c + C[i]*.2f; } p[3] = (short)((int)sc*sg); nrm3(M);
                BYTE *nb = w + q->n; for (int i = 0; i < 3; i++) nb[i] = enc(M[i]); if (q->t >= 0) for (int i = 0; i < 3; i++) w[q->t + i] = enc(W[i]); ((short *)(w + q->u))[0] = (short)((.328f + .318f*c*(mir ? -1 : 1))*2047.94f); ((short *)(w + q->u))[1] = (short)((.004f + .49f*r)*2047.94f);
                float hh = zh - zl > .1f ? (X[2] - zl)/(zh - zl) : 1; hh = hh < 0 ? 0 : hh > 1 ? 1 : hh; float ao = (.50f + .27f*r)*(.72f + .32f*hh); if (ao > 1.06f) ao = 1.06f; BYTE *z = t->ao + (j*9 + r*3 + c + 1)*4; *(WORD *)z = (WORD)src; z[2] = (BYTE)(ao*200); z[3] = 0; } }
        IDirect3DVertexBuffer9_Unlock(t->v); t->cnt = m; }
    rs = keep; IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); t->vb = vb; t->at = at; t->s = s; t->n = n; t->sum = h; static int lg; if (lg++ < 60) Log("куст: треугольников %d, веток %d, прочих треугольников %d", n, m, other); return t;
}
static IDirect3DVertexBuffer9 *bushLight(Dev *d, Bsh *t, INT b, UINT mi, UINT nv) {   /* запечённый свет у каждого места свой: переносим на ветки и темним середину куста */
    IDirect3DVertexBuffer9 *v1 = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 1, &v1, &of, &st); if (!v1) return 0; IDirect3DVertexBuffer9_Release(v1); if (st != 4) return 0; UINT at = of + (b + mi)*4; Bin *q = 0, *f = Bi; for (int i = 0; i < 256; i++) { if (Bi[i].v1 == v1 && Bi[i].at == at && Bi[i].b == t) { q = &Bi[i]; break; } if (Bi[i].chk < f->chk) f = &Bi[i]; }
    if (q && q->sum && frameNo - q->chk < 240) return q->w; static int fr = -1, c; if (fr != frameNo) { fr = frameNo; c = 0; } if (c++ > 3) return q && q->sum ? q->w : 0; if (!q) q = f; if (!q->sum || q->b != t || q->v1 != v1) { if (q->w) IDirect3DVertexBuffer9_Release(q->w); q->w = 0; } q->chk = frameNo; q->sum = 0;
    DWORD *a, *w; if (IDirect3DVertexBuffer9_Lock(v1, at, nv*4, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; if ((q->w || !IDirect3DDevice9_CreateVertexBuffer(d, t->cnt*36, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &q->w, 0)) && !IDirect3DVertexBuffer9_Lock(q->w, 0, 0, (void **)&w, 0)) { for (int j = 0; j < t->cnt*9; j++) { BYTE *z = t->ao + j*4; UINT s = *(WORD *)z; w[j] = mul(a[s < nv ? s : 0], z[2]*.005f); } IDirect3DVertexBuffer9_Unlock(q->w); q->v1 = v1; q->at = at; q->b = t; q->sum = 1; }
    IDirect3DVertexBuffer9_Unlock(v1); return q->sum ? q->w : 0;
}
#include "straws_g.h"
static void *gstGet(Dev *d, DWORD key, INT b, UINT mi, UINT nv, UINT s, UINT n, float *k) { Gst *t = gstOf(d, key, b, mi, nv, s, n); *k = gstLod(d, t); return t && t->b.cnt ? t : 0; }
static HRESULT gstPut(Dev *d, void *t, float k, INT b, UINT mi, UINT nv) { return gstDraw(d, t, k, b, mi, nv); }
static int inMain(Dev *d);
typedef struct { void *a, *b; UINT aa, ab, s, n; float k; DWORD sum; int chk, cnt, cyp; IDirect3DVertexBuffer9 *v, *w; } Crn; static Crn Cr[48];
#include "crownlit.h"
#define TRMAX 4000    /* карточек в кроне */
static Crn *crownOf(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {   /* крона SpeedTree: поток 0 — угол, развёртка, вектор угла, размер; поток 1 — место карточки. Ветер, свет и поворот к камере остаются за родным шейдером */
    static int fr = -1; IDirect3DVertexBuffer9 *va = 0, *vb = 0; UINT oa, sa, ob, sb; float c[4]; IDirect3DDevice9_GetStreamSource(d, 0, &va, &oa, &sa); IDirect3DDevice9_GetStreamSource(d, 1, &vb, &ob, &sb); if (va) IDirect3DVertexBuffer9_Release(va); if (vb) IDirect3DVertexBuffer9_Release(vb); if (!va || !vb || sa != 16 || sb != 12 || nv & 3 || nv < 40 || nv > 4000) return 0; (void)n;      /* в буфере вершин лежит вся крона, ступени игры отличаются только индексами: берём всегда всю */
    oa += (b + mi)*16; ob += (b + mi)*12; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 120, c, 1) || !(c[1] >= .5f && c[1] <= 200)) return 0; Crn *t = 0, *f = Cr; for (int i = 0; i < 48; i++) { if (Cr[i].a == va && Cr[i].b == vb && Cr[i].aa == oa && Cr[i].ab == ob && Cr[i].n == nv/2 && Cr[i].k == c[1]) t = &Cr[i]; if (Cr[i].chk < f->chk) f = &Cr[i]; }
    if (t && frameNo - t->chk <= 90) return t; if (fr == frameNo) return t; fr = frameNo; BYTE *p, *q, *P, *Q; if (IDirect3DVertexBuffer9_Lock(va, oa, nv*16, (void **)&p, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; if (IDirect3DVertexBuffer9_Lock(vb, ob, nv*12, (void **)&q, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(va); return 0; }
    DWORD h = sumOf(p, nv, 16)*31 + sumOf(q, nv, 12); if (t && t->sum == h) { IDirect3DVertexBuffer9_Unlock(va); IDirect3DVertexBuffer9_Unlock(vb); t->chk = frameNo; return t; }
    if (!trix) { WORD *x; if (IDirect3DDevice9_CreateIndexBuffer(d, TRMAX*12, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &trix, 0) || IDirect3DIndexBuffer9_Lock(trix, 0, 0, (void **)&x, 0)) { trix = 0; goto out; } static const BYTE I[6] = { 3, 2, 0, 3, 1, 2 }; for (int j = 0; j < TRMAX; j++) for (int i = 0; i < 6; i++) *x++ = (WORD)(4*j + I[i]); IDirect3DIndexBuffer9_Unlock(trix); }
    if (!t) t = f; if (t->v) IDirect3DVertexBuffer9_Release(t->v); if (t->w) IDirect3DVertexBuffer9_Release(t->w); memset(t, 0, sizeof *t); t->chk = frameNo; int m = 0, cy = 0; DWORD keep = rs; for (UINT j = 0; j < nv; j += 4) { int lo = 255, hi = 0; cy += p[j*16 + 3] > 125 && p[j*16 + 19] > 125 && p[j*16 + 35] > 125 && p[j*16 + 51] > 125; for (int i = 0; i < 4; i++) { BYTE *e = p + (j + i)*16; if (e[0] > hi) hi = e[0]; if (e[3] > hi) hi = e[3]; if (e[0] < lo) lo = e[0]; if (e[3] < lo) lo = e[3]; } m += !lo && hi == 127 ? TRK : 1; }
    if (m <= TRMAX && !IDirect3DDevice9_CreateVertexBuffer(d, m*64, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->v, 0) && !IDirect3DDevice9_CreateVertexBuffer(d, m*48, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->w, 0) && !IDirect3DVertexBuffer9_Lock(t->v, 0, 0, (void **)&P, 0)) { if (!IDirect3DVertexBuffer9_Lock(t->w, 0, 0, (void **)&Q, 0)) {
        for (UINT j = 0; j < nv; j += 4, p += 64, q += 48) { int lo = 255, hi = 0; for (int i = 0; i < 4; i++) { BYTE *e = p + i*16; if (e[0] > hi) hi = e[0]; if (e[3] > hi) hi = e[3]; if (e[0] < lo) lo = e[0]; if (e[3] < lo) lo = e[3]; } if (lo || hi != 127) { memcpy(P, p, 64); memcpy(Q, q, 48); P += 64; Q += 48; continue; }
            float X[3] = {0}, Y[3] = {0}, N[3], sz = *(float *)(p + 8); for (int i = 0; i < 4; i++) { BYTE *e = p + i*16; for (int g = 0; g < 3; g++) { float o = e[6 - g]*(2/255.f) - 1; X[g] += (e[0] ? .25f : -.25f)*o; Y[g] += (e[3] ? .25f : -.25f)*o; } } crs(N, X, Y); nrm3(N); rs = (vhash((short *)q) ^ j*40503u) | 1; for (int i = 0; i < 4; i++) rnd();
            for (int k = 0; k < TRK; k++, P += 64, Q += 48) { float a_ = ((k%3) - 1)*.50f + (rnd() - .5f)*.40f, b_ = (k/3 - .5f)*.62f + (rnd() - .5f)*.42f, g_ = (rnd() - .5f)*.7f, ro = (rnd() - .5f)*1.5f, t1 = (rnd() - .5f)*1.1f, t2 = (rnd() - .5f)*1.1f, cr = sinf_(ro + 1.5708f), sr = sinf_(ro), A[3], B[3], z = TRS*(.82f + .4f*rnd()), kx = sz*32767/c[1]; for (int g = 0; g < 3; g++) { A[g] = X[g]*cr + Y[g]*sr + N[g]*.7071f*t1; B[g] = Y[g]*cr - X[g]*sr + N[g]*.7071f*t2; } nrm3(A); { float q_ = A[0]*B[0] + A[1]*B[1] + A[2]*B[2]; for (int g = 0; g < 3; g++) B[g] -= q_*A[g]; } nrm3(B);
                memcpy(P, p, 64); memcpy(Q, q, 48); for (int i = 0; i < 4; i++) { BYTE *e = P + i*16; float sx = e[0] ? .7071f : -.7071f, sy = e[3] ? .7071f : -.7071f;      /* угол узнаётся по развёртке */ for (int g = 0; g < 3; g++) { float o = A[g]*sx + B[g]*sy; int v = (int)((o + 1)*127.5f + .5f); e[6 - g] = v < 0 ? 0 : v > 255 ? 255 : v; } *(float *)(e + 8) = sz*z; short *u = (short *)(Q + i*12); for (int g = 0; g < 3; g++) { float o = u[g] + (X[g]*a_*1.0f + Y[g]*b_ + N[g]*.7071f*g_)*kx; u[g] = (short)(o > 32767 ? 32767 : o < -32767 ? -32767 : o); } } } }
        IDirect3DVertexBuffer9_Unlock(t->w); t->cnt = m; } IDirect3DVertexBuffer9_Unlock(t->v); }
    rs = keep; t->a = va; t->b = vb; t->aa = oa; t->ab = ob; t->s = s; t->n = nv/2; t->k = c[1]; t->sum = h; t->cyp = cy*8 > (int)nv;      /* ветка кипариса лежит в нижней половине атласа */ { static int lg; if (lg++ < 40) Log("крона: карточек %d -> %d, рост %d дм%s", nv/4, t->cnt, (int)(c[1]*10), t->cyp ? ", кипарис" : ""); }
out: IDirect3DVertexBuffer9_Unlock(va); IDirect3DVertexBuffer9_Unlock(vb); return t && t->sum == h ? t : 0;
}
static int crown(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) { if (LB(7)) return 0; if (!inMain(d)) return 0; Crn *t = crownOf(d, b, mi, nv, s, n); if (!t || !t->cnt) return 0;
    IDirect3DVertexBuffer9 *v0 = 0, *v1 = 0; IDirect3DIndexBuffer9 *ib = 0;
    UINT o0, s0, o1, s1; float o96[4]; static const float zero[4]; int drawn = 0;
    if (IDirect3DDevice9_GetStreamSource(d, 0, &v0, &o0, &s0) || !v0 ||
        IDirect3DDevice9_GetStreamSource(d, 1, &v1, &o1, &s1) || !v1 ||
        IDirect3DDevice9_GetIndices(d, &ib) || !ib ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 96, o96, 1)) goto out;
    busy = 1;
    if (!IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, 16) &&
        !IDirect3DDevice9_SetStreamSource(d, 1, t->w, 0, 12) &&
        !IDirect3DDevice9_SetIndices(d, trix) &&
        !IDirect3DDevice9_SetVertexShaderConstantF(d, 96, zero, 1)) { /* c96: отключаем сжатие кроны вдали */
        Cyp cy; int on = t->cyp ? cypOn(d, &cy) : 0; drawn = 1;
        *r = on < 0 ? on : base(d, D3DPT_TRIANGLELIST, 0, 0, t->cnt*4, 0, t->cnt*2);
        if (on > 0) { HRESULT h = cypOff(d, &cy); if (!*r) *r = h; }
    }
    HRESULT h = IDirect3DDevice9_SetVertexShaderConstantF(d, 96, o96, 1);
    h |= IDirect3DDevice9_SetStreamSource(d, 0, v0, o0, s0);
    h |= IDirect3DDevice9_SetStreamSource(d, 1, v1, o1, s1);
    h |= IDirect3DDevice9_SetIndices(d, ib);
    if (h && (!drawn || !*r)) { *r = h; drawn = 1; }
    busy = 0;
out:
    if (v0) IDirect3DVertexBuffer9_Release(v0);
    if (v1) IDirect3DVertexBuffer9_Release(v1);
    if (ib) IDirect3DIndexBuffer9_Release(ib);
    return drawn;
}
/* ствол и ветви: ступени — разные индексы к одним вершинам. Держим самые подробные из увиденных и рисуем всегда их */
static struct { void *sh; void *key; UINT of, b, mi, nv, s, n; } Tk[64]; static int ntk;      /* key — вершины, sh — индексы */
static int trunk(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) { if (LB(7)) return 0;
    IDirect3DVertexBuffer9 *va = 0, *vb = 0; IDirect3DIndexBuffer9 *ib = 0; UINT of, st, o1, s1 = 0; IDirect3DDevice9_GetStreamSource(d, 0, &va, &of, &st); IDirect3DDevice9_GetStreamSource(d, 1, &vb, &o1, &s1); if (va) IDirect3DVertexBuffer9_Release(va); if (vb) IDirect3DVertexBuffer9_Release(vb); if (!va || st != 32 || s1 != 16 || !inMain(d)) return 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return 0;
    int i = 0; while (i < ntk && !(Tk[i].key == va && Tk[i].of == of)) i++; if (i == ntk) { if (ntk == 64) { SWEEP(Tk, ntk, key) i = ntk; } if (ntk == 64) { IDirect3DIndexBuffer9_Release(ib); return 0; } ntk++; KEEP(va); Tk[i].key = va; Tk[i].of = of; Tk[i].sh = 0; Tk[i].n = 0; }
    if (n > Tk[i].n) { DROP(Tk[i].sh); IUnknown_AddRef((IUnknown *)ib); Tk[i].sh = ib; Tk[i].b = b; Tk[i].mi = mi; Tk[i].nv = nv; Tk[i].s = s; Tk[i].n = n; } float o96[4]; static const float zero[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 96, o96, 1); IDirect3DDevice9_SetVertexShaderConstantF(d, 96, zero, 1); IDirect3DDevice9_SetIndices(d, (IDirect3DIndexBuffer9 *)Tk[i].sh);
    *r = base(d, D3DPT_TRIANGLELIST, Tk[i].b, Tk[i].mi, Tk[i].nv, Tk[i].s, Tk[i].n); IDirect3DDevice9_SetIndices(d, ib); IDirect3DDevice9_SetVertexShaderConstantF(d, 96, o96, 1); IDirect3DIndexBuffer9_Release(ib); return 1;
}
static int inMain(Dev *d) { IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; DWORD c = 0; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); } IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &c); return e.MultiSampleType == 4 && c; }
static float distOf(Dev *d) { float W[12], e[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, e, 1); float x = W[3] - e[0], y = W[7] - e[1], z = W[11] - e[2]; return sq(x*x + y*y + z*z); }
static int bushy(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) { if (LB(7)) return 0;   /* 1 — нарисовано */
    float D = distOf(d); if (D > BUFAR || !inMain(d)) return 0; Bdc *q = bushDecl(d); if (!q || q->p < 0 || q->n < 0 || q->u < 0) return 0; Bsh *t = bushOf(d, q, b, mi, nv, s, n); if (!t || !t->cnt) return 0; IDirect3DVertexBuffer9 *l = q->l >= 0 ? bushLight(d, t, b, mi, nv) : 0; if (q->l >= 0 && !l) return 0;
    busy = 1; IDirect3DVertexBuffer9 *v0 = 0, *v1 = 0; IDirect3DIndexBuffer9 *ib = 0; UINT o0, s0, o1, s1; DWORD ref, cu; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHAREF, &ref); IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &cu); float k = (BUFAR - D)*(1/25.f); if (k > 1) k = 1; *r = 0;
    IDirect3DDevice9_GetStreamSource(d, 0, &v0, &o0, &s0); IDirect3DDevice9_GetStreamSource(d, 1, &v1, &o1, &s1); IDirect3DDevice9_GetIndices(d, &ib);
    if (k < 1) { IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHAREF, ref + (DWORD)((254 - ref)*k)); *r = base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n); IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHAREF, ref); }      /* вдали ветки плавно уступают исходным плоскостям */
    if (t->no) { IDirect3DDevice9_SetIndices(d, t->ib); *r = base(d, D3DPT_TRIANGLELIST, b, mi, nv, 0, t->no); }
    IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, s0); if (l) IDirect3DDevice9_SetStreamSource(d, 1, l, 0, 4); IDirect3DDevice9_SetIndices(d, buix); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE); int m = (int)(t->cnt*(k < 1 ? k : 1)); if (m > 0) *r = base(d, D3DPT_TRIANGLELIST, 0, 0, m*9, 0, m*8);
    IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, cu); IDirect3DDevice9_SetStreamSource(d, 0, v0, o0, s0); if (l) IDirect3DDevice9_SetStreamSource(d, 1, v1, o1, s1); IDirect3DDevice9_SetIndices(d, ib); if (v0) IDirect3DVertexBuffer9_Release(v0); if (v1) IDirect3DVertexBuffer9_Release(v1); if (ib) IDirect3DIndexBuffer9_Release(ib); busy = 0; return 1;
}
/* дальние деревья: две плоскости крестом, вклеенные в сетку района. Рисуем их своей сеткой: исходные и повёрнутые вокруг ствола на 30 и 60 градусов, шесть вместо двух. Нормали у всех — от ствола наружу и вверх, как у круглой кроны: с нормалями плоскостей одна половина дерева была светлой, другая тёмной, с ровным швом посередине (кипарис, 27.12 17:12). Остальные треугольники сетки (ir) идут как были */
typedef struct { void *a, *b, *ib; UINT aa, ab, s, n, mi, nv; int pos, normal, tangent; DWORD sum; int chk, cnt; IDirect3DVertexBuffer9 *v, *w; IDirect3DIndexBuffer9 *i, *ir; int nr; } Frt; static Frt Ft[128];
#define FTMAX 900     /* плоскостей в сетке */
static void farDrop(Frt *t) {
    DROP(t->v); DROP(t->w); DROP(t->i); DROP(t->ir); memset(t, 0, sizeof *t);
}
static void farClear(void) { for (int i = 0; i < 128; i++) farDrop(&Ft[i]); }
/* Ссылки держим от чтения до восстановления исходных потоков. */
typedef struct { IDirect3DVertexBuffer9 *a, *b; IDirect3DIndexBuffer9 *ib; UINT oa, ob; } FarSrc;
static void farEnd(FarSrc *u) { DROP(u->ib); DROP(u->b); DROP(u->a); }
static int farSource(Dev *d, FarSrc *u) {
    UINT sa, sb; memset(u, 0, sizeof *u);
    if (IDirect3DDevice9_GetStreamSource(d, 0, &u->a, &u->oa, &sa) || !u->a || sa != 20 ||
        IDirect3DDevice9_GetStreamSource(d, 1, &u->b, &u->ob, &sb) || !u->b || sb != 4 ||
        IDirect3DDevice9_GetIndices(d, &u->ib) || !u->ib) { farEnd(u); return 0; }
    return 1;
}
/* Две исходные грани дают не более 12 вершин и 18 индексов. Не вошедшие в пары грани идут в Y. */
static int farPlanes(Bdc *q, UINT mi, UINT nv, UINT n, const BYTE *p, const DWORD *l, const WORD *x,
                     BYTE *P, DWORD *Lw, WORD *X, WORD *Y, int *nr) {
    const UINT sa = 20; int m = 0; *nr = 0;
    for (UINT j = 0; j < n; j++) {
        UINT v[4]; int k = 0, id[6], ok = j + 1 < n;
        for (int i = 0; i < 6 && ok; i++) {
            UINT y = x[3*j + i] - mi;
            if (y >= nv) { ok = 0; break; }
            int g = 0; while (g < k && v[g] != y) g++;
            if (g == k) { if (k == 4) { ok = 0; break; } v[k++] = y; }
            for (int z = i - i%3; z < i; z++) if (id[z] == g) ok = 0;
            id[i] = g;
        }
        /* Два невырожденных треугольника с двумя общими вершинами. */
        if (!ok || k != 4) { memcpy(Y + 3*(*nr), x + 3*j, 6); ++*nr; continue; }
        const short *c[4]; int lo = 40000, hi = -40000, w = 0; float cx = 0, cy = 0;
        for (int i = 0; i < 4; i++) {
            c[i] = (const short *)(p + v[i]*sa + q->p);
            if (c[i][2] < lo) lo = c[i][2];
            if (c[i][2] > hi) hi = c[i][2];
            cx += c[i][0]*.25f; cy += c[i][1]*.25f;
            if (!i) w = (int)ab(c[i][3]);
            else if (ab(c[i][3]) != w) ok = 0;
        }
        if (!ok || (hi - lo)*w*3.81481e-06f < 3) {      /* в том числе горизонтальные крыши рощ */
            memcpy(Y + 3*(*nr), x + 3*j, 12); *nr += 2; j++; continue;
        }
        for (int a = 0; a < 3; a++) {
            float cs = a == 2 ? 1 : a ? .5f : .8660254f, sn = a == 2 ? 0 : a ? .8660254f : .5f;
            short N[4][2]; int in = 1;
            for (int i = 0; i < 4; i++) {
                /* Только добавленные повороты могут выйти за диапазон short. */
                if (a == 2) { N[i][0] = c[i][0]; N[i][1] = c[i][1]; continue; }
                float ex = c[i][0] - cx, ey = c[i][1] - cy, x1 = cx + ex*cs - ey*sn, y1 = cy + ex*sn + ey*cs;
                if (ab(x1) > 32700 || ab(y1) > 32700) { in = 0; break; }
                N[i][0] = (short)x1; N[i][1] = (short)y1;
            }
            if (!in) continue;
            for (int i = 0; i < 4; i++, P += sa) {
                memcpy(P, p + v[i]*sa, sa);
                ((short *)(P + q->p))[0] = N[i][0]; ((short *)(P + q->p))[1] = N[i][1];
                if (q->t >= 0 && a < 2) {
                    BYTE *u = P + q->t; float ax = u[0] - 127.f, ay = u[1] - 127.f;
                    u[0] = enc((ax*cs - ay*sn)/127); u[1] = enc((ax*sn + ay*cs)/127);
                }
                float ex = N[i][0] - cx, ey = N[i][1] - cy, height = (float)(c[i][2] - lo)/(hi - lo);
                float len = sq(ex*ex + ey*ey) + 1e-3f, up = .2f + .6f*height, scale = 127/sq(1 + up*up);
                BYTE *normal = P + q->n;
                normal[0] = (BYTE)(ex/len*scale + 127.5f); normal[1] = (BYTE)(ey/len*scale + 127.5f);
                normal[2] = (BYTE)(up*scale + 127.5f); *Lw++ = l[v[i]];
            }
            for (int i = 0; i < 6; i++) *X++ = (WORD)(4*m + id[i]);
            m++;
        }
        j++;
    }
    return m;
}
static Frt *farOf(Dev *d, Bdc *q, INT b, UINT mi, UINT nv, UINT s, UINT n, const FarSrc *u) {
    static int fr = -1;
    if (n < 2 || n > FTMAX*2 || nv < 4 || nv > 8000 || mi > 65536 - nv ||
        q->p < 0 || q->p > 12 || q->n < 0 || q->n > 16 || q->t > 16 || q->l != 0) return 0;
    IDirect3DVertexBuffer9 *va = u->a, *vb = u->b; IDirect3DIndexBuffer9 *ib = u->ib;
    long long at = (long long)b + mi, a0 = u->oa + at*20, a1 = u->ob + at*4;
    if (a0 < 0 || a1 < 0 || a0 > 0xFFFFFFFFu || a1 > 0xFFFFFFFFu || ((a0 | a1) & 3) || (q->p & 1)) return 0;
    UINT oa = (UINT)a0, ob = (UINT)a1;
    Frt *t = 0, *f = Ft;
    for (int i = 0; i < 128; i++) {
        Frt *e = &Ft[i];
        if (e->a == va && e->b == vb && e->ib == ib && e->aa == oa && e->ab == ob && e->s == s && e->n == n &&
            e->mi == mi && e->nv == nv && e->pos == q->p && e->normal == q->n && e->tangent == q->t) t = e;
        if (e->chk < f->chk) f = e;
    }
    if ((t && frameNo - t->chk <= 120) || fr == frameNo) return t;
    fr = frameNo;
    D3DINDEXBUFFER_DESC desc;
    if (!vbFits(va, oa, nv*20) || !vbFits(vb, ob, nv*4) || IDirect3DIndexBuffer9_GetDesc(ib, &desc) ||
        desc.Format != D3DFMT_INDEX16 || s > desc.Size/2 || n*6 > desc.Size - s*2) return 0;
    BYTE *p, *P; DWORD *l, *Lw; WORD *x, *X, *Y;
    DWORD flags = D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE;
    if (IDirect3DVertexBuffer9_Lock(va, oa, nv*20, (void **)&p, flags)) return 0;
    if (IDirect3DVertexBuffer9_Lock(vb, ob, nv*4, (void **)&l, flags)) { IDirect3DVertexBuffer9_Unlock(va); return 0; }
    if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, flags)) { t = 0; goto vertices; }
    DWORD h = sumOf(p, nv, 20)*31 + l[0] + l[nv - 1]*7;
    for (UINT j = 0; j < n*3; j++) {
        if (x[j] - mi >= nv) { if (t) farDrop(t); t = 0; goto out; }
        h = h*31 + x[j];
    }
    if (t && t->sum == h) { t->chk = frameNo; goto out; }
    if (!t) t = f;
    farDrop(t);
    HRESULT err = E_FAIL; int cnt = 0, nr = 0;
    if (IDirect3DDevice9_CreateVertexBuffer(d, n*120, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->v, 0) ||
        IDirect3DDevice9_CreateVertexBuffer(d, n*24, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &t->w, 0) ||
        IDirect3DDevice9_CreateIndexBuffer(d, n*18, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &t->i, 0) ||
        IDirect3DDevice9_CreateIndexBuffer(d, n*6, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &t->ir, 0) ||
        IDirect3DIndexBuffer9_Lock(t->ir, 0, 0, (void **)&Y, 0)) goto done;
    if (IDirect3DVertexBuffer9_Lock(t->v, 0, 0, (void **)&P, 0)) goto rest;
    if (IDirect3DVertexBuffer9_Lock(t->w, 0, 0, (void **)&Lw, 0)) goto positions;
    if (IDirect3DIndexBuffer9_Lock(t->i, 0, 0, (void **)&X, 0)) goto light;
    cnt = farPlanes(q, mi, nv, n, p, l, x, P, Lw, X, Y, &nr);
    err = IDirect3DIndexBuffer9_Unlock(t->i);
light: err |= IDirect3DVertexBuffer9_Unlock(t->w);
positions: err |= IDirect3DVertexBuffer9_Unlock(t->v);
rest: err |= IDirect3DIndexBuffer9_Unlock(t->ir);
done:
    if (err || !cnt) farDrop(t);
    if (err) { t = 0; goto out; }
    if (!nr) { DROP(t->ir); t->ir = 0; }
    t->a = va; t->b = vb; t->ib = ib; t->aa = oa; t->ab = ob; t->s = s; t->n = n; t->mi = mi; t->nv = nv;
    t->pos = q->p; t->normal = q->n; t->tangent = q->t; t->sum = h; t->chk = frameNo; t->cnt = cnt; t->nr = nr;
    static int lg; if (lg++ < 30) Log("дальние деревья: плоскостей %d, добавлено %d", n/2, cnt);
out: IDirect3DIndexBuffer9_Unlock(ib);
vertices: IDirect3DVertexBuffer9_Unlock(vb); IDirect3DVertexBuffer9_Unlock(va); return t;
}
static int farTree(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) {
    if (!inMain(d)) return 0;
    IDirect3DPixelShader9 *ps = 0;
    if (IDirect3DDevice9_GetPixelShader(d, &ps) || !ps) return 0;
    DWORD mask = samples(ps); IDirect3DPixelShader9_Release(ps);
    if (!(mask & 1)) return 0;      /* на s0 могла остаться картинка прошлого предмета */
    Bdc *q = bushDecl(d); FarSrc u;
    if (!q || q->p < 0 || q->n < 0 || q->l < 0 || !farSource(d, &u)) return 0;
    Frt *t = farOf(d, q, b, mi, nv, s, n, &u);
    if (!t || !t->cnt) { farEnd(&u); return 0; }
    busy = 1; int drawn = 0; HRESULT hr = 0;
    if (t->nr) {
        hr = IDirect3DDevice9_SetIndices(d, t->ir);
        if (!hr) { drawn = 1; hr = base(d, D3DPT_TRIANGLELIST, b, mi, nv, 0, t->nr); }
    }
    if (!hr) hr = IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, 20);
    if (!hr) hr = IDirect3DDevice9_SetStreamSource(d, 1, t->w, 0, 4);
    if (!hr) hr = IDirect3DDevice9_SetIndices(d, t->i);
    if (!hr) { drawn = 1; hr = base(d, D3DPT_TRIANGLELIST, 0, 0, t->cnt*4, 0, t->cnt*2); }
    HRESULT v0 = IDirect3DDevice9_SetStreamSource(d, 0, u.a, u.oa, 20);
    HRESULT v1 = IDirect3DDevice9_SetStreamSource(d, 1, u.b, u.ob, 4);
    HRESULT ix = IDirect3DDevice9_SetIndices(d, u.ib);
    farEnd(&u); busy = 0;
    if (!drawn && !v0 && !v1 && !ix) return 0;   /* можно целиком нарисовать исходную сетку */
    *r = hr ? hr : v0 ? v0 : v1 ? v1 : ix; return 1;
}
static IDirect3DTexture9 *fmap[4]; static BYTE farTried[4];
static int farDraw(Dev *d, DWORD z, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) { if (LB(7)) return 0;   /* дальние деревья берут кусок атласа целиком, и лист выходит с полметра: у них своя картинка с мелкой листвой, во всех проходах, иначе не сойдётся глубина */
    static const DWORD K[] = { KTREE, 0x0bbd550d, 0x9295c956 }; int k = z == K[0] ? 0 : z == K[1] ? 1 : z == K[2] ? 2 : 3, q = 0; for (UINT i = 0; i < 2; i++) { IDirect3DVertexBuffer9 *v = 0; UINT o, st = 0; IDirect3DDevice9_GetStreamSource(d, i, &v, &o, &st); if (v) IDirect3DVertexBuffer9_Release(v); q += v && st == (i ? 4u : 20u); } if (q != 2) return 0;
    if (!farTried[k]) { farTried[k] = 1; char p[] = "gfx_hd\\f_00000000.tex"; for (int i = 0; i < 8; i++) p[9+i] = "0123456789abcdef"[z >> (28 - 4*i) & 15]; fmap[k] = load(d, p); } if (!fmap[k]) return k < 2 && farTree(d, b, mi, nv, s, n, r);
    IDirect3DBaseTexture9 *t = 0;
    if (IDirect3DDevice9_GetTexture(d, 0, &t)) return 0;
    if (IDirect3DDevice9_SetTexture(d, 0, (void *)fmap[k])) { DROP(t); return 0; }
    if (k > 1 || !farTree(d, b, mi, nv, s, n, r)) *r = base(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
    HRESULT restore = IDirect3DDevice9_SetTexture(d, 0, t); DROP(t);
    if (!*r) *r = restore;
    return 1;
}
#ifndef PLF
#define PLF "plants.bin"
#endif
#ifdef PLDUMP   /* шпион: сетки растений (листва и всё, что стоит с ней на одном месте) и смены сеток -> plants.bin; разбирает ai_textures/plants_read.py */
#ifndef VEGDBG
#include "leaf_keys.h"
#endif
typedef struct { DWORD id; void *vb, *ib; UINT b, s, n; } Pm; static Pm Pm_[4096]; static int npm_; typedef struct { float p[3]; int fr; struct { short m; short on; int fr; } m[14]; int nm; } Pi_; static Pi_ Pi[2048]; static HANDLE plf; static BYTE lfl[4096];
static void plw(const void *p, DWORD n) { DWORD g; if (!plf) { char q[MAX_PATH + 16]; int i = 0; while (dir[i]) { q[i] = dir[i]; i++; } const char *t = PLF; while ((q[i++] = *t++)) {} plf = CreateFileA(q, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0); } WriteFile(plf, p, n, &g, 0); }
static DWORD fnv(const BYTE *a, UINT z) { DWORD h = 2166136261u; while (z--) h = (h ^ *a++)*16777619u; return h; }
static void plNote(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static int first; if (!first) { first = 1; for (UINT i = 0; i < sizeof LEAF/4; i++) lfl[LEAF[i] & 4095] = 1; } IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); } if (e.MultiSampleType != 4) return; DWORD cw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &cw); if (!cw) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; IDirect3DPixelShader9_Release(ps); DWORD m = samples(ps), T[8] = {0}; int leaf = 0;
#ifdef PLALL
    leaf = 1;
#endif
    for (int i = 0; i < 8; i++) if (m >> i & 1) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (x) { T[i] = HdKey(x); IDirect3DBaseTexture9_Release(x); if (T[i] && lfl[T[i] & 4095]) for (UINT j = 0; j < sizeof LEAF/4 && !leaf; j++) leaf = LEAF[j] == T[i]; } }
#ifdef PLK      /* снимать только предметы с этими текстурами */
    { static const DWORD K[] = { PLK }; leaf = 0; for (int i = 0; i < 8; i++) for (UINT j = 0; j < sizeof K/4; j++) leaf |= T[i] == K[j]; if (!leaf) return; }
#endif
    float W[12], ey[4]; IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); IDirect3DDevice9_GetPixelShaderConstantF(d, 12, ey, 1); float P[3] = { W[3], W[7], W[11] }; UINT h = (*(DWORD *)&P[0]*73856093u ^ *(DWORD *)&P[1]*19349663u ^ *(DWORD *)&P[2]*83492791u) >> 21; Pi_ *o = 0; for (int i = 0; i < 24; i++) { Pi_ *q = &Pi[(h + i) & 2047]; if (q->fr && q->p[0] == P[0] && q->p[1] == P[1] && q->p[2] == P[2]) { o = q; break; } }
    if (!o) { if (!leaf) return; for (int i = 0; i < 24; i++) { Pi_ *q = &Pi[(h + i) & 2047]; if (!q->fr || frameNo - q->fr > 1800) { o = q; break; } if (!o || q->fr < o->fr) o = q; } memset(o, 0, sizeof *o); for (int i = 0; i < 3; i++) o->p[i] = P[i]; } o->fr = frameNo;
    IDirect3DVertexBuffer9 *vb = 0, *v1 = 0; UINT of, st, of1 = 0, st1 = 0; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return; IDirect3DVertexBuffer9_Release(vb); IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; IDirect3DIndexBuffer9_Release(ib); DWORD id = ((DWORD)vb ^ (DWORD)ib*31 ^ (b + mi)*2654435761u ^ s*40503u ^ n*73856093u ^ of*7 ^ T[0] ^ T[1]*3) | 1; int k = -1; for (int i = 0; i < npm_; i++) if (Pm_[i].id == id) { k = i; break; }
    float x = P[0] - ey[0], y = P[1] - ey[1], z = P[2] - ey[2], D = sq(x*x + y*y + z*z);
    if (k < 0) { static int fr, c; if (fr != frameNo) { fr = frameNo; c = 0; } if (npm_ == 4096 || c++ > 1) return; BYTE *a, *a1 = 0; WORD *ix; if (IDirect3DVertexBuffer9_Lock(vb, of + (b + mi)*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return; if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&ix, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); return; }
        IDirect3DDevice9_GetStreamSource(d, 1, &v1, &of1, &st1); if (v1) { IDirect3DVertexBuffer9_Release(v1); if (!st1 || IDirect3DVertexBuffer9_Lock(v1, of1 + (b + mi)*st1, nv*st1, (void **)&a1, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) st1 = 0; }
        D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DDevice9_GetVertexDeclaration(d, &dc); if (dc) { IDirect3DVertexDeclaration9_GetDeclaration(dc, el, &ne); IDirect3DVertexDeclaration9_Release(dc); } IDirect3DVertexShader9 *vs = 0; IDirect3DDevice9_GetVertexShader(d, &vs); static BYTE f[32768]; UINT fz = sizeof f; DWORD vh = 0; if (vs) { (void)f; (void)fz; vh = psHash((IDirect3DPixelShader9 *)vs); IDirect3DVertexShader9_Release(vs); }
        static const DWORD Q[8] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, D3DRS_CULLMODE, D3DRS_ZWRITEENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_ZFUNC, D3DRS_SRGBWRITEENABLE }; DWORD R[8]; for (int i = 0; i < 8; i++) IDirect3DDevice9_GetRenderState(d, Q[i], &R[i]); float C[64*4]; static float V[180*4]; IDirect3DDevice9_GetPixelShaderConstantF(d, 100, C, 64); IDirect3DDevice9_GetVertexShaderConstantF(d, 76, V, 180);
        DWORD H[16] = { 0x48534D50, npm_, n, nv, st, st1, ne, vh, psHash(ps), mi, (DWORD)leaf, (DWORD)(D*100), (DWORD)vb, (DWORD)ib, (DWORD)b, s }; plw(H, sizeof H); plw(T, sizeof T); plw(R, sizeof R); plw(W, sizeof W); plw(C, sizeof C); plw(V, sizeof V); plw(el, ne*8); plw(a, nv*st); if (st1) plw(a1, nv*st1); plw(ix, n*6);
        IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Unlock(ib); if (st1) IDirect3DVertexBuffer9_Unlock(v1); k = npm_; Pm_[npm_++].id = id; }
    int j = -1, fre = -1; for (int i = 0; i < 14; i++) { if (o->m[i].on && o->m[i].m == k) { j = i; break; } if (!o->m[i].on) fre = i; } if (j < 0) { if (fre < 0) return; j = fre; o->m[j].m = k; o->m[j].on = 1; float E[8] = { 7777777.f, k, 1, frameNo, P[0], P[1], P[2], D }; plw(E, sizeof E); } o->m[j].fr = frameNo;
}
static void plEnd(void) { static int f; if (f == frameNo) return; f = frameNo; for (int i = f & 7; i < 2048; i += 8) if (Pi[i].fr) for (int j = 0; j < 14; j++) if (Pi[i].m[j].on && f - Pi[i].m[j].fr > 8) { float E[8] = { 7777777.f, Pi[i].m[j].m, 0, Pi[i].m[j].fr, Pi[i].p[0], Pi[i].p[1], Pi[i].p[2], 0 }; plw(E, sizeof E); Pi[i].m[j].on = 0; } }
#endif
#ifndef NOAO
#include "ao.h"
#include "grade.h"
#include "sky.h"
#include "hairz.h"
#endif
#include "walls.h"
#include "wet.h"
#include "fire.h"
#include "pots_game.h"
#include "sun.h"
#include "fade.h"
#include "clutter.h"
static HRESULT WINAPI DrawX(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    int k = 0, hs = 0; DWORD y = 0; float old[16]; int R, me; IDirect3DVertexShader9 *vs = 0; if (HOLDV && !busy) qSeen(d, n, nv);
#ifdef VEGDBG
    if (t != D3DPT_TRIANGLELIST) qDraw(d, "сетка другого вида", n, nv);
#endif
    if (busy || t != D3DPT_TRIANGLELIST) return base(d, t, b, mi, nv, s, n);
#ifndef NOSKY
    { HRESULT q; if (n == 312 && skyDraw(d, t, b, mi, nv, s, n, &q)) return q; }
#endif
#ifdef LAB
    labRead(); SWAP_
    if (LB(12)) return base(d, t, b, mi, nv, s, n); if (LB(13)) for (int i = 0; i < 4; i++) IDirect3DDevice9_SetSamplerState(d, i, D3DSAMP_MIPMAPLODBIAS, *(DWORD *)&lb[13]);
#endif
#ifndef NOAO
    { static UINT q; if (aoF != frameNo && !(++q & AOEV)) aoCap(d); }
    sunBegin(d); if (smRestore) return smRestore;
#endif
#ifdef PLDUMP
    plEnd(); if (n > 1 && nv < 20000) plNote(d, b, mi, nv, s, n);
#endif
#ifdef VEGDBG
    qDraw(d, "сетка", n, nv); vegNote(d, nv, n); if (!busy) treeNote(d, n, nv);
#endif
#ifdef HAYDBG   /* с каким порогом прозрачности игра рисует сено */
    for (int i = 0; i < 2; i++) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD q = HdKey(x); IDirect3DBaseTexture9_Release(x); if (q != 0xc7f31236 && q != 0x464f1673 && q != 0x78102db4) continue; DWORD R[7]; static const DWORD Q[7] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, D3DRS_ALPHABLENDENABLE, D3DRS_ZFUNC, D3DRS_COLORWRITEENABLE, D3DRS_CULLMODE }; float c[4]; IDirect3DDevice9_GetPixelShaderConstantF(d, 128, c, 1); DWORD h = i*7 + q + (int)(c[3]*20);
        for (int j = 0; j < 7; j++) { IDirect3DDevice9_GetRenderState(d, Q[j], &R[j]); h = h*31 + R[j]; } static DWORD sn[64]; static int ns; int f = 0; for (int j = 0; j < ns; j++) f |= sn[j] == h; if (f || ns == 64) continue; sn[ns++] = h; IDirect3DSurface9 *rt = 0; D3DSURFACE_DESC e = {0}; IDirect3DDevice9_GetRenderTarget(d, 0, &rt); if (rt) { IDirect3DSurface9_GetDesc(rt, &e); IDirect3DSurface9_Release(rt); }
        Log("сено %x: s%d тест %d порог %d вид %d смешивание %d глубина %d цвет %x отсечение %d, цель %d x%d, тр %d, прозрачность %d/1000", q, i, R[0], R[1], R[2], R[3], R[4], R[5], R[6], e.Format, e.MultiSampleType, n, (int)(c[3]*1000)); }
#endif
#ifndef NOCOVER
    { T0 coverNote(d, b, mi, nv, s, n); T1(ftC) }
#endif
#ifdef FIRELOG
    fireLog(d, b, mi, nv, s, n);
#endif
    { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 2, &x); if (x) { y = HdKey(x); k = kindOf(y); hs = strOf(y); if (hs && Hm[hs-1].hay) hs = 0; IDirect3DBaseTexture9_Release(x); } if (k | hs) { DWORD m2 = 0; IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); m2 = samples(ps); } if (!(m2 & 4)) k = hs = 0; } else if (y && skinDecl(d)) { IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); if (samples(ps) & 4) hatNote(d, b + mi, nv); } } }     /* в s2 может висеть чужая текстура: смотрим, читает ли её шейдер */
    if (!(k | hs)) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 0, &x); if (x) { DWORD z = HdKey(x); IDirect3DBaseTexture9_Release(x); HRESULT r; int fk = z ? fireKey(z) : -1; if (fadeKey(z)) fdOn = fadeNear(d); if (fk >= 0 && fire(d, fk, b, mi, nv, s, n, &r)) return r; if (z == KCLUT && clutter(d, b, mi, nv, s, n, &r)) return r; if (z == KBUSH && bushy(d, b, mi, nv, s, n, &r)) return r; if (!NOCROWN && z == KTREE && crown(d, b, mi, nv, s, n, &r)) return r; if ((z == KTREE || z == 0x0bbd550d || z == 0x9295c956 FTEST_) && farDraw(d, z, b, mi, nv, s, n, &r)) return r; if (!NOCROWN && (z == 0x3d955f02 || z == 0x4f2f56d7 || z == 0x54785d11) && trunk(d, b, mi, nv, s, n, &r)) return r; } }
    if (!(k | hs)) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, 1, &x); if (x) { DWORD z1 = HdKey(x); int q = strOf(z1); IDirect3DBaseTexture9_Release(x); if (potKey(z1)) { IDirect3DPixelShader9 *ps = 0; HRESULT r; IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); if (samples(ps) & 2 && pot(d, b, mi, nv, s, n, &r)) return r; } } if (q && Hm[q-1].hay) { IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (ps) { IDirect3DPixelShader9_Release(ps); if (samples(ps) & 2) hs = q; } } } }
#ifdef CAPEDUMP
    capeDump(d, b, mi, nv, s, n);
#endif
#ifndef NOCLOTH
    { HRESULT cr; if (cloth(d, b, mi, nv, s, n, &cr)) return cr; }
#endif
    if ((k || nme) && (me = swayCheck(d, b + mi, nv, k)) >= 0) { busy = 1; vs = sway(d, me, old, &R); busy = 0; }
#ifndef NOAO
    if (t == D3DPT_TRIANGLELIST) hairZ(d, b, mi, nv, s, n);
#endif
    HRESULT r = hs ? furry(d, hs, b, mi, nv, s, n) : Draw0(d, t, b, mi, nv, s, n); if (vs) { IDirect3DDevice9_SetVertexShader(d, vs); IDirect3DDevice9_SetVertexShaderConstantF(d, R, old, 4); } return r;
}
#ifndef NOAO   /* для ссылок на DEFAULT нужен перехват Reset */
#include "tear.h"
#endif
static HRESULT WINAPI Draw(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    static int drawing;
    if (drawing) return base0(d, t, b, mi, nv, s, n);
    drawing = 1;
#ifndef NOAO
    Trn *tr = !busy && t == D3DPT_TRIANGLELIST ? tear(d, b, mi, nv, s, n) : 0;
    if (tr) {
        HRESULT hr = IDirect3DDevice9_SetStreamSource(d, 0, tr->use->vb, tr->use->o, 24);
        if (hr) { Log("ткань: ошибка подмены %x", hr); tr = 0; }
        else trFix++;
    }
#endif
    HRESULT r = DrawX(d, t, b, mi, nv, s, n);
#ifndef NOAO
    if (tr) {   /* 0xaaae40 пропустит следующую привязку к тому же месту */
        HRESULT hr = IDirect3DDevice9_SetStreamSource(d, 0, tr->vb, tr->o, 24);
        if (hr) { Log("ткань: ошибка возврата потока %x", hr); if (!r) r = hr; }
    }
#endif
    HRESULT restore = sunEnd(d); if (!r) r = restore;
    fdOn = drawing = 0;
    return r;
}
/* Подгрузка в d3d9.c происходит внутри basePr. На выходе прежняя DLL ещё в памяти,
   но её Draw уже снят. Отпускаем свои буферы и пары шейдеров через свои же счётчики. */
static void checkSwap(Dev *d) {
    if (d->lpVtbl->DrawIndexedPrimitive == Draw) return;
#ifndef NOAO
    trClear();
#endif
    hzForget(); sunClear(d);
    farClear();
    for (int i = 0; i < 4; i++) { DROP(fmap[i]); fmap[i] = 0; farTried[i] = 0; }
    while (nfd) { --nfd; DROP(Fd[nfd].sh); UNKEEP(Fd[nfd].ps); }
    while (nws) { --nws; DROP(Ws[nws].sh); UNKEEP(Ws[nws].ps); }
    while (ncyv) { --ncyv; DROP(Cyv[ncyv].sh); UNKEEP(Cyv[ncyv].vs); }
    /* Откат на версию до u1: она не знает про GFX_SC. */
    void **slot = (void **)&d->lpVtbl->SetPixelShaderConstantF; DWORD old;
    if (*slot == (void *)PsConst && VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) {
        *slot = (void *)baseSC; VirtualProtect(slot, 4, old, &old);
    }
}
static IDirect3DTexture9 *load(Dev *d, const char *q) {   /* HD01, ширина, высота, формат, мипы, данные. Всё сверяем до копирования: короткий файл не должен уронить игру */
    char p[MAX_PATH + 32]; int i = 0; IDirect3DTexture9 *t = 0; while (dir[i]) { p[i] = dir[i]; i++; } while ((p[i++] = *q++)) {}
    HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) { Log("нет карты высоты %s", p); return 0; } DWORD z = GetFileSize(f, 0), g = 0, w = 0, m = 0, B = 0, l8 = 0; BYTE *b = z > 20 && z < 1u << 28 ? HeapAlloc(GetProcessHeap(), 0, z) : 0; if (b && !ReadFile(f, b, z, &g, 0)) g = 0; CloseHandle(f);
    HRESULT r = E_FAIL; DWORD *h = (DWORD *)b, y = 20; if (b && g == z && h[0] == 0x31304448 && h[1] == h[2]) { w = h[1]; m = h[4]; l8 = h[3] == D3DFMT_L8; B = l8 ? 1 : h[3] == D3DFMT_DXT1 ? 8 : h[3] == D3DFMT_DXT5 || h[3] == D3DFMT_DXT3 ? 16 : 0; } if (B && w && w <= 16384 && !(w & (w - 1)) && m && m < 16 && w >> (m - 1)) r = IDirect3DDevice9_CreateTexture(d, w, w, m, 0, h[3], D3DPOOL_MANAGED, &t, 0);   /* managed: переживает сброс устройства */
    for (DWORD l = 0; !r && l < m; l++) { D3DLOCKED_RECT k; DWORD x = l8 ? w >> l : ((w >> l) + 3)/4; if (x*x*B > z - y) { r = E_FAIL; break; } if ((r = IDirect3DTexture9_LockRect(t, l, &k, 0, 0))) break; if ((DWORD)k.Pitch < x*B) r = E_FAIL; else for (DWORD j = 0; j < x; j++, y += x*B) memcpy((BYTE *)k.pBits + j*k.Pitch, b + y, x*B); IDirect3DTexture9_UnlockRect(t, l); }
    if (b) HeapFree(GetProcessHeap(), 0, b); if (r && t) { IDirect3DTexture9_Release(t); t = 0; } Log("карта высоты %s: %x", p + i - 16, r); return t;
}
#undef HdKey
void WINAPI Attach(Dev *d, void *key, void *log) {
    static int initialized;
    if (initialized && d->lpVtbl->DrawIndexedPrimitive == Draw) return;
#ifndef NOAO
    if (!initialized) InitializeCriticalSection(&trL);
    trClear();
#endif
    if (!initialized) { InitializeCriticalSection(&hlL); InitializeCriticalSection(&suL); initialized = 1; }
    for (UINT i = 0; i < NNAT; i++) natf[NAT[i] & 4095] = 1; for (UINT i = 0; i < sizeof CAPE/4; i++) swf[CAPE[i] & 4095] = 1; for (UINT i = 0; i < sizeof HAIR/4; i++) swf[HAIR[i] & 4095] = 1;
    if (!nhm) {
        for (UINT i = 0; i < sizeof SHEAD/4 + sizeof SHAIR/4 && nhm < 160; i++) { int c = i >= sizeof SHEAD/4; DWORD k_ = c ? SHAIR[i - sizeof SHEAD/4] : SHEAD[i]; Hm[nhm].key = k_; Hm[nhm++].cut = c; stf[k_ & 4095] = 1; }
        for (UINT i = 0; i < sizeof HAYK/4 && nhm < 168; i++) { int f = 0; for (int j = 0; j < nhm; j++) f |= Hm[j].key == HAYK[i]; if (f) break; Hm[nhm].key = HAYK[i]; Hm[nhm++].hay = 1; stf[HAYK[i] & 4095] = 1; }
    }
    HdKey = key; Log = log; wallInit(d); char e[16]; DWORD o; int i = 0; void **slot = (void **)&d->lpVtbl->DrawIndexedPrimitive;
    if (GetEnvironmentVariableA("GFX_DIP", e, 16) == 8) { DWORD v = 0; for (i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); base = (DIP)v; }      /* прежняя версия модуля отключается */
    else { base = (DIP)*slot; for (i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)base >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_DIP", e); }
    for (int j = 1; j < NM; j++) { char n[] = "gfx_hd\\h_00000000.tex"; for (int q = 0; q < 8; q++) n[9+q] = "0123456789abcdef"[M[j].key >> (28 - 4*q) & 15]; M[j].t = load(d, n); }
    if (GetEnvironmentVariableA("GFX_VB", e, 16) == 8) { DWORD v = 0; for (i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); char q[16]; DWORD D = 0; if (GetEnvironmentVariableA("GFX_VD", q, 16) == 8) for (i = 0; i < 8; i++) D = D << 4 | (q[i] <= '9' ? q[i] - '0' : q[i] - 'a' + 10); if (D == (DWORD)d) IDirect3DVertexBuffer9_Release((IDirect3DVertexBuffer9 *)v); SetEnvironmentVariableA("GFX_VB", 0); }      /* буфер прежнего модуля: иначе каждая горячая замена съедает адреса до вылета */
    static const D3DVERTEXELEMENT9 el[] = { { 0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0 }, { 0, 12, D3DDECLTYPE_UBYTE4, 0, D3DDECLUSAGE_NORMAL, 0 }, { 0, 16, D3DDECLTYPE_UBYTE4, 0, D3DDECLUSAGE_TANGENT, 0 }, { 0, 20, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0 }, { 0, 24, D3DDECLTYPE_SHORT2N, 0, D3DDECLUSAGE_TEXCOORD, 0 }, { 0, 28, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_TEXCOORD, 4 }, D3DDECL_END() };
    HRESULT r1 = IDirect3DDevice9_CreateVertexDeclaration(d, el, &bd), r2 = IDirect3DDevice9_CreateVertexBuffer(d, RING*sizeof(V), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &ring, 0), r3 = IDirect3DDevice9_CreateIndexBuffer(d, 5000*18, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &bix, 0); WORD *w; bad = r1 || r2 || r3;
    if (!bad && !IDirect3DIndexBuffer9_Lock(bix, 0, 0, (void **)&w, 0)) { static const BYTE q[9] = { 0, 1, 2, 1, 3, 2, 2, 3, 4 }; for (int j = 0; j < 5000; j++) for (int k = 0; k < 9; k++) *w++ = (WORD)(5*j + q[k]); IDirect3DIndexBuffer9_Unlock(bix); } Log("трава: буферы %x %x %x", r1, r2, r3); if (!r2) { for (i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)ring >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA("GFX_VB", e); for (i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)d >> 4*i & 15]; SetEnvironmentVariableA("GFX_VD", e); }
    #define HOOK(f, b, n, ev) { void **sl = (void **)&d->lpVtbl->f; if (GetEnvironmentVariableA(ev, e, 16) == 8) { DWORD v = 0; for (i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10); b = (void *)v; } else { b = (void *)*sl; for (i = 0; i < 8; i++) e[7-i] = "0123456789abcdef"[(DWORD)b >> 4*i & 15]; e[8] = 0; SetEnvironmentVariableA(ev, e); } VirtualProtect(sl, 4, PAGE_EXECUTE_READWRITE, &o); *sl = n; VirtualProtect(sl, 4, o, &o); }
#ifdef NOSUN      /* без мягкой тени: снять перехваты прежнего модуля */
    HOOK(CreatePixelShader, baseCP, (void *)baseCP, "GFX_CP") HOOK(SetPixelShader, baseSP, (void *)baseSP, "GFX_SP")
#else
#ifdef SUNEAGER   /* заранее во все шейдеры, которые игра создаёт: 170–240 МБ адресов */
    HOOK(CreatePixelShader, baseCP, SunNew, "GFX_CP")
#else             /* только в те, которыми рисуют: в кадре их около двадцати */
    HOOK(CreatePixelShader, baseCP, (void *)baseCP, "GFX_CP")
#endif
    HOOK(SetPixelShader, baseSP, SunSet, "GFX_SP")
#endif
    HOOK(SetPixelShaderConstantF, baseSC, PsConst, "GFX_SC") HOOK(DrawPrimitiveUP, baseU, DrawU, "GFX_UP") HOOK(Present, basePr, Pres, "GFX_PR")
#ifndef NOAO
    /* При A → B → A структуры целей уже выделены. Регистрируем их снова, иначе
       следующий модуль не увидит ресурсы A и не сможет освободить их до Reset. */
    { const struct { const char *key; AoR *r; } pass[] = {
        { "GFX_AO", aoR }, { "GFX_LT", ltR }, { "GFX_PN", pnR }, { "GFX_TA", taR }, { "GFX_GI", giR },
        { "GFX_CS", 0 }, { "GFX_CX", cxR }, { "GFX_CG", cgR }, { "GFX_SK", skR },
        { "GFX_DF", 0 }, /* только освободить цели старой наводки при смене модуля до Reset */
        { "GFX_SM", smR }
    };
    for (UINT j = 0; j < sizeof pass/sizeof *pass; j++) {
        const char *name = pass[j].key;
        if (GetEnvironmentVariableA(name, e, 16) == 8) {
            DWORD v = 0; for (i = 0; i < 8; i++) v = v << 4 | (e[i] <= '9' ? e[i] - '0' : e[i] - 'a' + 10);
            AoR *a = (AoR *)v; if (a->magic == 0x314F4147 && a->dev == d) aoFree(a);
            SetEnvironmentVariableA(name, 0);
        }
        if (pass[j].r) { aoFree(pass[j].r); pass[j].r->dev = d; envPut(name, pass[j].r); }
    }
    aoForget(); }
    HOOK(DrawPrimitive, baseDP, DrawP, "GFX_DP") HOOK(StretchRect, baseSR, SRect, "GFX_SR") HOOK(Reset, baseRs, Rset, "GFX_RS")
#endif
    if (HOLDV) queries(d); fadeInit(); base0 = base; base = fadeDraw;
    VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &o); *slot = Draw; VirtualProtect(slot, 4, o, &o);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) { int n = GetModuleFileNameA(h, dir, MAX_PATH); while (n && dir[n-1] != '\\') n--; dir[n] = 0; } return TRUE; }
