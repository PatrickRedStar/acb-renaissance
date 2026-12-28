/* Бочки, ящики, горшки с растениями, мешки и верёвки у стен, на стенах фонари, бельё и плющ. Только рисование: столкновений нет.
   Стену, пол и двери берём из неподвижных сеток, которые игра рисует рядом. Рисуем один раз за кадр вслед за
   первым подходящим камнем, его же парой шейдеров: свет, тени и туман считает игра. Уличное включает только ACB_PROPS=1, фонари ACB_LANTERNS=1, ткань через карниз ACB_CLOTH=1, а ACB_HANGING=0 выключает всё висящее. */
#ifndef PROPS_D9_H
#define PROPS_D9_H
#include "props_keys.h"
#include "props_mesh.h"
#include "props_place.h"
#include "props_hang.h"
#include "props_code.h"
enum { PR_MESHES = 4096, PR_FACES = 160000, PR_NEAR = PR_NEAR_FACES, PR_ACTIVE = 96, PR_CALLS = 192, PR_TRIED = 16384, PR_READS = 3, PR_LOAD = 4000, PR_SAID = 24, PR_TEX = 20 };
enum { PR_XBLEND, PR_XLOW, PR_XDECL, PR_XPOOL, PR_XLOCK, PR_XSKIN, PR_XKINDS };      /* почему сетка не прочитана */
enum { PR_WLATE, PR_WSETTLE, PR_WCROWD, PR_WNONE, PR_WHIGH, PR_WKINDS };      /* почему место ещё не проверялось: сетки идут, соседняя свежая, тесно; под ним нет земли, стена начинается выше неё */
#define PR_KEEP 26.f      /* треугольники дальше от камеры не храним */
#define PR_PUT 21.f       /* новые предметы ставим не дальше */
#define PR_FAR 40.f       /* к этому расстоянию предмет ушёл в землю */
#define PR_LOD 12.f
#define PR_UP 9.f         /* выше камеры на столько читаем стены */
#define PR_BUDGET (MS*3/10)     /* поиск мест за кадр, тактов: 0,3 мс */
#define PR_SETTLE 45      /* кадров без новых сеток рядом, прежде чем решать */
typedef struct { DWORD id; int seen, born, read, st, at, n, clipped, need, flag; float cam[3], lo[3], hi[3], all[6], full[6], had[6]; } PrRec;      /* st: 0 ждёт, 1 прочитана, 2 не годится. all — вся сетка, full — где её треугольники есть все: низ x y z, верх x y z */
typedef struct { IDirect3DVertexBuffer9 *v; IDirect3DIndexBuffer9 *i; int nv, nt, solid; } PrGpu;
typedef struct { PrSpot spot; PrSlot slot; int used, check, dead, close; float fade, dist; PrGpu own; int fate; unsigned sig; float foot; } PrItem;      /* check: с какого кадра перепроверить; fate: место стало другим, убрать, когда отвернутся */
static struct {
    int init, on, hang, lamps, cloths, error, nf, late, full, frame, mesh, face, count, nohost, hostF, drawn, tris, lap[3], reads, evals, put, tex, us, tinted, calls, hung, hungDrawn, nsh, shF, shLost, shCalls;
    float cam[3], amb[24], spread, night, shP[16], shW[12]; int ambient, ambF;
    int why[2][PR_REASONS], wait[2][PR_WKINDS], skip[PR_XKINDS], got, packs, lost, said, probes, load, readUs, blind, nLive, nSoil; float keep;
    PrFace *f;
    IDirect3DVertexShader9 *vs; IDirect3DPixelShader9 *ps[2];      /* пятно тени, стекло фонаря */
    IDirect3DPixelShader9 *wall[2]; int best, low, want, held, room, seenF, seek, seekF, tries, by[4], lack, smpOn; DWORD smp[2][5];      /* шейдер стены без солнца и с ним; кто ведёт кадр, см. prRank */
    IDirect3DTexture9 *t[PR_TEX];
    PrGpu g[PR_DRAPE][2];
} pr;
static PrRec prRec[PR_MESHES]; static PrItem prItem[PR_ACTIVE]; static struct { unsigned key; int until; } prTried[PR_TRIED]; static V prSh[6*PR_ACTIVE];
/* Что решено о месте для висящего. st: 0 не знаем, 1 нельзя, 2 можно, соседи не спрошены, 3 стоит, 4 уступило. at: кадр, чьи сетки учтены. */
typedef struct { unsigned key, h; int st, at, seen; float x[2], n[2], z; PrSpot spot; } PrNode; enum { PR_NODES = 4096, PR_DEEP = 12 }; static PrNode prNode[PR_NODES];
static struct { PrSlot s; float z; int rec, face, got, packs; unsigned sig; } prGoal[PR_DEEP]; static int prGoals, prRoot, prAt;      /* чьё решение ищем и чьи нужны для него; prRoot: предмет или -1 */
static int prCell[1024]; static int *prCellOf(int x, int y) { return &prCell[((unsigned)x*73856093u ^ (unsigned)y*19349663u) >> 4 & 1023]; }      /* кадр последней прочитанной сетки в квадрате 8 м */
/* рельеф и цвет: доски, ящик, глина, ткань, рельеф верёвки, листва, цвет верёвки, железо, плющ. */
static const DWORD prTex[PR_TEX] = { 0x4e8ba9eau, 0x22ed1b1du, 0x59f46c5fu, 0x2ad49864u, 0x60ce713bu, 0x9fa29af2u, 0x1bb4e1c3u, 0x570e5e63u, 0x3c525312u, 0xb702a80cu, 0x5309fd24u, 0x0973bfdcu, 0x8480020eu, 0xaa762694u, 0xa2398d5fu, 0xd4c240b2u, 0x11c86c9cu, 0x75edb025u, 0xf7ea57beu, 0x401fef72u };
static const BYTE prMat[PR_ALL][4] = { { 0, 1, 6, 9 }, { 2, 3, 16, 17 }, { 4, 5, 6, 9 }, { 14, 15, 6, 9 }, { 8, 10, 6, 9 }, { 18, 19, 6, 9 }, { 4, 5, 6, 9 }, { 0, 1, 6, 9 }, { 11, 12, 11, 12 }, { 11, 12, 6, 7 }, { 6, 7, 6, 7 }, { 6, 13, 6, 13 } };      /* рельеф и цвет закрытой части, потом остальной: листва, стекло, ткань */
static int prIn(const DWORD *t, int n, DWORD k) { int a = 0, b = n - 1; while (a <= b) { int m = (a + b)/2; if (t[m] == k) return 1; if (t[m] < k) a = m + 1; else b = m - 1; } return 0; }
#define PR_IN(t, k) prIn(t, sizeof t/sizeof *t, k)
static void prLoadEnd(void);
static void prForget(int all); static void prRelease(void) {
    prLoadEnd(); prForget(1);
    if (pr.f) HeapFree(GetProcessHeap(), 0, pr.f);
    DROP(pr.vs); DROP(pr.wall[0]); DROP(pr.wall[1]); DROP(pr.ps[0]); DROP(pr.ps[1]); for (int i = 0; i < PR_TEX; i++) DROP(pr.t[i]);
    for (int i = 0; i < PR_ACTIVE; i++) { DROP(prItem[i].own.v); DROP(prItem[i].own.i); }
    for (int k = 0; k < PR_DRAPE; k++) for (int j = 0; j < 2; j++) { DROP(pr.g[k][j].v); DROP(pr.g[k][j].i); }
    memset(&pr, 0, sizeof pr); memset(prRec, 0, sizeof prRec); memset(prItem, 0, sizeof prItem); memset(prTried, 0, sizeof prTried); memset(prNode, 0, sizeof prNode); memset(prCell, 0, sizeof prCell); prGoals = 0;
}
static int prOn(void) {
    if (!pr.init) { char e[4]; DWORD n = GetEnvironmentVariableA("ACB_PROPS", e, sizeof e); pr.init = 1; pr.on = n == 1 && e[0] == '1';   /* street items stay off unless asked for: the owner walks through them, they cannot be made solid */ n = GetEnvironmentVariableA("ACB_HANGING", e, sizeof e); pr.hang = !(n == 1 && e[0] == '0'); n = GetEnvironmentVariableA("ACB_LANTERNS", e, sizeof e); pr.lamps = n == 1 && e[0] == '1'; n = GetEnvironmentVariableA("ACB_CLOTH", e, sizeof e); pr.cloths = n == 1 && e[0] == '1'; pr.keep = PR_KEEP; pr.late = pr.hostF = pr.full = pr.shF = pr.seenF = pr.seekF = -9999; pr.want = 3; Log("PROPS on=%d", pr.on); Log("HANGING on=%d lanterns=%d cloth=%d", pr.hang, pr.lamps, pr.cloths); }
    return (pr.on || pr.hang) && !pr.error;
}
static int prFar(const PrFace *f, const float *cam, float R) { for (int k = 0; k < 2; k++) if (prMax3(f->p[k], f->p[3+k], f->p[6+k]) < cam[k] - R || prMin3(f->p[k], f->p[3+k], f->p[6+k]) > cam[k] + R) return 1; return 0; }
static void prBounds(PrRec *e, const float *p) { for (int k = 0; k < 9; k++) { if (p[k] < e->all[k%3]) e->all[k%3] = p[k]; if (p[k] > e->all[3+k%3]) e->all[3+k%3] = p[k]; } }
static void prBegin(PrRec *e, const float *cam) { memcpy(e->cam, cam, 12); e->clipped = e->need = 0; memcpy(e->had, e->full, sizeof e->had); for (int k = 0; k < 3; k++) { e->lo[k] = e->all[k] = 1e9f; e->hi[k] = e->all[3+k] = -1e9f; e->full[k] = cam[k] - (k < 2 ? pr.keep : 14); e->full[3+k] = cam[k] + (k < 2 ? pr.keep : PR_UP); } }
/* Новая сетка рядом: решения вокруг неё устарели, предметы перепроверить. */
static void prDone(PrRec *e) {
    const float *h = e->had, *f = e->full; int tall = h[2] <= (f[2] > e->all[2] ? f[2] : e->all[2]) && h[5] >= (f[5] < e->all[5] ? f[5] : e->all[5]);      /* по высоте прошлое чтение было не беднее */
    if (!e->n) return; for (int y = fl(e->lo[1]/8); y <= fl(e->hi[1]/8); y++) for (int x = fl(e->lo[0]/8); x <= fl(e->hi[0]/8); x++) { int same = tall && x*8 >= h[0] && x*8 + 8 <= h[3] && y*8 >= h[1] && y*8 + 8 <= h[4]; if (!same) *prCellOf(x, y) = frameNo; }      /* там, где сетка уже была целиком, ничего не изменилось */
    for (int i = 0; i < PR_ACTIVE; i++) { PrItem *q = &prItem[i]; float R = 2.5f; if (q->used && q->spot.kind >= PR_KINDS) { for (int j = 0, x = fl(q->slot.x[0]/8), y = fl(q->slot.x[1]/8); j < 9; j++) if (*prCellOf(x + j%3 - 1, y + j/3 - 1) == frameNo) q->check = 1; } else if (q->used && q->spot.p[0] > e->lo[0] - R && q->spot.p[0] < e->hi[0] + R && q->spot.p[1] > e->lo[1] - R && q->spot.p[1] < e->hi[1] + R) q->check = 1; } }
