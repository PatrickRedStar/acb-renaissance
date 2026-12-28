/* Бочки, ящики, горшки с растениями, мешки и верёвки у стен. Только рисование: столкновений нет.
   Стену, пол и двери берём из неподвижных сеток, которые игра рисует рядом. Рисуем один раз за кадр вслед за
   первым подходящим камнем, его же парой шейдеров: свет, тени и туман считает игра. ACB_PROPS=0 выключает. */
#ifndef PROPS_D9_H
#define PROPS_D9_H
#include "props_keys.h"
#include "props_mesh.h"
#include "props_place.h"
enum { PR_MESHES = 4096, PR_FACES = 48000, PR_NEAR = 1500, PR_ACTIVE = 48, PR_TRIED = 2048, PR_READS = 3, PR_TEX = 11 };
#define PR_KEEP 26.f      /* треугольники дальше от камеры не храним */
#define PR_PUT 21.f       /* новые предметы ставим не дальше */
#define PR_FAR 40.f       /* к этому расстоянию предмет ушёл в землю */
#define PR_LOD 12.f
#define PR_SETTLE 45      /* кадров без новых сеток рядом, прежде чем решать */
typedef struct { DWORD id; int seen, born, read, st, at, n, clipped, flag; float cam[2], lo[3], hi[3]; } PrRec;      /* st: 0 ждёт, 1 прочитана, 2 не годится */
typedef struct { PrSpot spot; PrSlot slot; int used, check, dead, close; float fade, dist; } PrItem;
typedef struct { IDirect3DVertexBuffer9 *v; IDirect3DIndexBuffer9 *i; int nv, nt, solid; } PrGpu;
static struct {
    int init, on, error, nf, late, full, frame, mesh, face, count, nohost, hostF, drawn, tris, reads, evals, put, tex, us, tinted;
    float cam[3], amb[24], spread; int ambient;
    int why[PR_REASONS];
    PrFace *f; float fullAt[2];
    IDirect3DVertexShader9 *vs;
    IDirect3DTexture9 *t[PR_TEX];
    PrGpu g[PR_KINDS][2];
} pr;
static PrRec prRec[PR_MESHES]; static PrItem prItem[PR_ACTIVE]; static struct { unsigned key; int until; } prTried[PR_TRIED];
/* рельеф и цвет: доски, ящик, глина, ткань, рельеф верёвки, листва, цвет верёвки. */
static const DWORD prTex[PR_TEX] = { 0x4e8ba9eau, 0x22ed1b1du, 0x59f46c5fu, 0x2ad49864u, 0x60ce713bu, 0x9fa29af2u, 0x1bb4e1c3u, 0x570e5e63u, 0x3c525312u, 0xb702a80cu, 0x5309fd24u };
static const BYTE prMat[PR_KINDS + 1][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 8, 10 }, { 6, 9 } };      /* последняя строка — листва */
static int prIn(const DWORD *t, int n, DWORD k) { int a = 0, b = n - 1; while (a <= b) { int m = (a + b)/2; if (t[m] == k) return 1; if (t[m] < k) a = m + 1; else b = m - 1; } return 0; }
#define PR_IN(t, k) prIn(t, sizeof t/sizeof *t, k)
static void prRelease(void) {
    if (pr.f) HeapFree(GetProcessHeap(), 0, pr.f);
    DROP(pr.vs); for (int i = 0; i < PR_TEX; i++) DROP(pr.t[i]);
    for (int k = 0; k < PR_KINDS; k++) for (int j = 0; j < 2; j++) { DROP(pr.g[k][j].v); DROP(pr.g[k][j].i); }
    memset(&pr, 0, sizeof pr); memset(prRec, 0, sizeof prRec); memset(prItem, 0, sizeof prItem); memset(prTried, 0, sizeof prTried);
}
static int prOn(void) {
    if (!pr.init) { char e[4]; DWORD n = GetEnvironmentVariableA("ACB_PROPS", e, sizeof e); pr.init = 1; pr.on = !(n == 1 && e[0] == '0'); pr.late = pr.hostF = pr.full = -9999; Log("PROPS on=%d", pr.on); }
    return pr.on && !pr.error;
}
static void prForgetFaces(void) { pr.nf = 0; for (int i = 0; i < PR_MESHES; i++) if (prRec[i].st == 1) prRec[i].st = prRec[i].n = 0; pr.mesh = pr.face = 0; }
/* Неподвижная сетка рядом с камерой -> треугольники мира. Проверки те же, что у coverNote. */
static void prNote(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    if (((frameNo ^ (s/3 + n + nv)) & 3) || n < 2 || nv < 3 || nv > 20000 || !prOn()) return;
    IDirect3DVertexBuffer9 *vb = 0; UINT of, st; IDirect3DDevice9_GetStreamSource(d, 0, &vb, &of, &st); if (!vb) return; IDirect3DVertexBuffer9_Release(vb);
    float W[12], cam[4]; if (IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3)) return;
    DWORD h = (DWORD)vb*31 ^ s*40503u ^ (DWORD)b*7919u ^ n; for (int i = 0; i < 12; i++) h = (h ^ *(DWORD *)&W[i])*16777619u; h |= 1;
    PrRec *e = 0; for (int i = 0; i < 12; i++) { PrRec *q = &prRec[((h >> 8) + i) & (PR_MESHES - 1)]; if (q->id == h) { e = q; break; } if (!e || q->seen < e->seen) e = q; }
    if (e->id != h) { if (e->id && e->seen >= frameNo - 8) return; memset(e, 0, sizeof *e); e->id = h; e->born = e->seen = frameNo; return; }
    e->seen = frameNo; if (e->st == 2 || frameNo - e->born < 24) return;
    if (IDirect3DDevice9_GetPixelShaderConstantF(d, 12, cam, 1)) return;
    if (e->st == 1 && (!e->clipped || (cam[0]-e->cam[0])*(cam[0]-e->cam[0]) + (cam[1]-e->cam[1])*(cam[1]-e->cam[1]) < 64)) return;
    if (pr.full > frameNo - 600 && (cam[0]-pr.fullAt[0])*(cam[0]-pr.fullAt[0]) + (cam[1]-pr.fullAt[1])*(cam[1]-pr.fullAt[1]) < 100) { pr.late = frameNo; return; }
    if (!inMain(d)) return;
    if (pr.frame != frameNo) { pr.frame = frameNo; pr.reads = 0; } if (pr.reads >= PR_READS) { pr.late = frameNo; return; }
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; DWORD used = samples(ps); IDirect3DPixelShader9_Release(ps);
    DWORD at = 0, bl = 0, zw = 0; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHATESTENABLE, &at); IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &bl); IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &zw);
    if (bl || !zw || (at && n > 3000)) { e->st = 2; return; }      /* кроны деревьев не мешают, а места займут много */
    int flag = 0, low = 0; for (int i = 0; i < 4; i++) if (used >> i & 1) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD k = HdKey(x); IDirect3DBaseTexture9_Release(x); if (!k) continue; if (PR_IN(PR_GROUND, k)) flag |= PR_FGROUND; if (PR_IN(PR_DOOR, k)) flag |= PR_FDOOR; low |= PR_IN(PR_LOW, k); }
    if (low) { e->st = 2; return; }      /* грубая копия дома стоит не там, где настоящая стена */
    int pos = -1, nor = -1; { D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1]; UINT m = MAXD3DDECLLENGTH + 1; IDirect3DVertexDeclaration9 *dc = 0; if (IDirect3DDevice9_GetVertexDeclaration(d, &dc) || !dc) return; HRESULT r = IDirect3DVertexDeclaration9_GetDeclaration(dc, el, &m); IDirect3DVertexDeclaration9_Release(dc); if (r) return;
        for (UINT i = 0; i < m && el[i].Stream != 0xFF; i++) { if (el[i].Usage == D3DDECLUSAGE_BLENDINDICES || el[i].Usage == D3DDECLUSAGE_BLENDWEIGHT) { e->st = 2; return; } if (el[i].Stream || el[i].UsageIndex) continue; if (el[i].Usage == D3DDECLUSAGE_POSITION && el[i].Type == D3DDECLTYPE_SHORT4) pos = el[i].Offset; if (el[i].Usage == D3DDECLUSAGE_NORMAL && el[i].Type == D3DDECLTYPE_UBYTE4) nor = el[i].Offset; } }
    IDirect3DIndexBuffer9 *ib = 0; IDirect3DDevice9_GetIndices(d, &ib); if (!ib) return; D3DVERTEXBUFFER_DESC vd = {0}; D3DINDEXBUFFER_DESC xd = {0}; IDirect3DVertexBuffer9_GetDesc(vb, &vd); IDirect3DIndexBuffer9_GetDesc(ib, &xd);
    int first = b + (int)mi, ok = pos >= 0 && nor >= 0 && first >= 0 && (UINT)pos + 8 <= st && (UINT)nor + 4 <= st && vd.Pool == D3DPOOL_MANAGED && xd.Pool == D3DPOOL_MANAGED && xd.Format == D3DFMT_INDEX16 && vbFits(vb, of + first*st, nv*st) && s*2 <= xd.Size && n*6 <= xd.Size - s*2;
    if (!ok) { IDirect3DIndexBuffer9_Release(ib); e->st = 2; return; }
    if (!pr.f && !(pr.f = HeapAlloc(GetProcessHeap(), 0, PR_FACES*sizeof *pr.f))) { IDirect3DIndexBuffer9_Release(ib); pr.error = 1; Log("PROPS no memory"); return; }
    BYTE *a; WORD *x; if (IDirect3DVertexBuffer9_Lock(vb, of + first*st, nv*st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DIndexBuffer9_Release(ib); return; }
    if (IDirect3DIndexBuffer9_Lock(ib, s*2, n*6, (void **)&x, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); return; }
    pr.reads++; e->st = 1; e->read = frameNo; e->flag = flag; e->at = pr.nf; e->clipped = 0; e->cam[0] = cam[0]; e->cam[1] = cam[1]; for (int k = 0; k < 3; k++) { e->lo[k] = 1e9f; e->hi[k] = -1e9f; }
    int over = 0; for (UINT i = 0; i < n; i++) { if (pr.nf == PR_FACES) { over = 1; break; } PrFace *f = pr.f + pr.nf; float vn[3] = {0}, u[3], v[3]; int in = 1;
        for (int k = 0; k < 3; k++) { UINT j = x[3*i+k] - mi; if (j >= nv) { in = 0; break; } short *q = (short *)(a + j*st + pos); float m = ab(q[3]*3.81481e-6f), l[3] = { q[0]*m, q[1]*m, q[2]*m }, c[3]; wpos(W, l, f->p + 3*k); unit(*(DWORD *)(a + j*st + nor), c); for (int z = 0; z < 3; z++) vn[z] += W[4*z]*c[0] + W[4*z+1]*c[1] + W[4*z+2]*c[2]; } if (!in) continue;
        int out = prMin3(f->p[2], f->p[5], f->p[8]) > cam[2] + 5 || prMax3(f->p[2], f->p[5], f->p[8]) < cam[2] - 14; for (int k = 0; k < 2; k++) if (prMax3(f->p[k], f->p[3+k], f->p[6+k]) < cam[k] - PR_KEEP || prMin3(f->p[k], f->p[3+k], f->p[6+k]) > cam[k] + PR_KEEP) out = 1; if (out) { e->clipped = 1; continue; }
        for (int k = 0; k < 3; k++) { u[k] = f->p[3+k] - f->p[k]; v[k] = f->p[6+k] - f->p[k]; } prCross(f->n, u, v); if (!prUnit(f->n)) continue; if (prDot(f->n, vn) < 0) for (int k = 0; k < 3; k++) f->n[k] = -f->n[k];
        f->flag = flag; for (int k = 0; k < 9; k++) { if (f->p[k] < e->lo[k%3]) e->lo[k%3] = f->p[k]; if (f->p[k] > e->hi[k%3]) e->hi[k%3] = f->p[k]; } pr.nf++; }
    IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb); IDirect3DIndexBuffer9_Release(ib); e->n = pr.nf - e->at;
    if (over) { Log("PROPS faces full frame=%d", frameNo); prForgetFaces(); pr.full = pr.late = frameNo; pr.fullAt[0] = cam[0]; pr.fullAt[1] = cam[1]; return; }
    if (e->n) for (int i = 0; i < PR_ACTIVE; i++) { PrItem *q = &prItem[i]; if (q->used && q->spot.p[0] > e->lo[0] - 2.5f && q->spot.p[0] < e->hi[0] + 2.5f && q->spot.p[1] > e->lo[1] - 2.5f && q->spot.p[1] < e->hi[1] + 2.5f) q->check = 1; }
}
/* Всё в трёх метрах от места. -1 — рано или слишком тесно, решать нельзя. */
static int prGather(const float *x, PrFace *o) {
    int m = 0; if (frameNo - pr.late < 20) return -1;
    for (int i = 0; i < PR_MESHES; i++) { const PrRec *e = &prRec[i]; if (e->st != 1 || !e->n || e->hi[0] < x[0] - 3.2f || e->lo[0] > x[0] + 3.2f || e->hi[1] < x[1] - 3.2f || e->lo[1] > x[1] + 3.2f) continue; if (frameNo - e->read < PR_SETTLE) return -1;
        for (int j = e->at; j < e->at + e->n; j++) { const PrFace *f = pr.f + j; int out = 0; for (int k = 0; k < 2; k++) out |= prMax3(f->p[k], f->p[3+k], f->p[6+k]) < x[k] - 3.2f || prMin3(f->p[k], f->p[3+k], f->p[6+k]) > x[k] + 3.2f; if (out) continue; if (m == PR_NEAR) return -1; o[m++] = *f; } }
    return m;
}
/* За кадр: просмотр до 400 треугольников и не больше одной полной проверки места. */
static void prStep(void) {
    static PrFace close[PR_NEAR]; PrSpot spot;
    for (int i = 0; i < PR_ACTIVE; i++) if (prItem[i].used && prItem[i].check && !prItem[i].dead) { PrItem *q = &prItem[i]; int m = prGather(q->slot.x, close); if (m < 0) continue; q->check = 0; int r = prPlace(close, m, &q->slot, &spot); pr.evals++; if (r != PR_OK && r != PR_NODATA && r != PR_OPEN) { q->dead = 1; pr.why[r]++; } return; }      /* пропажа данных — не повод убирать, помеха — повод */
    if (pr.count == PR_ACTIVE) return;
    int empty = 0; for (int left = 400; left > 0;) { if (pr.mesh >= PR_MESHES) pr.mesh = pr.face = 0; PrRec *e = &prRec[pr.mesh]; if (e->st != 1 || pr.face >= e->n) { pr.mesh++; pr.face = 0; if (++empty > PR_MESHES) return; continue; } left--;
        const PrFace *f = pr.f + e->at + pr.face; if (e->flag & (PR_FGROUND | PR_FDOOR) || ab(f->n[2]) > .1f) { pr.face++; continue; }
        PrSlot s[40]; int m = prSlots(f, s, 40); for (int i = 0; i < m; i++) { float dx = s[i].x[0] - pr.cam[0], dy = s[i].x[1] - pr.cam[1]; if (dx*dx + dy*dy > PR_PUT*PR_PUT) continue;
            unsigned key = prHash(s[i].h ^ (unsigned)fl(s[i].x[0]*8)*31u ^ (unsigned)fl(s[i].x[1]*8)*7919u ^ (unsigned)fl(s[i].top)*104729u) | 1; int at = key & (PR_TRIED - 1); if (prTried[at].key == key && frameNo < prTried[at].until) continue; prTried[at].key = key;
            if ((s[i].h & 0xFFFF) > 49152u) { prTried[at].until = frameNo + 3600; continue; }
            int held = 0; for (int j = 0; j < PR_ACTIVE; j++) held |= prItem[j].used && prItem[j].slot.h == s[i].h && ab(prItem[j].slot.x[0] - s[i].x[0]) + ab(prItem[j].slot.x[1] - s[i].x[1]) < .3f; if (held) { prTried[at].until = frameNo + 60; continue; }      /* уже стоит */
            int c = prGather(s[i].x, close); if (c < 0) { prTried[at].until = frameNo + PR_SETTLE; return; }
            int r = prPlace(close, c, &s[i], &spot); pr.evals++; pr.why[r]++; prTried[at].until = frameNo + (r == PR_OK ? 60 : 900); if (r != PR_OK) return;
            PrItem *o = 0; for (int j = 0; j < PR_ACTIVE; j++) { PrItem *q = &prItem[j]; if (!q->used) { if (!o) o = q; continue; } float x = q->spot.p[0] - spot.p[0], y = q->spot.p[1] - spot.p[1], z = q->spot.p[2] - spot.p[2], w = prSize[q->spot.kind].r + prSize[spot.kind].r; if (x*x + y*y < w*w && ab(z) < 1) return; }
            if (!o) return; memset(o, 0, sizeof *o); o->used = 1; o->spot = spot; o->slot = s[i]; pr.count++; pr.put++; return; }
        pr.face++; }
}
/* Одна картинка или одна сетка за кадр. 1 — всё готово. */
static int prReady(Dev *d) {
    if (pr.tex < PR_TEX) { char q[] = "gfx_hd\\00000000.tex"; for (int i = 0; i < 8; i++) q[7+i] = "0123456789abcdef"[prTex[pr.tex] >> (28 - 4*i) & 15]; if (!(pr.t[pr.tex] = load(d, q))) { pr.error = 1; Log("PROPS off: no texture %08x", prTex[pr.tex]); return 0; } pr.tex++; return 0; }
    for (int k = 0; k < 2*PR_KINDS; k++) { PrGpu *g = &pr.g[k/2][k&1]; if (g->v && g->i) continue;
        static V v[PR_MAXV]; static WORD ix[3*PR_MAXT]; static float n[PR_MAXV][3]; PrMesh m = { v, ix, n, 0, 0, 0 }; void *p; prBuild(&m, k/2, k & 1); int bad_ = IDirect3DDevice9_CreateVertexBuffer(d, m.nv*sizeof(V), D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &g->v, 0) || IDirect3DDevice9_CreateIndexBuffer(d, m.nt*6, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &g->i, 0);
        if (!bad_ && !(bad_ = IDirect3DVertexBuffer9_Lock(g->v, 0, 0, &p, 0) != 0)) { memcpy(p, v, m.nv*sizeof(V)); IDirect3DVertexBuffer9_Unlock(g->v); } if (!bad_ && !(bad_ = IDirect3DIndexBuffer9_Lock(g->i, 0, 0, &p, 0) != 0)) { memcpy(p, ix, m.nt*6); IDirect3DIndexBuffer9_Unlock(g->i); }
        g->nv = m.nv; g->nt = m.nt; g->solid = m.solid; if (bad_) { pr.error = 1; Log("PROPS off: buffers"); } return 0; }
    return 1;
}
static void prReport(void) {
    if (frameNo % 600) return;
    Log("PROPS frame=%d active=%d drawn=%d tris=%d put=%d checks=%d faces=%d nohost=%d us=%d ambient_milli=%d", frameNo, pr.count, pr.drawn, pr.tris, pr.put, pr.evals, pr.nf, pr.nohost, pr.us, (int)(pr.spread*1000));
    Log("PROPS why ok=%d nodata=%d floor=%d step=%d wall=%d open=%d door=%d narrow=%d volume=%d corner=%d rare=%d", pr.why[0], pr.why[1], pr.why[2], pr.why[3], pr.why[4], pr.why[5], pr.why[6], pr.why[7], pr.why[8], pr.why[9], pr.why[10]);
    pr.nohost = pr.us = 0; pr.spread = 0;
}
/* Строки матрицы игры умножаются на (R_h^T·M): сначала разность мест, иначе вдали от нуля теряются миллиметры. */
static void prMatrix(const float *P, const float *W, float s2, const PrSpot *o, float down, float *p, float *w) {
    float M[12] = { o->c, -o->s, 0, o->p[0], o->s, o->c, 0, o->p[1], 0, 0, 1, o->p[2] - down }, D[12]; memcpy(w, M, sizeof M);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { D[4*i+j] = 0; for (int k = 0; k < 3; k++) D[4*i+j] += W[4*k+i]*(M[4*k+j] - (j == 3 ? W[4*k+3] : 0)); D[4*i+j] /= s2; }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { p[4*i+j] = j == 3 ? P[4*i+3] : 0; for (int k = 0; k < 3; k++) p[4*i+j] += P[4*i+k]*D[4*k+j]; }
}
static void prDraw(Dev *d, D3DPRIMITIVETYPE t) {
    if (busy || t != D3DPT_TRIANGLELIST || pr.hostF == frameNo || !prOn() || !bd || !inMain(d)) return;
    IDirect3DPixelShader9 *ps = 0; IDirect3DDevice9_GetPixelShader(d, &ps); if (!ps) return; DWORD ph = psHash(ps); IDirect3DPixelShader9_Release(ps); if (ph != 0x90aab900u) return;
    int tint = matchVS(d, 1680, 0x4d76bef0u); if (!tint && !matchVS(d, 1668, 0x3ca97557u)) return;
    if (tint && !pr.vs) IDirect3DDevice9_GetVertexShader(d, &pr.vs); if (!pr.vs) return;      /* у второй пары нет цвета вершин, а констант столько же */
    SwOld h = {0}; if (!swPass(d, &h)) return; const float *W = h.id.world; float s2 = h.scale*h.scale;
    unsigned long long t0 = tsc(); if (pr.hostF > 0 && frameNo - pr.hostF > 1) pr.nohost += frameNo - pr.hostF - 1; pr.hostF = frameNo;
    float cam[4], amb[24]; if (IDirect3DDevice9_GetPixelShaderConstantF(d, 12, cam, 1) || IDirect3DDevice9_GetPixelShaderConstantF(d, 24, amb, 6)) return; memcpy(pr.cam, cam, 12);
    /* shortcut: свет неба берём от первого камня кадра и сглаживаем. Если ambient_milli в журнале велик, брать от ближайшей стены. */
    for (int i = 0; i < 24; i++) { float q = amb[i] - pr.amb[i]; if (pr.ambient && ab(q) > pr.spread) pr.spread = ab(q); pr.amb[i] += pr.ambient ? q*.05f : q; } pr.ambient = 1;
    if (pr.f) prStep(); pr.drawn = pr.tris = 0; if (!pr.count) goto done; if (!prReady(d)) goto done;
    float P[16], oldW[12], tone[4], one[4] = { 1, 1, 1, 1 }; UINT o0, st0, freq = 0; DWORD cull = 0, addr[4]; IDirect3DVertexBuffer9 *vb = 0; IDirect3DIndexBuffer9 *ib = 0; IDirect3DVertexDeclaration9 *dc = 0; IDirect3DVertexShader9 *vs = 0; IDirect3DBaseTexture9 *tx[2] = {0};
    HRESULT r = IDirect3DDevice9_GetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_GetVertexShaderConstantF(d, 8, oldW, 3); r |= IDirect3DDevice9_GetPixelShaderConstantF(d, 128, tone, 1); r |= IDirect3DDevice9_GetStreamSourceFreq(d, 0, &freq); r |= IDirect3DDevice9_GetRenderState(d, D3DRS_CULLMODE, &cull);
    for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_GetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, &addr[i]);
    r |= IDirect3DDevice9_GetStreamSource(d, 0, &vb, &o0, &st0); r |= IDirect3DDevice9_GetIndices(d, &ib); r |= IDirect3DDevice9_GetVertexDeclaration(d, &dc); r |= IDirect3DDevice9_GetVertexShader(d, &vs); r |= IDirect3DDevice9_GetTexture(d, 0, &tx[0]); r |= IDirect3DDevice9_GetTexture(d, 1, &tx[1]);
    if (r || freq != 1 || !vb || !ib || !dc || !vs) goto drop;
    if (!pr.tinted) { pr.tinted = 1; Log("PROPS host tone_milli=%d %d %d %d", (int)(tone[0]*1000), (int)(tone[1]*1000), (int)(tone[2]*1000), (int)(tone[3]*1000)); }
    busy = 1; r = IDirect3DDevice9_SetVertexDeclaration(d, bd); r |= IDirect3DDevice9_SetVertexShader(d, pr.vs); r |= IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 24, pr.amb, 6); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 128, one, 1);
    for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    for (int i = 0; i < PR_ACTIVE; i++) { PrItem *q = &prItem[i]; if (!q->used) continue; float x = q->spot.p[0] - cam[0], y = q->spot.p[1] - cam[1], z = q->spot.p[2] - cam[2], H = prSize[q->spot.kind].h, p[16], w[12]; q->dist = sq(x*x + y*y + z*z);
        q->fade += q->dead ? -1/60.f : 1/60.f; if (q->fade > 1) q->fade = 1; if (q->fade <= 0 || q->dist > PR_FAR + 4) { q->used = 0; pr.count--; continue; }
        float g = (PR_FAR - q->dist)*(1/6.f); if (g > q->fade) g = q->fade; if (r || g <= 0) continue; g = g*g*(3 - 2*g);
        prMatrix(P, W, s2, &q->spot, (1 - g)*(H + .08f), p, w); float X = p[3] + p[2]*H*.5f, Y = p[7] + p[6]*H*.5f, Q = p[15] + p[14]*H*.5f, R = .7f; if (Q < -R || ab(X) > Q + R*(1 + sq(p[0]*p[0] + p[1]*p[1] + p[2]*p[2])) || ab(Y) > Q + R*(1 + sq(p[4]*p[4] + p[5]*p[5] + p[6]*p[6]))) continue;
        q->close = q->dist < PR_LOD + (q->close ? 1.f : 0); const PrGpu *m = &pr.g[q->spot.kind][!q->close];
        r = IDirect3DDevice9_SetVertexShaderConstantF(d, 0, p, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, w, 3); r |= IDirect3DDevice9_SetStreamSource(d, 0, m->v, 0, sizeof(V)); r |= IDirect3DDevice9_SetIndices(d, m->i);
        for (int k = 0; !r && k < 2; k++) { int from = k ? m->solid : 0, n = k ? m->nt - m->solid : m->solid; const BYTE *c = prMat[k ? PR_KINDS : q->spot.kind]; if (!n) break; r = IDirect3DDevice9_SetTexture(d, 0, (void *)pr.t[c[0]]); r |= IDirect3DDevice9_SetTexture(d, 1, (void *)pr.t[c[1]]); if (!r) r = base0(d, D3DPT_TRIANGLELIST, 0, 0, m->nv, 3*from, n); }
        if (!r) { pr.drawn++; pr.tris += m->nt; } }
    { HRESULT e = r; r = IDirect3DDevice9_SetTexture(d, 0, tx[0]); r |= IDirect3DDevice9_SetTexture(d, 1, tx[1]); for (int i = 0; i < 4; i++) r |= IDirect3DDevice9_SetSamplerState(d, i/2, i & 1 ? D3DSAMP_ADDRESSV : D3DSAMP_ADDRESSU, addr[i]);
      r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 128, tone, 1); r |= IDirect3DDevice9_SetPixelShaderConstantF(d, 24, amb, 6); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 0, P, 4); r |= IDirect3DDevice9_SetVertexShaderConstantF(d, 8, oldW, 3); r |= IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, cull);
      r |= IDirect3DDevice9_SetVertexShader(d, vs); r |= IDirect3DDevice9_SetIndices(d, ib); r |= IDirect3DDevice9_SetStreamSource(d, 0, vb, o0, st0); r |= IDirect3DDevice9_SetVertexDeclaration(d, dc); busy = 0;
      if (e || r) { pr.error = 1; Log("PROPS off: draw %x restore %x", e, r); } }
drop:
    DROP(vb); DROP(ib); DROP(dc); DROP(vs); DROP(tx[0]); DROP(tx[1]);
done:
    { int u = (int)((float)(unsigned)((tsc() - t0) >> 8)*256/4700); if (u > pr.us) pr.us = u; } prReport();
}
#endif