/* Обрезанную камерой сетку перечитываем, когда камера ушла на 8 м, на 2 м по высоте или когда её ждёт решение. */
static int prAgain(const PrRec *e, const float *c) { float x = c[0] - e->cam[0], y = c[1] - e->cam[1], z = c[2] - e->cam[2]; return e->clipped && (e->need || x*x + y*y + 16*z*z >= 64); }
/* Перечитанные и забытые сетки оставляют дыры, далёкие треугольники уже не нужны: сдвигаем живое к началу. */
static void prSqueeze(const float *cam) {
    static short o[PR_MESHES]; int n = 0; for (int i = 0; i < PR_MESHES; i++) if (prRec[i].st == 1 && prRec[i].n) o[n++] = (short)i;
    for (int g = n/2; g; g /= 2) for (int i = g; i < n; i++) { short x = o[i]; int j = i; for (; j >= g && prRec[o[j-g]].at > prRec[x].at; j -= g) o[j] = o[j-g]; o[j] = x; }
    int to = 0; for (int i = 0; i < n; i++) { PrRec *e = &prRec[o[i]]; int at = to, far_ = 0; for (int k = e->at; k < e->at + e->n; k++) if (prFar(pr.f + k, cam, pr.keep)) { e->clipped = 1; far_ = 1; } else { if (to != k) pr.f[to] = pr.f[k]; to++; } e->at = at; e->n = to - at; for (int k = 0; far_ && k < 2; k++) { if (e->full[k] < cam[k] - pr.keep) e->full[k] = cam[k] - pr.keep; if (e->full[3+k] > cam[k] + pr.keep) e->full[3+k] = cam[k] + pr.keep; } if (!e->n) e->st = 0; }
    pr.nf = to; pr.mesh = pr.face = 0; pr.packs++; }
/* У движущейся сетки каждый кадр новый номер. Прочитанное вытесняем последним, иначе вскоре после поворота камеры пропадает земля за спиной. */
static int prUs(unsigned long long t0) { return (int)((float)(unsigned)((tsc() - t0) >> 8)*256/4700); }
static void prLap(int i, unsigned long long *t);
static int prWorth(const PrRec *e) { return e->seen + (e->st == 1 && e->n ? 7200 : e->st ? 2400 : 0); }
/* Отвергнутая сетка, похожая на землю: одна строка на карту. flat — доля плоской площади у ног в процентах, -1 — положение прочитать нельзя. */
static void prRefused(int why, const DWORD *k, const int *form, UINT n, int flat, const float *at) {
    static DWORD said[PR_SAID]; static int blind; DWORD h = (k[0] ^ k[1]*31u ^ k[2]*961u ^ (DWORD)why*7919u) | 1; for (int i = 0; i < pr.said; i++) if (said[i] == h) return; if (pr.said == PR_SAID || (flat < 0 && ++blind > 8)) return; said[pr.said++] = h;
    Log("PROPS refused why=%d flat=%d keys=%x %x %x %x tris=%d pos_type=%d stream=%d nor_type=%d at=%d %d %d", why, flat, k[0], k[1], k[2], k[3], n, form[0], form[1], form[2], (int)at[0], (int)at[1], (int)at[2]); }
/* Неподвижная сетка рядом с камерой -> треугольники мира. Проверки те же, что у coverNote. */
static void prNote(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    if (((frameNo ^ (s/3 + n + nv)) & 3) || n < 2 || nv < 3 || nv > 20000 || !prOn()) return;
    IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return; IDirect3DVertexBuffer9_Release(vb);
    float W[12], cam[4]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3)) return;
    DWORD h = (DWORD)vb*31 ^ s*40503u ^ (DWORD)b*7919u ^ n; for (int i = 0; i < 12; i++) h = (h ^ *(DWORD *)&W[i])*16777619u; h |= 1;
    PrRec *e = 0; for (int i = 0; i < 12; i++) { PrRec *q = &prRec[((h >> 8) + i) & (PR_MESHES - 1)]; if (q->id == h) { e = q; break; } if (!e || prWorth(q) < prWorth(e)) e = q; }
    if (e->id != h) { if (e->id && e->seen >= frameNo - 8) return; if (e->st == 1 && e->n) pr.lost++; memset(e, 0, sizeof *e); e->id = h; e->born = e->seen = frameNo; return; }
    e->seen = frameNo; if (e->st == 2 || frameNo - e->born < 24) return;
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 12, cam, 1)) return;
    if (e->st == 1 && !prAgain(e, cam)) return;
    if (!inMain(d)) return;
    if (pr.frame != frameNo) { pr.frame = frameNo; pr.reads = pr.load = 0; } if (pr.reads >= PR_READS || (pr.reads && pr.load + (int)n > PR_LOAD)) { pr.late = frameNo; return; }
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; DWORD used = samples(ps); IDirect3DPixelShader9_Release(ps);
    DWORD at = 0, bl = 0, zw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHATESTENABLE, &at); IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw);
    DWORD key[4] = {0}; int flag = 0, low = 0, why = -1, form[3] = { -1, -1, -1 }; for (int i = 0; i < 4; i++) if (used >> i & 1) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD k = HdKey(x); IDirect3DBaseTexture9_Release(x); if (!k) continue; key[i] = k; if (PR_IN(PR_GROUND, k)) flag |= PR_FGROUND; if (PR_IN(PR_DOOR, k)) flag |= PR_FDOOR; if (PR_IN(PR_WINDOW, k)) flag |= PR_FWINDOW; low |= PR_IN(PR_LOW, k); }
    if (low) { pr.skip[PR_XLOW]++; e->st = 2; return; }      /* грубая копия дома стоит не там, где настоящая стена */
    if ((bl || !zw || (at && n > 3000)) && !(flag & PR_FGROUND)) why = PR_XBLEND;      /* кроны деревьев не мешают, а места займут много. Земля нужна и полупрозрачная */
    int pos = -1, nor = -1; { D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1]; UINT m = MAXD3DDECLLENGTH + 1; IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return; HRESULT r = IDirect3DVertexDeclaration9_GetDeclaration(dc, el, &m); IDirect3DVertexDeclaration9_Release(dc); if (r) return;
        for (UINT i = 0; i < m && el[i].Stream != 0xFF; i++) { if (el[i].Usage == D3DDECLUSAGE_BLENDINDICES || el[i].Usage == D3DDECLUSAGE_BLENDWEIGHT) { pr.skip[PR_XSKIN]++; e->st = 2; return; } if (!el[i].UsageIndex && el[i].Usage == D3DDECLUSAGE_POSITION) { form[0] = el[i].Type; form[1] = el[i].Stream; } if (!el[i].UsageIndex && el[i].Usage == D3DDECLUSAGE_NORMAL) form[2] = el[i].Type; if (el[i].Stream || el[i].UsageIndex) continue; if (el[i].Usage == D3DDECLUSAGE_POSITION && el[i].Type == D3DDECLTYPE_SHORT4) pos = el[i].Offset; if (el[i].Usage == D3DDECLUSAGE_NORMAL && el[i].Type == D3DDECLTYPE_UBYTE4) nor = el[i].Offset; } }
    IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; D3DVERTEXBUFFER_DESC vd = {0}; D3DINDEXBUFFER_DESC xd = {0}; IDirect3DVertexBuffer9_GetDesc(vb, &vd); IDirect3DIndexBuffer9_GetDesc(ib, &xd);
    int first = b + (int)mi, ok = pos >= 0 && nor >= 0 && first >= 0 && (UINT)pos + 8 <= st && (UINT)nor + 4 <= st && vd.Pool == D3DPOOL_MANAGED && xd.Pool == D3DPOOL_MANAGED && xd.Format == D3DFMT_INDEX16 && vbFits(vb, of + first*st, nv*st) && s*2 <= xd.Size && n*6 <= xd.Size - s*2;
    if (!ok && why < 0) why = pos < 0 || nor < 0 ? PR_XDECL : PR_XPOOL; if (why >= 0) { pr.skip[why]++; e->st = 2; }
    if (!ok) { float o[3] = { W[3], W[7], W[11] }; if (why != PR_XBLEND) prRefused(why, key, form, n, -1, o); IDirect3DIndexBuffer9_Release(ib); return; }
    if (why >= 0 && (pr.said == PR_SAID || n > 3000 || ++pr.probes > 600 || pr.nf + (int)n > PR_FACES)) { IDirect3DIndexBuffer9_Release(ib); return; }      /* отвергнутую читаем один раз, только ради журнала */
    if (!pr.f && !(pr.f = HeapAlloc(GetProcessHeap(), 0, PR_FACES*sizeof *pr.f))) { IDirect3DIndexBuffer9_Release(ib); pr.error = 1; Log("PROPS no memory"); return; }
    BYTE *a; WORD *x; if (IDirect3DVertexBuffer9_Lock(vb, of + first*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { pr.skip[PR_XLOCK]++; IDirect3DIndexBuffer9_Release(ib); return; }
    if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { pr.skip[PR_XLOCK]++; IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); return; }
    unsigned long long t0 = tsc(); pr.reads++; pr.load += n; pr.got += why < 0; e->st = 1; e->read = frameNo; e->flag = flag; e->at = pr.nf; prBegin(e, cam);
    int over = 0; for (UINT i = 0; i < n; i++) { if (pr.nf == PR_FACES) { over = 1; break; } PrFace *f = pr.f + pr.nf; float vn[3] = {0}, u[3], v[3]; int in = 1;
        for (int k = 0; k < 3; k++) { UINT j = x[3*i+k] - mi; if (j >= nv) { in = 0; break; } short *q = (short *)(a + j*st + pos); float m = ab(q[3]*3.81481e-6f), l[3] = { q[0]*m, q[1]*m, q[2]*m }, c[3]; wpos(W, l, f->p + 3*k); unit(*(DWORD *)(a + j*st + nor), c); for (int z = 0; z < 3; z++) vn[z] += W[4*z]*c[0] + W[4*z+1]*c[1] + W[4*z+2]*c[2]; } if (!in) continue;
        prBounds(e, f->p); int out = prMin3(f->p[2], f->p[5], f->p[8]) > cam[2] + PR_UP || prMax3(f->p[2], f->p[5], f->p[8]) < cam[2] - 14; if (out || prFar(f, cam, pr.keep)) { e->clipped = 1; continue; }
        for (int k = 0; k < 3; k++) { u[k] = f->p[3+k] - f->p[k]; v[k] = f->p[6+k] - f->p[k]; } prCross(f->n, u, v); if (!prUnit(f->n)) continue; if (prDot(f->n, vn) < 0) for (int k = 0; k < 3; k++) f->n[k] = -f->n[k];
        f->flag = flag; for (int k = 0; k < 9; k++) { if (f->p[k] < e->lo[k%3]) e->lo[k%3] = f->p[k]; if (f->p[k] > e->hi[k%3]) e->hi[k%3] = f->p[k]; } pr.nf++; }
    IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); e->n = pr.nf - e->at; { int u = prUs(t0); if (u > pr.readUs) pr.readUs = u; }
    if (why >= 0) { float all = 0, flat = 0, u[3], v[3], c[3]; for (int i = e->at; i < pr.nf; i++) { const PrFace *f = pr.f + i; for (int k = 0; k < 3; k++) { u[k] = f->p[3+k] - f->p[k]; v[k] = f->p[6+k] - f->p[k]; } prCross(c, u, v); float s = sq(prDot(c, c)); all += s; if (ab(f->n[2]) > .9f && f->p[2] < cam[2] && f->p[2] > cam[2] - 4) flat += s; }
        if (all > 2 && flat > .6f*all) { float o[3] = { pr.f[e->at].p[0], pr.f[e->at].p[1], pr.f[e->at].p[2] }; prRefused(why, key, form, n, (int)(100*flat/all), o); } pr.nf = e->at; e->n = 0; e->st = 2; return; }
    if (over) { e->st = 0; e->n = 0; memset(e->full, 0, sizeof e->full); pr.nf = e->at; pr.late = frameNo; prSqueeze(cam); if (pr.nf > PR_FACES*4/5) { if (pr.keep > 15) pr.keep *= .85f; prSqueeze(cam); pr.full = frameNo; Log("PROPS faces full frame=%d keep_cm=%d left=%d", frameNo, (int)(pr.keep*100), pr.nf); } return; }
    if (pr.keep < PR_KEEP && pr.nf < PR_FACES/2 && frameNo - pr.full > 600) { pr.keep *= 1.15f; if (pr.keep > PR_KEEP) pr.keep = PR_KEEP; pr.full = frameNo; }
    prDone(e);
}
/* Живые сетки и среди них земля, один раз за кадр: таблица большая, а искать приходится десятки раз. */
static short prLive[PR_MESHES], prSoil[PR_MESHES], prCut[PR_MESHES]; static int prCuts; static unsigned prSig;      /* prSig — какие сетки в prLive: сменились — места в нём уже не те, отбор заново */
static void prList(void) { pr.nLive = pr.nSoil = prCuts = 0; prSig = 0; for (int i = 0; i < PR_MESHES; i++) { if (prRec[i].st == 1 && prRec[i].clipped) prCut[prCuts++] = (short)i; if (prRec[i].st == 1 && prRec[i].n) { prLive[pr.nLive++] = (short)i; prSig = prSig*31 + (unsigned)i + 1; if (prRec[i].flag & PR_FGROUND) prSoil[pr.nSoil++] = (short)i; } } }
/* Земля под местом: высота самой верхней не глубже drop под верхом треугольника, иначе -1e9. */
static void prFoot(const PrFace *f, const PrSlot *s, float out, float drop, float *z) { float a[3] = { s->x[0] + s->n[0]*out, s->x[1] + s->n[1]*out, s->top }, d;
    if (prMax3(f->p[0], f->p[3], f->p[6]) < a[0] || prMin3(f->p[0], f->p[3], f->p[6]) > a[0] || prMax3(f->p[1], f->p[4], f->p[7]) < a[1] || prMin3(f->p[1], f->p[4], f->p[7]) > a[1]) return; if (prRay(f, 1, a, prDown, drop, &d) >= 0 && s->top - d > *z) *z = s->top - d; }
/* Земля под местом: 0 есть, иначе причина. Дёшево, потому что смотрит только земляные сетки: внутренние стены и верхние этажи не занимают полную проверку. */
static int prGround(const PrSlot *s, int hung, float *z) {
    float at[3] = { -1e9f, -1e9f, -1e9f }, deep; *z = -1e9f; for (int i = 0; i < pr.nSoil; i++) { const PrRec *e = &prRec[prSoil[i]]; if (frameNo - e->seen > 1200 || e->hi[0] < s->x[0] - 1.7f || e->lo[0] > s->x[0] + 1.7f || e->hi[1] < s->x[1] - 1.7f || e->lo[1] > s->x[1] + 1.7f) continue;
        for (int j = e->at; j < e->at + e->n; j++) if (pr.f[j].n[2] > .9f) for (int k = 0; k < 3; k++) prFoot(pr.f + j, s, prOut[k], 14, at + k); }
    deep = at[0] > -1e8f ? at[0] : at[1] > -1e8f ? at[1] : at[2];
    if (deep < -1e8f) return PR_WNONE; if (!hung && deep < s->bottom - PR_SEED) return PR_WHIGH; *z = deep; return 0; }
static V prV[PR_MAXV]; static WORD prI[3*PR_MAXT]; static float prN[PR_MAXV][3];
static void prFill(Dev *d, PrGpu *g, const PrMesh *m) {
    void *p; DROP(g->v); DROP(g->i); g->v = 0; g->i = 0; g->nv = m->nv; g->nt = m->nt; g->solid = m->solid; int bad_ = IDirect3DDevice9_CreateVertexBuffer(d, m->nv*sizeof(V), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &g->v, 0) || IDirect3DDevice9_CreateIndexBuffer(d, m->nt*6, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &g->i, 0);
    if (!bad_ && !(bad_ = IDirect3DVertexBuffer9_Lock(g->v, 0, 0, &p, 0) != 0)) { memcpy(p, m->v, m->nv*sizeof(V)); IDirect3DVertexBuffer9_Unlock(g->v); } if (!bad_ && !(bad_ = IDirect3DIndexBuffer9_Lock(g->i, 0, 0, &p, 0) != 0)) { memcpy(p, m->i, m->nt*6); IDirect3DIndexBuffer9_Unlock(g->i); }
    if (bad_) { pr.error = 1; Log("PROPS off: buffers"); } }
static float prWide(int kind) { return kind < PR_KINDS ? prSize[kind].r : prHung[kind - PR_KINDS].s; }
/* Одно место проверяется сколько угодно кадров: отбор треугольников, потом поиск. Отобранное лежит в своей копии, поэтому чтение новых сеток ему не мешает. */
static struct { int on, hung, item, at, rec, face, n, got, packs, search, born, snap; unsigned sig; float foot, foot0; PrSlot slot, src; } prJob;      /* src и foot0: место до привязки к стене, по нему перепроверяем */ static PrFace prClose[PR_NEAR];
static void prStart(const PrSlot *s, int hung, float foot, int item, int at) { memset(&prJob, 0, sizeof prJob); prJob.on = 1; prJob.hung = hung; prJob.item = item; prJob.at = at; prJob.got = pr.got; prJob.packs = pr.packs; prJob.sig = prSig; prJob.foot = prJob.foot0 = foot; prJob.slot = prJob.src = *s; prFrom = prCol = 0; }
/* Всё в коробке у стены. PR_MORE — не успели, меньше нуля — решать нельзя, причина. */
static int prGather(void) {
    const float *x = prJob.slot.x, z = prJob.foot; if (frameNo - pr.late < 20) return -1 - PR_WLATE; if (prJob.got != pr.got || prJob.packs != pr.packs || prJob.sig != prSig) { PrSlot s = prJob.src; prStart(&s, prJob.hung, prJob.foot0, prJob.item, prJob.at); }      /* память сдвинулась: отбор заново */
    if (!prJob.rec && !prJob.face) { float R = 4.2f, up = prJob.hung && prHungKind(&prJob.slot) == PR_IVY ? 4.6f : 7.9f, lo[3] = { x[0] - R, x[1] - R, z - .3f }, hi[3] = { x[0] + R, x[1] + R, z + up };      /* сетка обрезана камерой у самого места: ждём, пока её перечитают ближе */
        int part = 0; for (int i = 0; prJob.hung && i < prCuts; i++) { PrRec *e = &prRec[prCut[i]]; int in = 1, whole = 1; for (int k = 0; k < 3; k++) { in &= e->all[k] < hi[k] && e->all[3+k] > lo[k]; whole &= (lo[k] > e->all[k] ? lo[k] : e->all[k]) >= e->full[k] && (hi[k] < e->all[3+k] ? hi[k] : e->all[3+k]) <= e->full[3+k]; } if (in && !whole) { int near_ = 1; for (int k = 0; k < 3; k++) near_ &= lo[k] >= pr.cam[k] - (k < 2 ? pr.keep : 14) && hi[k] <= pr.cam[k] + (k < 2 ? pr.keep : PR_UP); e->need |= near_; part = 1; } } if (part) return -1 - PR_WLATE; }
    for (; prJob.rec < pr.nLive; prJob.rec++, prJob.face = 0) { const PrRec *e = &prRec[prLive[prJob.rec]]; if (e->hi[0] < x[0] - 4.2f || e->lo[0] > x[0] + 4.2f || e->hi[1] < x[1] - 4.2f || e->lo[1] > x[1] + 4.2f || e->lo[2] > z + 7.9f) continue; if (frameNo - e->read < PR_SETTLE) return -1 - PR_WSETTLE;
        for (; prJob.face < e->n; prJob.face++) { if ((prJob.face & 255) == 255 && prLate()) { if (prJob.face != prJob.search) { prJob.search = prJob.face; return PR_MORE; } } const PrFace *f = pr.f + e->at + prJob.face; if (!prPick(f, &prJob.slot, z, prJob.hung)) continue; if (prJob.n == PR_NEAR) return -1 - PR_WCROWD; PrFace *g = &prClose[prJob.n]; *g = *f; prReach(g, &prJob.slot, prSpan[prJob.n++]);
            if (g->flag & PR_FDOOR && (ab(g->n[2]) > .3f || prMax3(g->p[2], g->p[5], g->p[8]) < z + 1.6f || prMin3(g->p[2], g->p[5], g->p[8]) > z + 1.25f)) g->flag &= ~PR_FDOOR; } }      /* на карте двери есть и камень цоколя, он тянется вдоль всего дома. Сама дверь высокая и начинается у земли */
    return PR_OK; }
/* Все ли карты вида загружены. Без карты не ставим только его. */
static int prHas(int kind) { for (int i = 0; i < 4; i++) if (!pr.t[prMat[kind][i]]) return 0; return 1; }
static int prPut(PrSpot spot) {      /* только уличное */
    PrSlot z = prJob.slot; int at = prJob.at; if (!prHas(spot.kind)) { prTried[at].until = frameNo + 3600; return 0; }
            PrItem *o = 0, *lost[PR_ACTIVE]; int nl = 0, wins = 1; for (int j = 0; j < PR_ACTIVE; j++) { PrItem *q = &prItem[j]; if (!q->used) { if (!o) o = q; continue; } if (q->dead || q->spot.kind >= PR_KINDS) continue; float x = q->spot.p[0] - spot.p[0], y = q->spot.p[1] - spot.p[1], w = prWide(q->spot.kind) + prWide(spot.kind); if (x*x + y*y >= w*w || ab(q->spot.p[2] - spot.p[2]) >= 1) continue; lost[nl++] = q; wins &= z.h < q->slot.h; }
            if (!wins) { prTried[at].until = frameNo + 300; return 0; } if (o) for (int j = 0; j < nl; j++) lost[j]->dead = 1;      /* проигравший тает, пока победитель проявляется */      /* спор двух мест решает их номер, а не порядок обхода */
            if (!o) return 0; memset(o, 0, sizeof *o); o->used = 1; o->spot = spot; o->slot = z; pr.count++; if (pr.put++ < 300) { static const char *N[PR_KINDS] = { "barrel", "crate", "plant", "sack", "rope", "basket", "jug", "boards" }; float x = spot.p[0] - pr.cam[0], y = spot.p[1] - pr.cam[1]; Log("PROPS item=%s at_cm=%d %d %d away_cm=%d", N[spot.kind], (int)(spot.p[0]*100), (int)(spot.p[1]*100), (int)(spot.p[2]*100), (int)(100*sq(x*x + y*y))); } return 1; }
/* Фонарей без ACB_LANTERNS=1 нет: на пути подъёма они похожи на опору. Их места пустуют, остальное стоит там же. */
static int prAllowed(const PrSlot *s) { int k = prHungKind(s); return k == PR_LANTERN && !pr.lamps ? -1 : k; }
/* Видит ли игра это место: она рисует, а значит и отдаёт нам, только сетки в кадре. more — запас в метрах. */
static int prSeesBy(const float *c, const float *p, float more) { float v[3]; for (int j = 0; j < 3; j++) v[j] = c[4*j]*p[0] + c[4*j+1]*p[1] + c[4*j+2]*p[2] + c[4*j+3]; return v[2] > -more && ab(v[0]) < v[2] + 3*more && ab(v[1]) < v[2] + 3*more; }
static int prSees(const float *p, float more) { return frameNo - cmF <= 1 && prSeesBy(cmW, p, more); }
/* Место у стены в кадре уже 45 кадров: всё, что игра у него рисует, прочитано. Камеру помним раз в 15 кадров. */
static float prEyes[4][12]; static int prEyeF[4];
static void prLook(void) { int i = frameNo/15 & 3; if (frameNo - cmF > 1 || frameNo/15 == prEyeF[i]) return; prEyeF[i] = frameNo/15; memcpy(prEyes[i], cmW, sizeof cmW); }
static int prShown(const PrSlot *s, float z) { for (int e = -1; e < 2; e += 2) { float p[3] = { s->x[0] - s->n[1]*.8f*e, s->x[1] + s->n[0]*.8f*e, z + 1.8f }; if (!prSees(p, 0)) return 0; for (int i = 0; i < 4; i++) if (prEyeF[i] < frameNo/15 - 3 || !prSeesBy(prEyes[i], p, 0)) return 0; } return 1; }
static PrNode *prNodeOf(const PrSlot *s, float z) {
    unsigned key = prHash(s->h ^ (unsigned)fl(z*4 + .5f)*104729u) | 1; PrNode *n = 0; int hit = 0; for (int i = 0; i < 16; i++) { PrNode *q = &prNode[(key + (unsigned)i) & (PR_NODES - 1)]; if (q->key == key && ab(q->x[0] - s->x[0]) + ab(q->x[1] - s->x[1]) < .01f && q->n[0]*s->n[0] + q->n[1]*s->n[1] > .9999f) { n = q; hit = 1; break; } if (!n || q->seen < n->seen) n = q; }
    if (!hit) { memset(n, 0, sizeof *n); n->key = key; n->h = s->h; n->z = z; for (int k = 0; k < 2; k++) { n->x[k] = s->x[k]; n->n[k] = s->n[k]; } } n->seen = frameNo;
    if (n->st) for (int i = 0, x = fl(n->x[0]/8), y = fl(n->x[1]/8); i < 9; i++) if (*prCellOf(x + i%3 - 1, y + i/3 - 1) >= n->at) { n->st = 0; break; }
    return n; }
/* Земля под местом не должна зависеть от того, чей это треугольник: ищем её ещё раз с высоты человека. */
static int prSole(const PrSlot *s, float *z) { int r = prGround(s, 1, z); if (r) return r; PrSlot q = *s; q.top = *z + 2.5f; q.bottom = *z; return prGround(&q, 1, z); }
static int prFirst(const PrNode *a, const PrNode *b) { return a->h != b->h ? a->h < b->h : a->x[0] != b->x[0] ? a->x[0] < b->x[0] : a->x[1] != b->x[1] ? a->x[1] < b->x[1] : a->z < b->z; }
/* Мешают ли друг другу: одна сторона стены, рядом и на одной высоте. */
static int prCross2(const PrSpot *a, const float *n, const PrSpot *b, const float *m) {
    float x = a->p[0] - b->p[0], y = a->p[1] - b->p[1], w = a->kind == PR_LANTERN && b->kind == PR_LANTERN ? 6 : prWide(a->kind) + prWide(b->kind); return n[0]*m[0] + n[1]*m[1] > .7f && x*x + y*y < w*w && a->p[2] + prHung[a->kind - PR_KINDS].up > b->p[2] - prHung[b->kind - PR_KINDS].down && a->p[2] - prHung[a->kind - PR_KINDS].down < b->p[2] + prHung[b->kind - PR_KINDS].up; }
static int prSame(const PrSpot *a, const PrSpot *b) { return a->kind == b->kind && ab(a->p[0] - b->p[0]) + ab(a->p[1] - b->p[1]) + ab(a->p[2] - b->p[2]) < .003f; }
static void prPush(const PrSlot *s, float z) { if (prGoals < PR_DEEP) { prGoal[prGoals].s = *s; prGoal[prGoals].z = z; prGoal[prGoals].rec = -1; prGoals++; } }
/* Ответа пока нет: спросим позже. */
static void prDrop(int wait) { prGoals = 0; if (prRoot < 0) prTried[prAt].until = frameNo + wait; else prItem[prRoot].check = frameNo + wait; }
static void prAsk(const PrSlot *s, float z, int item, int at) { prGoals = 0; prRoot = item; prAt = at; prPush(s, z); }
/* Ставим решённое. Стоящее на глазах не трогаем: новое подождёт, пока от старого отвернутся. */
static void prHang(Dev *d, const PrMesh *m, const PrSpot *spot, unsigned sig) {
    PrItem *o = 0; int busy_ = 0; if (!prHas(spot->kind)) { prTried[prJob.at].until = frameNo + 3600; return; } for (int j = 0; j < PR_ACTIVE; j++) { PrItem *q = &prItem[j]; if (!q->used) { if (!o) o = q; continue; } if (q->spot.kind < PR_KINDS) continue; if (prSame(&q->spot, spot)) return; if (prCross2(&q->spot, q->slot.n, spot, prJob.slot.n)) q->fate = busy_ = 1; }
    if (busy_ || !o) { prTried[prJob.at].until = frameNo + 120; return; } memset(o, 0, sizeof *o); o->used = 1; o->spot = *spot; o->slot = prJob.src; o->sig = sig; o->foot = prJob.foot0; if (spot->kind >= PR_DRAPE) prFill(d, &o->own, m); pr.count++;
    if (pr.put++ < 300) { static const char *N[] = { "lantern", "line", "cloth", "ivy" }; float x = spot->p[0] - pr.cam[0], y = spot->p[1] - pr.cam[1]; Log("PROPS item=%s at_cm=%d %d %d away_cm=%d", N[spot->kind - PR_KINDS], (int)(spot->p[0]*100), (int)(spot->p[1]*100), (int)(spot->p[2]*100), (int)(100*sq(x*x + y*y))); } }
/* Конец проверки места: item -2 — для решения, -1 — ставим, иначе перепроверка стоящего. */
static void prHungDone(Dev *d, int r, const PrSpot *spot, const PrMesh *m) {
    int i = prJob.item; if (!r && spot->kind == PR_DRAPE && !pr.cloths) r = PR_CLIMB;      /* она всегда лежит на выступе, а за него хватаются */
    if (r < 0) { pr.wait[1][-1 - r]++; if (i == -2) prDrop(PR_SETTLE); else if (i < 0) prTried[prJob.at].until = frameNo + PR_SETTLE; else prItem[i].check = frameNo + PR_SETTLE; return; }
    if (i == -2) { pr.why[1][r]++; if (!prGoals) return; PrNode *n = prNodeOf(&prGoal[prGoals-1].s, prGoal[prGoals-1].z); n->st = r ? 1 : 2; n->at = prJob.born; if (!r) n->spot = *spot; return; }
    unsigned h = 2166136261u; if (!r && spot->kind >= PR_DRAPE) for (int k = 0; k < m->nv*(int)(sizeof(V)/4); k++) h = (h ^ ((const DWORD *)m->v)[k])*16777619u;
    if (i < 0) { if (!r) prHang(d, m, spot, h); return; }
    PrItem *q = &prItem[i]; if (!q->used) return; if (r || !prSame(&q->spot, spot) || h != q->sig) { q->fate = 1; pr.why[1][r]++; } else prAsk(&q->slot, q->foot, i, 0); }
/* Решение о месте. Спорящие места отвечают по старшинству номера, поэтому сперва решаем старших соседей, а показываем только окончательное. */
static void prThink(void) {
    while (prGoals) { int g = prGoals - 1; PrSlot *s = &prGoal[g].s; PrNode *N = prNodeOf(s, prGoal[g].z), me;
        if (!N->st) { if (!prShown(s, prGoal[g].z)) { pr.blind++; prDrop(15); return; } prStart(s, 1, prGoal[g].z, -2, 0); return; }
        if (N->st == 2) { me = *N; if (prGoal[g].rec < 0 || prGoal[g].got != pr.got || prGoal[g].packs != pr.packs || prGoal[g].sig != prSig) { prGoal[g].rec = prGoal[g].face = 0; prGoal[g].got = pr.got; prGoal[g].packs = pr.packs; prGoal[g].sig = prSig; } int lost = 0, more = 0;
            for (; !lost && !more && prGoal[g].rec < pr.nLive; prGoal[g].rec++, prGoal[g].face = 0) { const PrRec *e = &prRec[prLive[prGoal[g].rec]]; const float *c = me.spot.p; if (e->flag & (PR_FGROUND | PR_FWINDOW) || e->lo[0] > c[0] + 4 || e->hi[0] < c[0] - 4 || e->lo[1] > c[1] + 4 || e->hi[1] < c[1] - 4) continue;
                for (int step = 0; prGoal[g].face < e->n; prGoal[g].face++) { if (++step > 64 && prLate()) return; const PrFace *f = pr.f + e->at + prGoal[g].face; if (ab(f->n[2]) > .1f || f->n[0]*me.n[0] + f->n[1]*me.n[1] < .7f || prMin3(f->p[0], f->p[3], f->p[6]) > c[0] + 4 || prMax3(f->p[0], f->p[3], f->p[6]) < c[0] - 4 || prMin3(f->p[1], f->p[4], f->p[7]) > c[1] + 4 || prMax3(f->p[1], f->p[4], f->p[7]) < c[1] - 4) continue;
                    PrSlot t[40]; int m = prSlots(f, t, 40); for (int i = 0; i < m && !lost && !more; i++) { float z; if (t[i].h > me.h || ab(t[i].x[0] - c[0]) > 4 || ab(t[i].x[1] - c[1]) > 4 || prAllowed(t + i) < 0 || prSole(t + i, &z) || ab(z - me.z) > 6) continue; PrNode *R = prNodeOf(t + i, z); if (R == N || !prFirst(R, &me)) continue;
                        if (R->st == 1 || R->st == 4 || (R->st > 1 && R->h == me.h && prSame(&R->spot, &me.spot)) || (R->st > 1 && !prCross2(&R->spot, R->n, &me.spot, me.n))) continue; if (R->st == 3) lost = 1; else { more = prGoals; prPush(t + i, z); if (more == prGoals) more = 0; } }
                    if (lost || more) break; } if (lost || more) break; }
            if (more) continue; prNodeOf(s, prGoal[g].z)->st = lost ? 4 : 3; }
        if (--prGoals) continue; N = prNodeOf(s, prGoal[0].z); int st = N->st; for (int i = 0; i < PR_ACTIVE && prRoot < 0; i++) if (prItem[i].used && prItem[i].spot.kind >= PR_KINDS && !prItem[i].fate && prSame(&prItem[i].spot, &N->spot)) st = 4;      /* уже стоит */
        if (prRoot >= 0) { if (st != 3 && prItem[prRoot].used) prItem[prRoot].fate = 1; } else if (st == 3) prStart(s, 1, prGoal[0].z, -1, prAt); else prTried[prAt].until = frameNo + 300; return; } }
/* Шаг начатой проверки. */
static void prWork(Dev *d) {
    static PrSpot spot, main; static PrMesh mesh; int r = 0, hung = prJob.hung;
    if (prJob.on == 3) { int want = 2 + (int)(prJob.slot.h >> 11 & 3); if (want == 5) want = 3; while (prJob.rec < PR_MATES && prJob.face < want && pr.count < PR_ACTIVE) { if (!prMate(prClose, prJob.n, &prJob.slot, &main, prJob.rec++, &spot)) prJob.face += prPut(spot); if (prLate()) return; } prJob.on = 0; return; }
    if (prJob.on == 1) { r = prGather(); if (!r) prJob.born = frameNo; if (!r && hung && !prJob.snap) { prJob.snap = 1; float z; if (!prSnap(prClose, prJob.n, &prJob.slot, prJob.foot)) r = PR_OPEN; else { PrSlot q = prJob.slot; q.top = prJob.foot + 2.5f; q.bottom = prJob.foot; if (prGround(&q, 1, &z) || ab(z - prJob.foot) > .5f) r = PR_FLOOR; else prJob.foot = fl(z*256 + .5f)/256.f + .0037f; } } if (!r) { prJob.on = 2; pr.evals++; if (prLate()) return; } }
    if (!r) { mesh = (PrMesh){ prV, prI, prN, 0, 0, 0 }; r = hung ? prHangIn(prClose, prJob.n, &prJob.slot, prJob.foot, &spot, &mesh) : prStreetIn(prClose, prJob.n, &prJob.slot, &spot); }
    if (r == PR_MORE) return; prJob.on = 0; if (hung) { prHungDone(d, r, &spot, &mesh); return; }
    if (prJob.item >= 0) { PrItem *q = &prItem[prJob.item]; if (!q->used || q->dead) return; if (r < 0) { q->check = 1; return; } if (r != PR_OK && r != PR_NODATA && r != PR_OPEN) { q->dead = 1; pr.why[0][r]++; } return; }      /* пропажа данных — не повод убирать, помеха — повод */
    if (r < 0) { pr.wait[0][-1 - r]++; prTried[prJob.at].until = frameNo + PR_SETTLE; return; }
    pr.why[0][r]++; prTried[prJob.at].until = frameNo + (r == PR_OK ? 60 : 900); if (!r && prPut(spot)) { main = spot; prJob.on = 3; prJob.rec = prJob.face = 0; } }
/* Поиск за кадр: не дольше PR_BUDGET, часы проверяются после каждого шага. */
static void prStep(Dev *d) {
    prSlice = 1; prEnd = tsc() + PR_BUDGET; prList(); prLook(); int empty = 0, left = 400; float put = pr.keep - 5 < PR_PUT ? pr.keep - 5 : PR_PUT;
    for (int i = 0; i < PR_ACTIVE; i++) { PrItem *q = &prItem[i]; if (q->used && q->fate && !prSees(q->spot.p, 3)) { q->used = 0; DROP(q->own.v); DROP(q->own.i); q->own.v = 0; q->own.i = 0; pr.count--; } }
    for (int i = 0; i < PR_ACTIVE && !prJob.on && !prGoals; i++) { PrItem *q = &prItem[i]; if (!q->used || !q->check || q->dead || q->fate || frameNo < q->check) continue; float z; if (q->spot.kind >= PR_KINDS) { q->check = frameNo + 15; if (prShown(&q->slot, q->foot)) { q->check = 0; prStart(&q->slot, 1, q->foot, i, 0); } continue; } q->check = 0; if (!prGround(&q->slot, 0, &z)) prStart(&q->slot, 0, z, i, 0); else if (prLate()) return; }
    if (prJob.on) { prWork(d); return; } if (prGoals) { prThink(); return; } if (pr.count == PR_ACTIVE) return;
    while (left > 0) { if (pr.mesh >= PR_MESHES) pr.mesh = pr.face = 0; PrRec *e = &prRec[pr.mesh]; if (e->st != 1 || pr.face >= e->n || e->lo[0] > pr.cam[0] + put || e->hi[0] < pr.cam[0] - put || e->lo[1] > pr.cam[1] + put || e->hi[1] < pr.cam[1] - put) { pr.mesh++; pr.face = 0; if (++empty > PR_MESHES) return; continue; } left--;
        const PrFace *f = pr.f + e->at + pr.face; if (e->flag & (PR_FGROUND | PR_FWINDOW) || ab(f->n[2]) > .1f) { pr.face++; continue; }
        PrSlot s[40]; int m = prSlots(f, s, 40); for (int i = 0; i < 2*m; i++) { const PrSlot *z = &s[i/2]; int hung = i & 1; if (!(hung ? pr.hang : pr.on)) continue; float dx = z->x[0] - pr.cam[0], dy = z->x[1] - pr.cam[1]; if (dx*dx + dy*dy > put*put) continue;
            unsigned key = prHash(z->h ^ (unsigned)fl(z->x[0]*8)*31u ^ (unsigned)fl(z->x[1]*8)*7919u ^ (hung ? (unsigned)fl(z->top)*104729u : 0u) ^ (unsigned)hung*0x5bd1e995u) | 1; int at = key & (PR_TRIED - 1); if (prTried[at].key == key && frameNo < prTried[at].until) continue; prTried[at].key = key;
            if (hung ? prAllowed(z) < 0 : prSeldom(z)) { prTried[at].until = frameNo + 3600; continue; }
            if (hung) { if (prLate()) { prTried[at].key = 0; return; } float z0; int r = prSole(z, &z0); if (r) { pr.wait[1][r]++; prTried[at].until = frameNo + 900; continue; } prTried[at].until = frameNo + 300; prAsk(z, z0, -1, at); if (!prLate()) prThink(); return; }
            int held = 0; for (int j = 0; j < PR_ACTIVE; j++) held |= prItem[j].used && prItem[j].spot.kind < PR_KINDS && prItem[j].slot.h == z->h && ab(prItem[j].slot.x[0] - z->x[0]) + ab(prItem[j].slot.x[1] - z->x[1]) < .3f; if (held) { prTried[at].until = frameNo + 60; continue; }      /* уже стоит */
            if (prLate()) { prTried[at].key = 0; return; }      /* продолжим с этого же треугольника */
            float foot; int r = prGround(z, 0, &foot); if (r) { pr.wait[0][r]++; prTried[at].until = frameNo + 900; continue; }
            prTried[at].until = frameNo + 900; prStart(z, 0, foot, -1, at); if (!prLate()) prWork(d); return; }
        pr.face++; if (prLate()) return; }
}
/* Карта читается кусками по 256 КБ: файл в 5 МБ целиком давал кадр в 7 мс. 1 — готово, 0 — ещё идёт, -1 — карты нет или она испорчена. */
enum { PR_CHUNK = 262144 }; static struct { IDirect3DTexture9 *t; HANDLE f; DWORD w, h, m, B, l, row; } prL;
static DWORD prBlocks(DWORD side, DWORD l) { side >>= l; return ((side ? side : 1) + 3)/4; }      /* блоков 4x4 вдоль стороны мипа; карты бывают и не квадратные */
static void prLoadEnd(void) { if (prL.f) CloseHandle(prL.f); DROP(prL.t); memset(&prL, 0, sizeof prL); }
static int prLoad(Dev *d, DWORD key, IDirect3DTexture9 **out) {
    static BYTE b[PR_CHUNK]; DWORD g = 0, h[5];
    if (!prL.f) { char p[MAX_PATH + 32], q[] = "gfx_hd\\00000000.tex"; int i = 0, k = 0; for (; k < 8; k++) q[7+k] = "0123456789abcdef"[key >> (28 - 4*k) & 15]; while (dir[i]) { p[i] = dir[i]; i++; } for (k = 0; (p[i++] = q[k]); k++) {}
        HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return -1; prL.f = f; if (!ReadFile(f, h, 20, &g, 0) || g != 20 || h[0] != 0x31304448 || h[1] < 4 || h[1] > 4096 || h[1] & (h[1] - 1) || h[2] < 4 || h[2] > 4096 || h[2] & (h[2] - 1) || !h[4] || h[4] > 13 || !((h[1] | h[2]) >> (h[4] - 1))) return -1;
        prL.w = h[1]; prL.h = h[2]; prL.m = h[4]; prL.B = h[3] == D3DFMT_DXT1 ? 8 : h[3] == D3DFMT_DXT5 || h[3] == D3DFMT_DXT3 ? 16 : 0; DWORD z = 20; for (DWORD l = 0; l < h[4]; l++) z += prBlocks(h[1], l)*prBlocks(h[2], l)*prL.B; if (!prL.B || GetFileSize(f, 0) != z) return -1;
        return IDirect3DDevice9_CreateTexture(d, h[1], h[2], h[4], 0, h[3], D3DPOOL_MANAGED, &prL.t, 0) ? -1 : 0; }
    for (DWORD room = PR_CHUNK; prL.l < prL.m;) { DWORD y = prBlocks(prL.h, prL.l), line = prBlocks(prL.w, prL.l)*prL.B, n = room/line; if (n > y - prL.row) n = y - prL.row; if (!n) return 0; D3DLOCKED_RECT k;
        if (!ReadFile(prL.f, b, n*line, &g, 0) || g != n*line || IDirect3DTexture9_LockRect(prL.t, prL.l, &k, 0, 0)) return -1; int ok = (DWORD)k.Pitch >= line; for (DWORD j = 0; ok && j < n; j++) memcpy((BYTE *)k.pBits + (prL.row + j)*k.Pitch, b + j*line, line); IDirect3DTexture9_UnlockRect(prL.t, prL.l); if (!ok) return -1;
        room -= n*line; prL.row += n; if (prL.row == y) { prL.row = 0; prL.l++; } }
    *out = prL.t; prL.t = 0; prLoadEnd(); return 1; }
/* Кусок картинки или одна сетка за кадр. 1 — всё готово. */
static int prReady(Dev *d) {
    if (pr.tex < PR_TEX) { int r = prLoad(d, prTex[pr.tex], &pr.t[pr.tex]); if (r < 0) { prLoadEnd(); Log("PROPS no texture %08x: items that use it are off", prTex[pr.tex]); } pr.tex += r != 0; return 0; }
    if (!pr.ps[0] && (IDirect3DDevice9_CreatePixelShader(d, PrShadeCode, &pr.ps[0]) || IDirect3DDevice9_CreatePixelShader(d, PrGlowCode, &pr.ps[1]))) { pr.error = 1; Log("PROPS off: shaders"); return 0; }
    for (int k = 0; k < 2*PR_DRAPE; k++) { PrGpu *g = &pr.g[k/2][k&1]; if (g->v && g->i) continue; PrMesh m = { prV, prI, prN, 0, 0, 0 }; if (k/2 < PR_KINDS) prBuild(&m, k/2, k & 1); else prBuildHung(&m, k/2, k & 1); prFill(d, g, &m); return 0; }
    return 1;
}
/* Худшее время кадра по частям: загрузка, поиск, рисование. */
static void prLap(int i, unsigned long long *t) { int u = prUs(*t); if (u > pr.lap[i]) pr.lap[i] = u; *t = tsc(); }
static void prReport(void) {
    if (frameNo % 600) return; const int *W = pr.why[0];
    Log("PROPS frame=%d active=%d drawn=%d tris=%d put=%d checks=%d faces=%d nohost=%d us=%d ambient_milli=%d", frameNo, pr.count, pr.drawn, pr.tris, pr.put, pr.evals, pr.nf, pr.nohost, pr.us, (int)(pr.spread*1000));
    Log("PROPS why ok=%d nodata=%d floor=%d step=%d wall=%d open=%d door=%d narrow=%d volume=%d corner=%d rare=%d climb=%d", W[0], W[1], W[2], W[3], W[4], W[5], W[6], W[7], W[8], W[9], W[10], W[PR_CLIMB]); W = pr.why[1];
    Log("HANGING active=%d drawn=%d calls=%d night_milli=%d ok=%d nodata=%d low=%d wall=%d open=%d door=%d window=%d volume=%d", pr.hung, pr.hungDrawn, pr.calls, (int)(pr.night*1000), W[PR_OK], W[PR_NODATA], W[PR_FLOOR], W[PR_WALL], W[PR_OPEN], W[PR_DOORWAY], W[PR_GLAZED], W[PR_VOLUME]);
    for (int i = 0; i < 2; i++) Log("%s places noground=%d upper=%d late=%d settle=%d crowd=%d blind=%d", i ? "HANGING" : "PROPS", pr.wait[i][PR_WNONE], pr.wait[i][PR_WHIGH], pr.wait[i][PR_WLATE], pr.wait[i][PR_WSETTLE], pr.wait[i][PR_WCROWD], i ? pr.blind : 0);
    int gm = 0, gf = 0, all = 0; for (int i = 0; i < PR_MESHES; i++) if (prRec[i].st == 1 && prRec[i].n) { all++; if (prRec[i].flag & PR_FGROUND) { gm++; gf += prRec[i].n; } }
    Log("PROPS meshes=%d ground=%d ground_faces=%d reads=%d blend=%d low=%d decl=%d skin=%d pool=%d lock=%d packs=%d lost=%d read_us=%d keep_cm=%d", all, gm, gf, pr.got, pr.skip[PR_XBLEND], pr.skip[PR_XLOW], pr.skip[PR_XDECL], pr.skip[PR_XSKIN], pr.skip[PR_XPOOL], pr.skip[PR_XLOCK], pr.packs, pr.lost, pr.readUs, (int)(pr.keep*100));
    Log("PROPS shadows=%d batches=%d missed=%d", pr.nsh/6, pr.shCalls, pr.shLost); pr.shCalls = pr.shLost = 0;
    Log("PROPS worst load_us=%d search_us=%d draw_us=%d maps=%d", pr.lap[0], pr.lap[1], pr.lap[2], pr.tex); memset(pr.lap, 0, sizeof pr.lap);
    Log("PROPS host wall=%d sun=%d dark=%d none=%d lack=%d shaders=%d%d", pr.by[3], pr.by[2], pr.by[1], pr.nohost, pr.lack, !!pr.wall[0], !!pr.wall[1]); memset(pr.by, 0, sizeof pr.by); pr.lack = 0;
    pr.nohost = pr.us = pr.readUs = 0; pr.spread = 0;
}
/* Строки матрицы игры умножаются на (R_h^T·M): сначала разность мест, иначе вдали от нуля теряются миллиметры. */
static void prMatrix(const float *P, const float *W, float s2, const PrSpot *o, float *p, float *w) {
    float M[12] = { o->c, -o->s, 0, o->p[0], o->s, o->c, 0, o->p[1], 0, 0, 1, o->p[2] }, D[12]; memcpy(w, M, sizeof M);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { D[4*i+j] = 0; for (int k = 0; k < 3; k++) D[4*i+j] += W[4*k+i]*(M[4*k+j] - (j == 3 ? W[4*k+3] : 0)); D[4*i+j] /= s2; }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { p[4*i+j] = j == 3 ? P[4*i+3] : 0; for (int k = 0; k < 3; k++) p[4*i+j] += P[4*i+k]*D[4*k+j]; }
}
/* Чьи постоянные годятся предметам. У игры каждое имя g_* живёт в одном регистре во всех шейдерах, поэтому хватает списка прочитанных регистров.
   3 — сама стена 90aab900, 2 — читает всё солнце стены, 1 — только свет помещения и туман: в туннелях стены без солнца. +4 — простая стена, её выборки верны для наших карт. */
static struct { IDirect3DPixelShader9 *ps; int fr, r; } prRk[1024];      /* держим шейдер, пока помним ответ: игра удаляет шейдеры на ходу, и по тому же адресу появляется другой */
static void prForget(int all) { static int at; for (int i = 0; i < (all ? 1024 : 16); i++) { int k = at++ & 1023; if (prRk[k].ps && (all || frameNo - prRk[k].fr >= 300)) { UNKEEP(prRk[k].ps); prRk[k].ps = 0; } } }      /* просроченные отпускаем, по 16 мест за кадр */
static int prRank(IDirect3DPixelShader9 *ps) {
    static DWORD a[8192]; int at = (int)(((DWORD)ps >> 4 ^ (DWORD)ps >> 14) & 1023); if (prRk[at].ps == ps && frameNo - prRk[at].fr < 300) return prRk[at].r;
    static const BYTE dark[] = { 12, 16, 17, 24, 25, 26, 27, 28, 29, 87, 88, 89 }, sun[] = { 52, 53, 64, 65, 74, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 115 };
    BYTE c[256] = {0}; DWORD smp = 0; UINT sz = sizeof a; int r = 0; if (!IDirect3DPixelShader9_GetFunction(ps, a, &sz) && a[0] == 0xFFFF0300) {
        for (UINT i = 1; i < 8192 && a[i] != 0xFFFF;) { DWORD op = a[i] & 0xFFFF; if (op == 0xFFFE) { i += 1 + (a[i] >> 16 & 0x7FFF); continue; } UINT l = a[i] >> 24 & 15; if (i + l >= 8192) break;
            if (op == 0x1F) { if ((a[i+2] & 0x70001800) == 0x20000800) smp |= 1u << (a[i+2] & 15); } else if (op != 0x51) for (UINT q = 2; q <= l; q++) if ((a[i+q] & 0x70001800) == 0x20000000 && (a[i+q] & 0x7FF) < 256) c[a[i+q] & 0x7FF] = 1; i += 1 + l; }
        r = smp >> 12 & 1; for (UINT i = 0; i < sizeof dark; i++) r &= c[dark[i]]; if (r) { int s = (smp & 0xC040) == 0xC040; for (UINT i = 0; i < sizeof sun; i++) s &= c[sun[i]]; r += s; DWORD h = psHash(ps); if (h == 0x90aab900u) r = 7; if (h == 0x7bccb436u) r = 5; } }
    KEEP(ps); UNKEEP(prRk[at].ps); prRk[at].ps = ps; prRk[at].fr = frameNo; prRk[at].r = r; return r; }
/* Оба шейдера стены ищем среди созданных игрой: в туннеле простая стена может ни разу не попасться. По 16 за кадр. */
static void prSeek(void) {
    if ((pr.wall[0] && pr.wall[1]) || (!pr.seek && frameNo - pr.seekF < 600)) return; pr.seekF = frameNo; EnterCriticalSection(&suL);
    for (int k = 0; k < 16 && pr.seek < 4096; pr.seek++) { IDirect3DPixelShader9 *ps = Su[pr.seek].ps; if (!ps) continue; k++; DWORD h = psHash(ps); int i = h == 0x90aab900u ? 1 : h == 0x7bccb436u ? 0 : -1; if (i >= 0 && !pr.wall[i]) { pr.wall[i] = ps; IDirect3DPixelShader9_AddRef(ps); } }
    if (pr.seek == 4096) pr.seek = 0; LeaveCriticalSection(&suL); }
static const D3DSAMPLERSTATETYPE prSmp[5] = { D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MAXANISOTROPY, D3DSAMP_SRGBTEXTURE };
/* Свет неба (c24–c29) берём от стены 90aab900: у других ведущих он другой, и предметы меняли бы яркость вместе с ведущим. Стены нет 120 кадров (туннель) — от того, кто есть. */
static void prSky(const float *amb, int rank) {
    if (rank != 3 && pr.ambient && frameNo - pr.ambF <= 120) return; if (rank == 3) pr.ambF = frameNo;
    for (int i = 0; i < 24; i++) { float q = amb[i] - pr.amb[i]; if (pr.ambient && ab(q) > pr.spread) pr.spread = ab(q); pr.amb[i] += pr.ambient ? q*.05f : q; } pr.ambient = 1; }
static void prDraw(Dev *d, D3DPRIMITIVETYPE t) {
    if (busy || t != D3DPT_TRIANGLELIST || (pr.hostF == frameNo && pr.best == 3) || !prOn() || !bd) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; int rank = prRank(ps), plain = rank & 4; IDirect3DPixelShader9_Release(ps); rank &= 3;
    if (!rank || (pr.hostF == frameNo && rank <= pr.best) || !inMain(d)) return;
    /* Ждём того же, кто вёл прошлый кадр, иначе свет предметов менялся бы от порядка рисования. Не дождались вдвое дольше прежнего — его в кадре нет, рисуем с тем, что есть. */
    if (pr.seenF != frameNo) { pr.seenF = frameNo; if (pr.best | pr.low) pr.want = pr.best ? pr.best : pr.low; pr.best = pr.low = pr.held = 0; prSeek(); prForget(0); }
    if (pr.hostF != frameNo && rank < pr.want && pr.held++ < pr.room) { if (rank > pr.low) pr.low = rank; return; }
    SwOld h = {0}; if (!swPass(d, &h)) return; const float *W = h.id.world; float s2 = h.scale*h.scale; if (rank > pr.best) pr.best = rank; float cam[4], amb[24]; if (pr.hostF == frameNo) { if (rank == 3 && !IDirect3DDevice9_GetPixelShaderConstantF(d, 24, amb, 6)) prSky(amb, 3); return; }
    if (!pr.vs && (rank == 3 || !(++pr.tries & 7)) && matchVS(d, 1680, 0x4d76bef0u)) IDirect3DDevice9_GetVertexShader(d, &pr.vs);
    if (rank == 3 && !pr.wall[1]) { IDirect3DDevice9_GetPixelShader(d, &pr.wall[1]); if (!pr.wall[1]) return; }
    IDirect3DPixelShader9 *face = pr.wall[rank > 1]; if (!pr.vs || !face) { pr.lack++; return; } if (rank >= pr.want) pr.room = 2*pr.held + 24; pr.by[rank]++;
    if (plain) { int e = 0; for (int i = 0; i < 10; i++) e |= IDirect3DDevice9_GetSamplerState(d, i/5, prSmp[i%5], &pr.smp[i/5][i%5]) != 0; pr.smpOn = !e; }
    unsigned long long t0 = tsc(), t1 = t0; if (pr.hostF > 0 && frameNo - pr.hostF > 1) pr.nohost += frameNo - pr.hostF - 1; pr.hostF = frameNo;
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 12, cam, 1) || IDirect3DDevice9_GetPixelShaderConstantF(d, 24, amb, 6)) return; prSky(amb, rank); memcpy(pr.cam, cam, 12);
    { float n = frameNo - ltF < 60 ? 1 - ltDay : 1; pr.night += ((n < 0 ? 0 : n) - pr.night)*.03f; }      /* тот же признак ночи, что у фонарей игры: нет солнца — ночь или помещение */
    if (pr.shF > 0 && pr.nsh) pr.shLost++; pr.nsh = 0; pr.shF = -9999;
    /* сперва карты и сетки, потом поиск: в одном кадре их время не складывается */
    int ready = prReady(d); prLap(0, &t1); if (pr.error || !ready) goto done; if (pr.f) prStep(d); prLap(1, &t1); if (pr.error) goto done; pr.drawn = pr.tris = pr.calls = pr.hung = pr.hungDrawn = 0; if (!pr.count) goto done;
    float P[16], oldW[12], c0[4], glow[4] = { .5f + 1.4f*pr.night }, tone[4], half[3][4] = { { .5f, .5f, .5f, 1 }, { .72f, .72f, .72f, 1 }, { .6f, .6f, .6f, 1 } }; UINT o0, st0, freq = 0; DWORD cull = 0, addr[4], smp[2][5], cut[3]; static const D3DRENDERSTATETYPE cutK[3] = { D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC }; static const DWORD cutN[3] = { 1, 90, D3DCMP_GREATEREQUAL }; IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DVertexShader9 *vs = 0; IDirect3DPixelShader9 *own = 0; IDirect3DBaseTexture9 *tx[2] = {0};
    HRESULT r = IDirect3DDevice9_GetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_GetVertexShaderConstantF(d, 8, oldW, 3); r |= IDirect3DDevice9_GetPixelShaderConstantF(d, 128, tone, 1); r |= IDirect3DDevice9_GetPixelShaderConstantF(d, 0, c0, 1); r |= d->lpVtbl->GetPixelShader(d, &own); r |= IDirect3DDevice9_GetStreamSourceFreq(d, 0, &freq); r |= IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &cull); for (int i = 0; i < 3; i++) r |= IDirect3DDevice9_GetRenderState(d, cutK[i], &cut[i]);
    for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_GetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, &addr[i]);
    for (int i = 0; i < 10; i++) r |= IDirect3DDevice9_GetSamplerState(d, i/5, prSmp[i%5], &smp[i/5][i%5]); int foreign = !plain && pr.smpOn;
    r |= IDirect3DDevice9_GetStreamSource(d, 0, &vb, &o0, &st0); r |= IDirect3DDevice9_GetIndices(d, &ib); r |= IDirect3DDevice9_GetVertexDeclaration(d, &dc); r |= IDirect3DDevice9_GetVertexShader(d, &vs); r |= IDirect3DDevice9_GetTexture(d, 0, &tx[0]); r |= IDirect3DDevice9_GetTexture(d, 1, &tx[1]);
    /* own — то, что стоит на устройстве: prDraw зовётся до sunEnd, поэтому это уже вариант с мягкой тенью.
       Шейдер стены удваивает цвет: 2*карта*c128, у материалов игры c128 около .5. Единица делала предметы вдвое ярче соседей */
    if (r || freq != 1 || !vb || !ib || !dc || !vs || !own) goto drop;
    if (!pr.tinted) { pr.tinted = 1; Log("PROPS host tone_milli=%d %d %d %d", (int)(tone[0]*1000), (int)(tone[1]*1000), (int)(tone[2]*1000), (int)(tone[3]*1000)); }
    IDirect3DPixelShader9 *use = rank == 3 ? own : suPass ? sunOf(d, face) : face;      /* мягкая тень включена на время рисования хозяина: берём такой же вариант стены */
    busy = 1; r = IDirect3DDevice9_SetVertexDeclaration(d, bd); if (use != own) r |= baseSP(d, use); for (int i = 0; foreign && i < 10; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/5, prSmp[i%5], pr.smp[i/5][i%5]); r |= IDirect3DDevice9_SetVertexShader(d, pr.vs); r |= IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 24, pr.amb, 6);
    for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    for (int i = 0; i < PR_ACTIVE; i++) { PrItem *q = &prItem[i]; if (!q->used) continue; int kind = q->spot.kind, hung = kind >= PR_KINDS; float x = q->spot.p[0] - cam[0], y = q->spot.p[1] - cam[1], z = q->spot.p[2] - cam[2], p[16], w[12]; q->dist = sq(x*x + y*y + z*z);
        q->fade += q->dead ? -1/60.f : 1/60.f; if (q->fade > 1) q->fade = 1; if (q->fade <= 0 || q->dist > PR_FAR + 4) { q->used = 0; DROP(q->own.v); DROP(q->own.i); q->own.v = 0; q->own.i = 0; pr.count--; continue; } pr.hung += hung;
        float g = (PR_FAR - q->dist)*(1/6.f); if (g > q->fade) g = q->fade; if (r || g <= 0) continue; g = g*g*(3 - 2*g);
        PrSpot at = q->spot; float mid, R; if (hung) { float in = (1 - g)*(prHung[kind - PR_KINDS].o + .05f); at.p[0] -= q->slot.n[0]*in; at.p[1] -= q->slot.n[1]*in; mid = (prHung[kind - PR_KINDS].up - prHung[kind - PR_KINDS].down)*.5f; R = 1.8f; } else { mid = prSize[kind].h*.5f; R = .7f; at.p[2] -= (1 - g)*(2*mid + .08f); }      /* уличное уходит в землю, висящее в стену */
        prMatrix(P, W, s2, &at, p, w); float X = p[3] + p[2]*mid, Y = p[7] + p[6]*mid, Q = p[15] + p[14]*mid; if (Q < -R || ab(X) > Q + R*(1 + sq(p[0]*p[0] + p[1]*p[1] + p[2]*p[2])) || ab(Y) > Q + R*(1 + sq(p[4]*p[4] + p[5]*p[5] + p[6]*p[6]))) continue;
        q->close = q->dist < PR_LOD + (q->close ? 1.f : 0); const PrGpu *m = kind < PR_DRAPE ? &pr.g[kind][!q->close] : &q->own; int need = (m->solid > 0) + (m->nt > m->solid); if (pr.calls + need > PR_CALLS - 1) continue;      /* один вызов оставлен теням */
        r = IDirect3DDevice9_SetVertexShaderConstantF(d, 0, p, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, w, 3); r |= IDirect3DDevice9_SetStreamSource(d, 0, m->v, 0, sizeof(V)); r |= IDirect3DDevice9_SetIndices(d, m->i);
        for (int k = 0; !r && k < 2; k++) { int from = k ? m->solid : 0, n = k ? m->nt - m->solid : m->solid, lit = k && kind == PR_LANTERN, leaf = kind >= PR_IVY; const BYTE *c = prMat[kind] + 2*k; if (!n) continue; r = IDirect3DDevice9_SetTexture(d, 0, (void *)pr.t[c[0]]); r |= IDirect3DDevice9_SetTexture(d, 1, (void *)pr.t[c[1]]);
            r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 128, half[c[1] == 7 ? 2 : c[1] == 3 || c[1] == 5 || c[1] == 10], 1);      /* карты ящика, горшка и верёвки темнее соседних в полтора раза, бельё светлое */
            for (int j = 0; leaf && j < 3; j++) r |= IDirect3DDevice9_SetRenderState(d, cutK[j], cutN[j]);
            if (lit) { r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 0, glow, 1); r |= baseSP(d, pr.ps[1]); } if (!r) { r = base0(d, D3DPT_TRIANGLELIST, 0, 0, m->nv, 3*from, n); pr.calls++; } if (lit) { r |= baseSP(d, use); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 0, c0, 1); } for (int j = 0; leaf && j < 3; j++) r |= IDirect3DDevice9_SetRenderState(d, cutK[j], cut[j]); }
        if (!r) { pr.drawn++; pr.hungDrawn += hung; pr.tris += m->nt; if (!hung) pr.nsh += prShadow(prSh + pr.nsh, &q->spot, cam, g, .03f); } }
    if (!r && pr.nsh) { PrSpot eye = { { cam[0], cam[1], cam[2] }, 1, 0, { 0, 0 }, 0 }; prMatrix(P, W, s2, &eye, pr.shP, pr.shW); pr.shF = frameNo; }
    { HRESULT e = r; r = IDirect3DDevice9_SetTexture(d, 0, tx[0]); r |= IDirect3DDevice9_SetTexture(d, 1, tx[1]); for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, addr[i]); for (int i = 0; foreign && i < 10; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/5, prSmp[i%5], smp[i/5][i%5]);
      r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 128, tone, 1); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 24, amb, 6); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, oldW, 3); r |= IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, cull); for (int i = 0; i < 3; i++) r |= IDirect3DDevice9_SetRenderState(d, cutK[i], cut[i]);
      r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 0, c0, 1); r |= baseSP(d, own); r |= IDirect3DDevice9_SetVertexShader(d, vs); r |= IDirect3DDevice9_SetIndices(d, ib); r |= IDirect3DDevice9_SetStreamSource(d, 0, vb, o0, st0); r |= IDirect3DDevice9_SetVertexDeclaration(d, dc); busy = 0;
      if (e || r) { pr.error = 1; Log("PROPS off: draw %x restore %x", e, r); } }
drop:
    DROP(vb); DROP(ib); DROP(dc); DROP(vs); DROP(own); DROP(tx[0]); DROP(tx[1]);
done:
    prLap(2, &t1); { int u = prUs(t0); if (u > pr.us) pr.us = u; } prReport();
}
/* Пятна тени одним вызовом. Зовётся перед рисованием игры: земля и стены перемежаются с камнями, поэтому ждём первой лужи,
   а без луж последнего рисования прохода. В 25 записанных кадрах и то и другое шло после всей земли. */
static void prContact(Dev *d, int wet) {
    if (busy || pr.shF != frameNo || pr.error) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DVertexShader9 *vs = 0; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DVertexBuffer9 *vb = 0; UINT o0, st0, freq = 0; float P[16], W[12]; BOOL b15 = 0, no = 0; HRESULT r;
    if (!wet) { DWORD zw = 1; IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw); if (zw) return; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; DWORD h = psHash(ps); DROP(ps); ps = 0; if (h != 0xc1463849u) return; }
    if (!inMain(d)) return;
    static const D3DRENDERSTATETYPE K[14] = { D3DRS_ZENABLE, D3DRS_ZFUNC, D3DRS_ZWRITEENABLE, D3DRS_CULLMODE, D3DRS_ALPHATESTENABLE, D3DRS_STENCILENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_BLENDOP, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1, D3DRS_DEPTHBIAS };
    static const DWORD N[14] = { 1, D3DCMP_LESSEQUAL, 0, D3DCULL_NONE, 0, 0, 1, 0, D3DBLENDOP_ADD, D3DBLEND_ZERO, D3DBLEND_INVSRCALPHA, 7, 0, 0 }; DWORD old[14];
    r = IDirect3DDevice9_GetStreamSourceFreq(d, 0, &freq); if (r || freq != 1) return; for (int i = 0; i < 14; i++) r |= IDirect3DDevice9_GetRenderState(d, K[i], &old[i]);
    r |= d->lpVtbl->GetPixelShader(d, &ps); r |= IDirect3DDevice9_GetVertexShader(d, &vs); r |= IDirect3DDevice9_GetVertexDeclaration(d, &dc); r |= IDirect3DDevice9_GetStreamSource(d, 0, &vb, &o0, &st0); r |= IDirect3DDevice9_GetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3); r |= IDirect3DDevice9_GetVertexShaderConstantB(d, 15, &b15, 1);
    if (!r && ps && vs && dc) { HRESULT e; busy = 1; pr.shF = -9999; for (int i = 0; i < 14; i++) r |= IDirect3DDevice9_SetRenderState(d, K[i], N[i]);
        r |= IDirect3DDevice9_SetVertexDeclaration(d, bd); r |= IDirect3DDevice9_SetVertexShader(d, pr.vs); r |= baseSP(d, pr.ps[0]); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 0, pr.shP, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, pr.shW, 3); r |= IDirect3DDevice9_SetVertexShaderConstantB(d, 15, &no, 1);
        if (!r) { r = baseU(d, D3DPT_TRIANGLELIST, pr.nsh/3, prSh, sizeof(V)); pr.calls++; pr.shCalls++; }
        e = r; r = 0; for (int i = 0; i < 14; i++) r |= IDirect3DDevice9_SetRenderState(d, K[i], old[i]); r |= IDirect3DDevice9_SetVertexShaderConstantB(d, 15, &b15, 1); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, W, 3);
        r |= baseSP(d, ps); r |= IDirect3DDevice9_SetVertexShader(d, vs); r |= IDirect3DDevice9_SetStreamSource(d, 0, vb, o0, st0); r |= IDirect3DDevice9_SetVertexDeclaration(d, dc); busy = 0; if (e || r) { pr.error = 1; Log("PROPS off: shadow %x restore %x", e, r); } }
    DROP(ps); DROP(vs); DROP(dc); DROP(vb);
}
#endif
