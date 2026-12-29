/* Что висит на стенах: фонарь на кованом кронштейне, верёвка с бельём, ткань через карниз, плющ от земли по стене и её выступам.
   Чистый расчёт. Местные оси сетки: s вдоль стены, o наружу, z вверх; точка крепления в нуле. В вершине x = s, y = -o. */
#ifndef PROPS_HANG_H
#define PROPS_HANG_H
enum { PR_LANTERN = PR_KINDS, PR_LINEN, PR_DRAPE, PR_IVY, PR_ALL };      /* с PR_DRAPE сетка своя у каждого предмета: она лежит на его стене */
enum { PR_FWINDOW = 4 };
#define PR_NEAR_FACES 12000
#define PR_CLEAR 3.05f      /* ниже этого над землёй торчать нечему: там руки и места хвата */
/* Полуширина вдоль стены, вылет, верх и низ от точки крепления. Сетка не выходит за них. */
static const struct { float s, o, up, down; } prHung[PR_ALL - PR_KINDS] = { { .17f, .43f, .10f, .80f }, { 1.02f, .24f, .06f, 1.12f }, { .52f, .48f, .05f, 1.15f }, { .80f, .60f, 2.95f, .20f } };

/* Трубка вдоль ломаной в плоскости с нормалью B, концы закрыты. */
static void prTube(PrMesh *m, float (*p)[3], int n, float r, int sides, const float *B, DWORD c) {
    int b = m->nv; float len = 0, T[3], N[3];
    for (int i = 0; i < n; i++) { int a = i ? i - 1 : 0, z = i + 1 < n ? i + 1 : i; for (int k = 0; k < 3; k++) T[k] = p[z][k] - p[a][k]; prUnit(T); prCross(N, B, T); prUnit(N); if (i) { float e[3]; for (int k = 0; k < 3; k++) e[k] = p[i][k] - p[i-1][k]; len += sq(prDot(e, e)); }
        for (int j = 0; j <= sides; j++) { float h = (j % sides)*(2*PR_PI/sides) + PR_PI/4, C = prCos(h), S = sinf_(h), q[3], t[3]; for (int k = 0; k < 3; k++) { q[k] = p[i][k] + r*(C*N[k] + S*B[k]); t[k] = C*B[k] - S*N[k]; } prVert(m, q[0], q[1], q[2], t, .25f*j/sides, -2*len, c); }
        for (int j = 0; i && j < sides; j++) { int a_ = b + (i - 1)*(sides + 1) + j, c_ = a_ + sides + 1; prTri(m, a_, a_ + 1, c_ + 1); prTri(m, a_, c_ + 1, c_); } }
    for (int e = 0; e < 2; e++) { int from = b + (e ? n - 1 : 0)*(sides + 1), f = m->nv; for (int k = 0; k < 3; k++) T[k] = e ? p[n-1][k] - p[n-2][k] : p[0][k] - p[1][k]; prUnit(T); float U[3]; prCross(U, T, B);
        for (int j = 0; j < sides; j++) { float u = 0, w = 0; for (int k = 0; k < 3; k++) { float q = m->v[from + j].p[k]/PR_SC - p[e ? n-1 : 0][k]; u += q*B[k]; w += q*U[k]; } int x = prVert(m, 0, 0, 0, B, 4*u, -4*w, c); for (int k = 0; k < 3; k++) m->v[x].p[k] = m->v[from + j].p[k]; }
        for (int j = 1; j + 1 < sides; j++) { if (e) prTri(m, f, f + j, f + j + 1); else prTri(m, f, f + j + 1, f + j); } }
}
/* Завиток: дуга, которая сворачивается спиралью. Плоскость стены и вылета. */
static int prCurl(float (*p)[3], int n, float o, float z, float r, float a, float turn, float shrink) {
    for (int i = 0; i < n; i++) { float f = i/(float)(n - 1), h = a + turn*f, q = r*(1 - shrink*f); p[i][1] = -(o + q*prCos(h)); p[i][2] = z + q*sinf_(h); } return n; }
/* Кронштейн не должен читаться как перекладина: тонкая дуга, прижатая к стене, без горизонтальных частей. */
static void prArm(PrMesh *m, float out, int coarse, DWORD c) {
    static const float X[3] = { 1, 0, 0 }; float p[12][3] = {{0}}; prBox(m, 0, -.010f, -.26f, .016f, .010f, .24f, .5f, c);
    int n = coarse ? 5 : 10; for (int i = 0; i < n; i++) { float a = PR_PI*.93f*i/(n - 1); p[i][1] = -(.012f + (out - .012f)*.5f*(1 - prCos(a))); p[i][2] = -.10f + .16f*sinf_(a); } prTube(m, p, n, .007f, 4, X, c); if (coarse) return;
    prTube(m, p, prCurl(p, 10, .085f, -.17f, .065f, PR_PI, PR_PI*1.9f, .72f), .005f, 4, X, c);
}
/* Снизу неба не видно. */
static void prSoot(PrMesh *m) { for (int i = 0; i < m->nv; i++) m->v[i].ao = (DWORD)(int)(235*(.76f + .24f*(((int)(m->v[i].n >> 16 & 255) - 127)*(.5f/127) + .5f))) << 16; }
static void prShift(PrMesh *m, int from, float y, float z) { for (int i = from; i < m->nv; i++) { m->v[i].p[1] += y*PR_SC; m->v[i].p[2] += z*PR_SC; } }
/* Плющ: карточки с кусками карты aa762694, форму листа режет её альфа. Окна (x, y, ширина, высота на карте 512) выбраны так, чтобы край почти не резал листья. */
static const short prLeaves[12][4] = { { 336, 117, 48, 42 }, { 42, 39, 30, 36 }, { 270, 162, 54, 66 }, { 72, 24, 42, 42 }, { 225, 123, 30, 36 }, { 333, 450, 72, 36 }, { 378, 291, 30, 42 }, { 240, 66, 36, 60 }, { 63, 123, 30, 48 }, { 378, 66, 30, 60 }, { 39, 171, 30, 60 }, { 48, 291, 36, 54 } };
static void prBuildHung(PrMesh *m, int kind, int coarse) {
    const DWORD I = 0x585450, G = 0xFFC070; static const float X[3] = { 1, 0, 0 }, U[3] = { 0, 0, 1 }; m->nv = m->nt = m->solid = 0;
    if (kind == PR_LANTERN) { const float o = .255f; float p[2][3] = { { 0, -o, -.06f }, { 0, -o, -.14f } }; prArm(m, o, coarse, I); prTube(m, p, 2, .005f, 4, X, I);
        const PrRow cap[7] = { { 0, .470f, I }, { .150f, .470f, I }, { .155f, .485f, I }, { .090f, .555f, I }, { .040f, .590f, I }, { .030f, .620f, I }, { 0, .635f, I } }, base[6] = { { 0, .02f, I }, { .030f, .035f, I }, { .080f, .10f, I }, { .112f, .115f, I }, { .112f, .135f, I }, { 0, .135f, I } }, glass[4] = { { 0, .132f, G }, { .098f, .132f, G }, { .138f, .472f, G }, { 0, .472f, G } };
        int f = m->nv; prLathe(m, cap, 7, 6, 1, 2, 0); prLathe(m, base, 6, 6, 1, 2, 0);
        if (!coarse) for (int i = 0; i < 6; i++) { float a = i*(PR_PI/3), c = prCos(a), s = sinf_(a), q[2][3] = { { .106f*c, .106f*s, .13f }, { .146f*c, .146f*s, .475f } }, B[3] = { -s, c, 0 }; prTube(m, q, 2, .008f, 4, B, I); }
        m->solid = m->nt; int w = m->nv; prLathe(m, glass, 4, 6, 6, 1, 0); for (int i = w; i < m->nv; i++) ((short *)&m->v[i].uv)[1] = (short)((1 - (m->v[i].p[2]/PR_SC - .132f)/.34f)*2047.9f);      /* v 0..1 на всё стекло */
        prShift(m, f, -o, -.76f);
    } else if (kind == PR_LINEN) { float p[13][3]; int n = coarse ? 7 : 13;      /* верёвка провисает и прижата к стене: не перекладина */
#define LO(f) (.055f + .06f*(f)*(1 - (f)))
#define LZ(f) (-.02f - .72f*(f)*(1 - (f)))
        for (int i = 0; i < n; i++) { float f = i/(float)(n - 1); p[i][0] = -.95f + 1.90f*f; p[i][1] = -LO(f); p[i][2] = LZ(f); } prTube(m, p, n, .004f, 4, U, 0x4A443C); for (int e = -1; e < 2; e += 2) prBox(m, .95f*e, -.028f, -.03f, .007f, .028f, .014f, .5f, I); m->solid = m->nt;
        static const struct { float a, w, h; DWORD c; } C[3] = { { .13f, .19f, .62f, 0xE8DCC4 }, { .38f, .15f, .84f, 0xC4AA84 }, { .62f, .24f, .72f, 0xF4EEE2 } };
        for (int k = 0; k < 3; k++) { int nx = coarse ? 3 : 7, nz = coarse ? 2 : 5, b = m->nv; for (int j = 0; j <= nz; j++) for (int i = 0; i <= nx; i++) { float u = i/(float)nx, v = j/(float)nz, f = C[k].a + C[k].w*(u*(1 - .10f*v) + .05f*v), wave = v*(.042f*sinf_(u*13 + 2*k) + .018f*sinf_(u*5 + 3*v + k)), drop = v*C[k].h*(1 + .07f*sinf_(3*u + 2*k)), t[3] = { 1, 0, 0 }; prVert(m, -.95f + 1.90f*f, -(LO(f) + .01f + (.6f + .4f*v)*wave + .03f*v), LZ(f) + .004f - drop, t, u*C[k].w*1.6f, v*C[k].h*.7f, prShade(C[k].c, .97f + 4.5f*wave)); }
            for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) { int a = b + j*(nx + 1) + i, c = a + nx + 1; prTri(m, a, c, c + 1); prTri(m, a, c + 1, a + 1); } }
#undef LO
#undef LZ
    }
    prNormals(m); prSoot(m);
}

/* ---- где вешать ---- */
#define PR_LAMPS 200      /* из 256 квадратов по 8 м */
#define PR_CLOTHS 13      /* из 256 свободных мест: только ткань через выступ, без опоры ничего */
#define PR_HOLD .30f      /* до любого выступа, проёма и края стены: это места хвата, они остаются на виду */
/* Что положено месту по мировым координатам. -1 — ничего. В квадрате 8 м не больше одного фонаря и одной верёвки, плющ пучками. */
static int prHungKind(const PrSlot *s) {
    unsigned b = s->b; int k = s->k & 7, lamp = (b & 255) < PR_LAMPS ? (int)(b >> 8 & 7) : -9, line = (b >> 11 & 255) < 50 ? 2 + (int)(b >> 19 & 3) : -9; if (line - lamp < 3 && lamp - line < 3) line = -9;
    if (k == lamp) return PR_LANTERN; if (k == line) return PR_LINEN;
    int dl = k - lamp, dc = k - line; return (b >> 21 & 255) < 70 && (dl > 1 || dl < -1) && (dc > 2 || dc < -2) && (prHash(s->h ^ 0x77u) & 255) < 190 ? PR_IVY : (prHash(s->h ^ 0x3Bu) & 255) < PR_CLOTHS ? PR_DRAPE : -1; }
typedef struct { const PrFace *f; int n; const float *x, *w; float t[2]; } PrWall;      /* точка стены и её нормаль */
static void prOnWall(const PrWall *q, float s, float o, float z, float *p) { p[0] = q->x[0] + q->t[0]*s + q->w[0]*o; p[1] = q->x[1] + q->t[1]*s + q->w[1]*o; p[2] = z; }
/* Есть ли в коробке у стены треугольник с одним из признаков (0 — любой). По охватам, поэтому тонкое не проскочит. */
static int prInBox(const PrWall *q, float s0, float s1, float o0, float o1, float z0, float z1, int flag) {
    for (int i = 0; i < q->n; i++) { const PrFace *f = q->f + i; if (flag && !(f->flag & flag)) continue; float s[3], o[3]; if (prMax3(f->p[2], f->p[5], f->p[8]) < z0 || prMin3(f->p[2], f->p[5], f->p[8]) > z1) continue;
        for (int k = 0; k < 3; k++) { float x = f->p[3*k] - q->x[0], y = f->p[3*k+1] - q->x[1]; s[k] = x*q->t[0] + y*q->t[1]; o[k] = x*q->w[0] + y*q->w[1]; }
        if (prMax3(s[0], s[1], s[2]) > s0 && prMin3(s[0], s[1], s[2]) < s1 && prMax3(o[0], o[1], o[2]) > o0 && prMin3(o[0], o[1], o[2]) < o1) return 1; }
    return 0; }
/* Часы поиска. prSlice — игра: после prEnd возвращаем PR_MORE, а prFrom и prCol помнят, где продолжать. Порядок вариантов тот же, поэтому и ответ тот же. Хотя бы один шаг делается всегда. */
enum { PR_MORE = 99 }; static int prSlice, prFrom, prCol; static unsigned long long prEnd; static int prLate(void) { return prSlice && tsc() > prEnd; }
static float prSpan[PR_NEAR_FACES][2];      /* охват вдоль стены для каждого отобранного треугольника */
static void prReach(const PrFace *f, const PrSlot *s, float *u) { float a[3]; for (int k = 0; k < 3; k++) a[k] = (f->p[3*k+1] - s->x[1])*s->n[0] - (f->p[3*k] - s->x[0])*s->n[1]; u[0] = prMin3(a[0], a[1], a[2]); u[1] = prMax3(a[0], a[1], a[2]); }
/* Коробка у стены, в которой ищем место: остальное лучам не нужно. */
static int prPick(const PrFace *f, const PrSlot *s, float z, int hung) { PrWall one = { f, 1, s->x, s->n, { -s->n[1], s->n[0] } }; return hung ? prInBox(&one, -3, 3, -1.4f, 1.7f, z - .6f, z + 7.9f, 0) : prInBox(&one, -1.8f, 1.8f, -1, 3.8f, z - 1, z + 3.6f, 0); }
/* Треугольники, задевающие коробку: лучи пойдут только по ним. */
static int prNarrow(const PrWall *q, float s0, float s1, float o0, float o1, float z0, float z1, PrFace *g) { int n = 0; for (int i = 0; i < q->n; i++) if (prSpan[i][1] >= s0 && prSpan[i][0] <= s1) { PrWall one = { q->f + i, 1, q->x, q->w, { q->t[0], q->t[1] } }; if (prInBox(&one, s0, s1, o0, o1, z0, z1, 0)) g[n++] = q->f[i]; } return n; }
/* Стена сплошная и плоская во всём прямоугольнике. */
static int prFlat(const PrWall *q, float s0, float s1, float z0, float z1) {
    int ns = fl((s1 - s0)/.3f) + 2, nz = fl((z1 - z0)/.3f) + 2; float in[3] = { -q->w[0], -q->w[1], 0 }, p[3], d;
    static PrFace g[PR_NEAR_FACES]; int n = 0; for (int i = 0; i < q->n; i++) { PrWall one = { q->f + i, 1, q->x, q->w, { q->t[0], q->t[1] } }; if (prInBox(&one, s0 - .01f, s1 + .01f, -.45f, .32f, z0 - .01f, z1 + .01f, 0)) g[n++] = q->f[i]; }
    for (int i = 0; i < ns; i++) for (int j = 0; j < nz; j++) { prOnWall(q, s0 + (s1 - s0)*i/(ns - 1), .3f, z0 + (z1 - z0)*j/(nz - 1), p); int k = prRay(g, n, p, in, .7f, &d); if (k < 0) return PR_OPEN; if (g[k].flag & PR_FDOOR) return PR_DOORWAY; if (g[k].flag & PR_FWINDOW) return PR_GLAZED; if (ab(d - .3f) > .035f || ab(g[k].n[2]) > .1f) return PR_WALL; }
    return PR_OK; }
/* Голая стена: в прямоугольнике с полями нет ни выступа, ни проёма, ни края. a, b — поля слева и справа, плющ у угла берёт одно нулевым. */
static int prBare(const PrWall *q, float s0, float s1, float z0, float z1, float a, float b, float lip) {
    if (prInBox(q, s0 - (a > 0 ? .45f : 0), s1 + (b > 0 ? .45f : 0), -1, 1.2f, z0 - PR_HOLD, z1 + PR_HOLD, PR_FDOOR | PR_FWINDOW)) return PR_GLAZED;
    if (prInBox(q, s0 - a, s1 + b, lip, 1.2f, z0, z1, 0)) return PR_VOLUME;      /* у игры есть зацепы с выступом всего 1,5 см */
    return prFlat(q, s0 - a, s1 + b, z0, z1); }
/* Уличный предмет: на него нельзя встать, поэтому не ставим туда, откуда начинают подъём. Над ним стена голая на 3 м. */
static int prStand(const PrFace *f, int nf, const PrSlot *s, int kind, PrSpot *o) {
    int r = prPlace(f, nf, s, kind, o); if (r) return r; PrWall q = { f, nf, s->x, s->n, { -s->n[1], s->n[0] } }; float w = prSize[o->kind].r, a = PR_HOLD, b = PR_HOLD, e[3], p[3], d;
    for (int i = 0; i < 2; i++) { for (int k = 0; k < 3; k++) e[k] = k == 2 ? 0 : i ? q.t[k] : -q.t[k]; prOnWall(&q, 0, w + .03f, o->p[2] + .3f, p); if (prRay(f, nf, p, e, w + .35f, &d) >= 0) *(i ? &b : &a) = 0; }      /* внутренний угол: соседняя стена не выступ */
    if (prInBox(&q, a ? -.68f : -w*.9f, b ? .68f : w*.9f, .035f, 1.2f, o->p[2] + .85f, o->p[2] + 3.15f, 0)) return PR_CLIMB;      /* под зацепом встают и прыгают: полоса шире самого предмета */
    return (r = prBare(&q, a ? -w : -w*.9f, b ? w : w*.9f, o->p[2] + .85f, o->p[2] + 3, a, b, .035f)) ? PR_CLIMB : PR_OK; }
/* Чуть в сторону, а если не лезет, предмет поуже. Причина отказа — от первого варианта. */
static int prStreetIn(const PrFace *f, int nf, const PrSlot *s, PrSpot *o) {
    static PrFace g[PR_NEAR_FACES]; static const float D[5] = { 0, .24f, -.24f, .44f, -.44f }; static int first; if (prSeldom(s)) return PR_RARE;
    for (int i = prSlice ? prFrom : 0, from = i; i < 15; i++) { if (i > from && prLate()) { prFrom = i; return PR_MORE; } int n = 0; for (int k = 0; k < nf; k++) if (prSpan[k][1] > D[i%5] - 1.15f && prSpan[k][0] < D[i%5] + 1.15f) g[n++] = f[k]; PrSlot q = *s; q.x[0] -= s->n[1]*D[i%5]; q.x[1] += s->n[0]*D[i%5]; int r = prStand(g, n, &q, prKind(s, i/5), o); if (!r) return PR_OK; if (!i) first = r; }
    return first; }
/* Кучка: соседи поменьше рядом с уже стоящим предметом. i чётное — сбоку у стены по тем же правилам, нечётное — перед ним на ровном полу, проход остаётся 1,8 м. */
enum { PR_MATES = 6 };
static int prMate(const PrFace *f, int nf, const PrSlot *s, const PrSpot *main, int i, PrSpot *o) {
    static const unsigned char K[8] = { PR_BASKET, PR_JUG, PR_SACK, PR_BASKET, PR_JUG, PR_PLANT, PR_CRATE, PR_BASKET }; unsigned h = prHash(s->h ^ (unsigned)(i + 1)*0x9E3779B1u); int kind = K[h & 7]; if (kind == main->kind) kind = kind == PR_JUG ? PR_BASKET : PR_JUG;
    const float *n = s->n; float R = prSize[main->kind].r, r = prSize[kind].r, side = ((s->h >> 5 ^ (unsigned)i >> 1) & 1) ? 1 : -1, t[2] = { -n[1]*side, n[0]*side }, d; PrSlot q = *s; q.h = h;
    if (!(i & 1)) { float a = R + r + .03f + .10f*((h >> 8 & 255)/255.f); q.x[0] = main->p[0] - n[0]*(R + .03f) + t[0]*a; q.x[1] = main->p[1] - n[1]*(R + .03f) + t[1]*a; return prStand(f, nf, &q, kind, o); }
    float a = R + r + .02f, b = .05f + .22f*((h >> 8 & 255)/255.f), c[3] = { main->p[0] + n[0]*a + t[0]*b, main->p[1] + n[1]*a + t[1]*b, 0 }, z = main->p[2], e; int k = prColumn(f, nf, c[0], c[1], z, &e); if (k < 0) return PR_NODATA; if (ab(e) > .06f || ab(f[k].n[2]) < .985f) return PR_STEP; z += e; c[2] = z; o->g[0] = o->g[1] = 0;
    for (int j = 0; j < 8; j++) { float v = j*(PR_PI/4), x = prCos(v), y = sinf_(v), w[3] = { x, y, 0 }; if (prColumn(f, nf, c[0] + r*x*.98f, c[1] + r*y*.98f, z, &e) < 0) return PR_NODATA; if (ab(e) > .035f) return PR_STEP; o->g[0] += e*x/(4*.98f*r); o->g[1] += e*y/(4*.98f*r); for (int l = 0; l < 2; l++) { float p[3] = { c[0], c[1], z + prSize[kind].h*(l ? .8f : .3f) }; if (prRay(f, nf, p, w, r, &d) >= 0) return PR_VOLUME; } }
    for (int j = 0; j < nf; j++) if (f[j].flag & PR_FDOOR) { const float *p = f[j].p; int away = 0; for (int l = 0; l < 2; l++) { float m = l ? 1.9f : r + .25f, u[3]; for (int v = 0; v < 3; v++) u[v] = (p[3*v] - c[0])*(l ? n[0] : t[0]) + (p[3*v+1] - c[1])*(l ? n[1] : t[1]); away |= prMax3(u[0], u[1], u[2]) < -m || prMin3(u[0], u[1], u[2]) > m; } if (!away) return PR_DOORWAY; }
    for (int j = -1; j < 2; j++) { float p[3] = { c[0] + t[0]*r*j, c[1] + t[1]*r*j, z + .5f }; if (prRay(f, nf, p, n, r + 1.8f, &d) >= 0) return PR_NARROW; }
    float v = (h >> 16 & 255)*(kind == PR_CRATE ? .12f/255 : 2*PR_PI/256), cs = prCos(v), sn = sinf_(v); o->kind = kind; o->p[0] = c[0]; o->p[1] = c[1]; o->p[2] = z; o->c = -n[1]*cs - n[0]*sn; o->s = n[0]*cs - n[1]*sn; return PR_OK; }
/* ---- поверхность стены ---- */
enum { PR_PTS = 170, PR_COLS = 9 };
typedef struct { int n; float o[PR_PTS], z[PR_PTS], a[PR_PTS]; } PrLine;      /* профиль снизу вверх: вынос, высота, длина пути */
static float prDepth(const PrWall *q, float s, float z) { float in[3] = { -q->w[0], -q->w[1], 0 }, p[3], d; prOnWall(q, s, .6f, z, p); return prRay(q->f, q->n, p, in, .75f, &d) < 0 ? -9 : .6f - d; }
static int prAdd(PrLine *l, float o, float z) { if (l->n == PR_PTS) return 0; int i = l->n++; l->o[i] = o; l->z[i] = z; l->a[i] = i ? l->a[i-1] + sq((o - l->o[i-1])*(o - l->o[i-1]) + (z - l->z[i-1])*(z - l->z[i-1])) : 0; return 1; }
/* Вверх по стене, под выступом наружу, по его лицу и по верху обратно. 1 — дошли до z1, 2 — стена прервалась или выступ глубже 42 см, но низ есть, 0 — нет и низа. */
static int prTrace(const PrWall *q, float s, float z0, float z1, PrLine *l) {
    static PrFace f[PR_NEAR_FACES]; PrWall c = { f, 0, q->x, q->w, { q->t[0], q->t[1] } }; for (int i = 0; i < q->n; i++) if (prSpan[i][0] < s + .01f && prSpan[i][1] > s - .01f) f[c.n++] = q->f[i]; q = &c;      /* лучей десятки, а столбец узкий */
    l->n = 0; float was = 0; for (int i = 0; ; i++) { float z = z0 + .05f*i; if (z > z1) return l->n > 2; float d = prDepth(q, s, z); if (d < -.08f || d > .42f) return l->n > 2 ? 2 : 0;
        if (i && ab(d - was) > .02f) { float a = z - .05f, b = z; for (int k = 0; k < 4; k++) { float c = (a + b)*.5f, e = prDepth(q, s, c); if (ab(e - was) < ab(e - d)) a = c; else b = c; } if (!prAdd(l, was, (a + b)*.5f) || !prAdd(l, d, (a + b)*.5f)) return 0; }
        if (!prAdd(l, d, z)) return 0; was = d; } }
/* Точка на пути a и направление пути (наружу, вверх). Ниже начала — прямо вниз. */
static void prAlong(const PrLine *l, float a, float *p, float *t) {
    if (a <= 0) { p[0] = l->o[0]; p[1] = l->z[0] + a; t[0] = 0; t[1] = 1; return; } int i = 1; while (i < l->n - 1 && l->a[i] < a) i++; float L = l->a[i] - l->a[i-1], k = L > 1e-5f ? (a - l->a[i-1])/L : 0; if (k > 1) k = 1;
    p[0] = l->o[i-1] + k*(l->o[i] - l->o[i-1]); p[1] = l->z[i-1] + k*(l->z[i] - l->z[i-1]); t[0] = L > 1e-5f ? (l->o[i] - l->o[i-1])/L : 0; t[1] = L > 1e-5f ? (l->z[i] - l->z[i-1])/L : 1; }
static int prStick(const PrLine *l, float a) { float p[2], u[2], t[2]; prAlong(l, a, p, t); for (int e = -1; e < 2; e += 2) { int lower = 0; for (int i = 1; i < 7; i++) { prAlong(l, a + .06f*e*i, u, t); lower |= u[0] < p[0] - .03f; } if (!lower) return 0; } return 1; }      /* узкий выступ: стена глубже и ниже, и выше */

static const struct { float s, h, lean, bare; int stems, wide; } prForm[6] = { { .34f, 2.85f, 0, .08f, 3, 0 }, { .30f, 2.2f, .1f, .13f, 3, 0 }, { .62f, 2.4f, .25f, .10f, 5, 0 }, { .78f, 2.85f, -.2f, .08f, 6, 1 }, { .72f, 1.8f, -.35f, .10f, 5, 1 }, { .76f, 2.1f, .4f, .07f, 5, 1 } };      /* wide: стебли выходят из земли вдоль всей стены, а не из одной точки */
/* Корень у самой земли, стебли идут вверх случайным шагом по поверхности стены. Листва гуще в нижней половине, к концам редеет, снаружи светлее.
   Под выступом листьев нет, на его лице и кромке мало: освещённый край и тень под ним остаются видны, а сам он выпирает. */
static void prIvy(PrMesh *m, int form, unsigned r, const PrLine *col, float mid) {
    const unsigned r0 = r >> 5; int stems = prForm[form].stems; float H = prForm[form].h, W = prForm[form].s, P[6][12][2], len[6], sum = 0, p[2], g[2], u[2], v[2]; r |= 1; m->nv = m->nt = m->solid = 0;
#define COL(s) (col + (int)(((s)/W + 1)*.5f*(PR_COLS - 1) + .5f))
    for (int k = 0; k < stems; k++) { float at = 2*(k + .5f)/stems - 1, s = prForm[form].wide ? W*(.72f*at + .25f*(prRnd(&r) - .5f)) : .05f*(k - .5f*(stems - 1)), a = -.14f, go = at*(prForm[form].wide ? .2f : .9f) + .5f*prForm[form].lean + .8f*(prRnd(&r) - .5f); len[k] = k == stems/2 ? 1 : .42f + .5f*prRnd(&r); sum += len[k];
        for (int j = 0; j < 12; j++) { P[k][j][0] = s; P[k][j][1] = a; float q = len[k]*H/11; go += (prForm[form].wide ? 1.5f : .7f)*(prRnd(&r) - .5f); if (s*go > 0 && ab(s) > .62f*W) go *= .2f; s += q*go*W/H*1.4f; a += q*(.8f + .3f*prRnd(&r)); if (s > .8f*W) s = .8f*W; if (s < -.8f*W) s = -.8f*W; }
        for (int j = 0; j < 15; j++) { int i = j*11/14 > 10 ? 10 : j*11/14; float x = j*11/14.f - i, at = P[k][i][1] + x*(P[k][i+1][1] - P[k][i][1]), w = .011f*(1 - .05f*j), t[3] = { 1, 0, 0 }; s = P[k][i][0] + x*(P[k][i+1][0] - P[k][i][0]); prAlong(COL(s), at, p, g);
            for (int e = 0; e < 2; e++) { int c = prVert(m, mid + s + (e ? w : -w), -(p[0] + .012f*g[1] + .004f), p[1] - .012f*g[0], t, (e ? 426 : 424)/512.f, (270 - 8*(j & 1))/512.f, 0xD8D0C8); float n[3] = { 0, -g[1], -g[0] }; m->v[c].n = prPack(n); } if (j) { int q = m->nv - 4; prTri(m, q, q + 1, q + 3); prTri(m, q, q + 3, q + 2); } } }
    for (int i = 0; i < 480 && m->nt < PR_MAXT - 1; i++) { static const float size[3] = { .95f, 1.25f, 1.65f }; const short *q = prLeaves[(int)(prRnd(&r)*11.99f)]; float pick = prRnd(&r)*sum, f = i*.61803f, d = prRnd(&r), T = size[(int)(prRnd(&r)*2.99f)], roll = 1.1f*(prRnd(&r) - .5f), lift = .05f + .25f*prRnd(&r), keep = prRnd(&r), side = prRnd(&r) + prRnd(&r) - 1, tint = prRnd(&r), up = prRnd(&r); f -= (int)f; int k = 0; while (k < stems - 1 && pick > len[k]) pick -= len[k++];
        d = prForm[form].bare + (1 - prForm[form].bare)*(prRnd(&r) < .4f ? d : .75f*d); T *= 1.1f - .4f*d; float at = 10.99f*d; int j = (int)at; at -= j; if (i < 120) T *= 1.3f; float w = q[2]*T/1024, h = q[3]*T/1024, s = P[k][j][0] + (P[k][j+1][0] - P[k][j][0])*at + (.035f + .30f*W*(d < .3f ? d/.3f : 1 - (d - .3f)/.7f))*side, a = P[k][j][1] + (P[k][j+1][1] - P[k][j][1])*at + .10f*(up - .5f), lim = W - w - .5f*h;
        if (i < 120) { float q = f*7.3f; q -= (int)q; s = prForm[form].wide ? (2*q - 1)*.92f*W : side*.55f*W; a = -.1f + (.62f + .30f*sinf_(5*s/W + (r0 & 7)))*up*(.4f + .6f*up)*(1 - .4f*ab(s)/W); }      /* подушка у земли: закрывает корни */
        if (s > lim) s = lim; if (s < -lim) s = -lim; if (a < h - .09f) a = h - .09f;      /* профиль начинается в 10 см от земли */ const PrLine *l = COL(s); prAlong(l, a, p, g); prAlong(l, a + .07f, u, v); if (g[0] > .5f || v[0] > .5f) continue; if (g[0] < -.5f ? keep > .5f : v[0] < -.5f ? keep > .14f : prStick(l, a) && keep > .34f) continue; if (p[1] + h + w > l->z[0] + H) continue;
        float n[3] = { 0, -g[1], -g[0] }, tu[3] = { 0, -g[0], g[1] }, C = prCos(roll), S = sinf_(roll), o = .014f + .08f*f*(1 - .5f*d), t[3], nn[3]; if (prStick(l, a)) o *= .4f, lift *= .4f; for (int e = 0; e < 3; e++) { t[e] = (e ? 0 : C) + S*tu[e]; nn[e] = n[e] + .5f*lift*tu[e]; } prUnit(nn);
        DWORD c = prShade(f > .7f && tint > .6f ? 0xF4FFC8 : 0xFFFFFF, .46f + .56f*f + .16f*up); int b = m->nv; for (int e = 0; e < 4; e++) { float x = (e == 1 || e == 2 ? w : -w), y = e > 1 ? h : -h, sx = x*C - y*S, sy = x*S + y*C, O = o + lift*(h - y)*.5f; int c_ = prVert(m, mid + s + sx, -p[0] + tu[1]*sy + n[1]*O, p[1] + tu[2]*sy + n[2]*O, t, (q[0] + (x > 0 ? q[2] : 0))/512.f, (q[1] + (y > 0 ? 0 : q[3]))/512.f, c); m->v[c_].n = prPack(nn); }
        prTri(m, b, b + 1, b + 2); prTri(m, b, b + 2, b + 3); }
#undef COL
}
/* Ткань через выступ: лежит на верху, туго перегнута на кромке, под выступом возвращается к стене и расходится складками. zt, zb — верх и низ выступа, F — его вынос. */
static void prDrape(PrMesh *m, unsigned r, const PrLine *l, float mid, float zt, float zb, float F, float inset, float L, float W) {
    static const DWORD dye[3] = { 0xE8DCC4, 0xC4AA84, 0xF4EEE2 }; DWORD c = dye[r % 3]; float ph = (r >> 4 & 255)*.0246f, rest = F < .08f ? .012f : .024f, wavy = F < .08f ? .5f : 1; enum { NX = 16, NY = 17 }; m->nv = m->nt = m->solid = 0; float path = 0, po = 0, pz = 0;
    for (int j = 0; j < NY; j++) { float o, z, x = 0, k = 1; if (j < 2) { o = F - inset*(1 - .5f*j); z = zt + .012f; k = .94f; } else if (j < 5) { static const float E[3][2] = { { -.004f, .012f }, { .009f, .006f }, { .014f, -.010f } }; o = F + E[j-2][0]; z = zt + E[j-2][1]; }
        else if (j < 8) { z = zt - .01f - (zt - .01f - zb)*(j - 4)/3; o = F + .014f; k = .93f - .03f*(j - 4); } else { x = (j - 7)/(float)(NY - 8); z = zb - (L - (zt - zb))*x*(.35f + .65f*x); float y = (zb - z)/.20f; if (y > 1) y = 1; y = y*y*(3 - 2*y); o = (F + .014f)*(1 - y) + rest*y; k = .62f + .30f*y; }
        for (int e = 0; j > 4 && e < l->n; e++) if (ab(l->z[e] - z) < .03f && l->o[e] + .012f > o) o = l->o[e] + .012f; if (j) path += sq((o - po)*(o - po) + (z - pz)*(z - pz)); po = o; pz = z;
        for (int i = 0; i <= NX; i++) { float u = 2*i/(float)NX - 1, s = W*u*(1 - .05f*x), wave = wavy*x*(.012f*sinf_(17*u*W + ph) + .005f*sinf_(37*u*W + 2*ph)) + (j > 7 ? (1 - x)*.0025f*sinf_(58*u*W + ph) : j > 4 ? .0012f*sinf_(58*u*W + ph) : 0), O = o + wave, t[3] = { 1, 0, 0 }; if (j > 7 && O < .009f) O = .009f; prVert(m, mid + s, -O, z - (j == NY - 1 ? .035f*(1 + sinf_(5*u + ph)) : 0), t, u*W*1.6f, path*.7f, prShade(c, k*(1 + (j > 7 ? 16*wave : 0)))); } }
    for (int j = 0; j + 1 < NY; j++) for (int i = 0; i < NX; i++) { int a = j*(NX + 1) + i, b = a + NX + 1; prTri(m, a, b, b + 1); prTri(m, a, b + 1, a + 1); }
    prNormals(m); prSoot(m);
}

/* Кладка и облицовка дают одному месту несколько плоскостей. Стена — та, что видна с улицы на высоте груди.
   Швы кладки лежат на той же сетке, что и места, и луч ровно по шву попадает или нет от округления, поэтому сдвигаемся с сетки на 14 мм. */
static int prSnap(const PrFace *f, int nf, PrSlot *s, float z) {
    PrWall q = { f, nf, s->x, s->n, { -s->n[1], s->n[0] } }; float d = prDepth(&q, .0137f, z + 1.5137f); if (ab(d) > .35f) return 0; for (int k = 0; k < 2; k++) s->x[k] = fl((s->x[k] + s->n[k]*d + q.t[k]*.0137f)*512 + .5f)/512.f; return 1; }
/* Ткань: ближайший снизу выступ, который прямо тянется на всю её ширину, а под ним голая стена. */
static int prCloth(const PrWall *q, const PrSlot *s, float z, float mid, float W, PrMesh *m, float *at) {
    static PrLine l; static PrFace g[PR_NEAR_FACES]; PrWall near_ = *q; int i, r = PR_WALL; if (!prTrace(q, mid, z + 1.3f, z + 6, &l)) return PR_OPEN;
    near_.n = prNarrow(q, mid - W - .6f, mid + W + .6f, -1, 1.3f, z, z + 7, g); near_.f = g; q = &near_;
    for (i = 2; i < l.n; i++) { float zt = l.z[i], in = l.o[i-1] - l.o[i], F = l.o[i-1], zb; if (zt < z + 2.1f || in < .035f || l.z[i] - l.z[i-1] > .002f) continue; int j = i - 1; while (j > 0 && l.o[j] > .03f) { if (l.o[j] > F) F = l.o[j]; j--; } zb = l.z[j]; if (!j || F < .05f || F > .38f || zt - zb > .22f || l.o[j] < -.03f) continue;
        float L = zt - zb + .42f + .40f*((s->h >> 9 & 255)/255.f), dm = prDepth(q, mid, (zt + zb)*.5f); int ok = 1; for (int e = 0; e < 4 && ok; e++) { static const float X[4] = { -.49f, -.25f, .25f, .49f }; float x = mid + X[e]*W/.46f; ok = ab(prDepth(q, x, (zt + zb)*.5f) - dm) < .025f && prDepth(q, x, zt - .015f) > F - .06f && ab(prDepth(q, x, zt + .03f) - l.o[i]) < .03f && ab(prDepth(q, x, zb - .3f)) < .03f; } if (!ok) continue;
        if (prInBox(q, mid - W - .14f, mid + W + .14f, -1, 1.2f, zt - L - .1f, zt - .03f, PR_FDOOR | PR_FWINDOW)) { r = PR_GLAZED; continue; } if (prInBox(q, mid - W - .04f, mid + W + .04f, .05f, 1.2f, zt - L - .05f, zb - .03f, 0) || prInBox(q, mid - W - .04f, mid + W + .04f, F + .03f, 1.2f, zb, zt + .1f, 0)) { r = PR_VOLUME; continue; }
        *at = zt; if (m) { prDrape(m, s->h >> 7, &l, mid, zt, zb, F, in < .14f ? in : .14f, L, W); prShift(m, 0, 0, -zt); } return PR_OK; }
    return r; }
/* m — куда строить собственную сетку ткани или плюща, 0 — только проверить место. */
static int prHangIn(const PrFace *f, int nf, const PrSlot *s, float z, PrSpot *o, PrMesh *m) {
    int kind = prHungKind(s), r = PR_WALL; if (kind < 0) return PR_RARE; float p[3], d, at = 0, shift = 0; PrWall q = { f, nf, s->x, s->n, { -s->n[1], s->n[0] } }; const float *t = q.t;
    if (kind == PR_IVY) { static PrLine col[PR_COLS]; unsigned h = s->h >> 9; int form = 0; at = z;
        static PrFace g[PR_NEAR_FACES]; int from = prSlice ? prFrom : 0, col0 = prSlice ? prCol : 0;
        for (int i = from; r && i < 18; i++) { if (i > from) { col0 = 0; if (prLate()) { prFrom = i; prCol = 0; return PR_MORE; } } int e = i < 2 ? -1 : 1; float S; if (i < 4) { float out[3] = { t[0]*e, t[1]*e, 0 }, edge = 9; form = (h + i) & 1; prOnWall(&q, 0, .1f, z + 1.2f, p); PrWall a = q; a.f = g; a.n = prNarrow(&q, -1.05f, 1.05f, -.3f, .7f, z + 1.19f, z + 1.21f, g); if (prRay(g, a.n, p, out, 1, &d) >= 0) edge = d; else for (int j = 1; j <= 20 && edge > 8; j++) if (prDepth(&a, e*.05f*j, z + 1.2f) < -.05f) edge = .05f*(j - 1); if (edge > 1) continue; S = prForm[form].s; shift = e*(edge - S - .02f); }      /* угол ближе метра: узкая форма вплотную к нему */
            else { int j = (i - 4) % 7; form = i < 11 ? 2 + (int)(h & 3) : (int)(h & 1); S = prForm[form].s; shift = (j & 1 ? .35f : -.35f)*((j + 1)/2); }
            float H = prForm[form].h; if (prInBox(&q, shift - S - .12f, shift + S + .12f, -1, 1.2f, z, z + H + .1f, PR_FDOOR | PR_FWINDOW)) { r = PR_GLAZED; continue; } if (prInBox(&q, shift - S, shift + S, .43f, 1.2f, z + .12f, z + H + .1f, 0)) { r = PR_VOLUME; continue; }
            r = PR_OK; for (int c = col0; !r && c < PR_COLS; c++) { if (c > col0 && prLate()) { prFrom = i; prCol = c; return PR_MORE; } if (prTrace(&q, shift + S*.98f*(2*c/(float)(PR_COLS - 1) - 1), z + .1f, z + H + .1f, &col[c]) != 1) r = PR_OPEN; } if (!r && m && prSlice && col0 < PR_COLS) { prFrom = i; prCol = PR_COLS; return PR_MORE; } }      /* сетку строим отдельным кадром */
        if (!r && m) { prIvy(m, form, s->h, col, 0); prShift(m, 0, 0, -z); }
    } else {
        if (kind == PR_LINEN || kind == PR_DRAPE) for (int i = prSlice ? prFrom : 0, from = i; r && i < 10; i++) { if (i > from && prLate()) { prFrom = i; return PR_MORE; } int j = i % 5; shift = (j & 1 ? .4f : -.4f)*((j + 1)/2); r = prCloth(&q, s, z, shift, i < 5 ? .46f : .30f, m, &at); if (!r) { kind = PR_DRAPE; if (m) for (int k = 0; k < m->nv; k++) m->v[k].p[0] -= shift*PR_SC; } }
        if (r && kind == PR_DRAPE) return r;
        const float S = prHung[kind - PR_KINDS].s, U = prHung[kind - PR_KINDS].up, D = prHung[kind - PR_KINDS].down, base = z + 4.05f + .35f*((s->h >> 17 & 255)/255.f);
        /* окно или карниз мешает — ищем рядом. Порядок один и тот же, поэтому место не зависит от камеры. */
        int from = prSlice && prFrom > 10 ? prFrom - 10 : 0; for (int i = from; r && i < 55; i++) { if (i > from && prLate()) { prFrom = i + 10; return PR_MORE; } static const float up[5] = { 0, .4f, -.2f, .8f, 1.3f }; int j = i % 11; at = base + up[i/11]; shift = (j & 1 ? .35f : -.35f)*((j + 1)/2); if (at - D < z + PR_CLEAR) continue; r = prBare(&q, shift - S, shift + S, at - D - PR_HOLD, at + U + PR_HOLD, kind == PR_LINEN ? .38f : PR_HOLD, kind == PR_LINEN ? .38f : PR_HOLD, .012f); } }
    if (r) return r;
    for (int i = kind != PR_IVY; i < 3; i++) { float y = i ? at > z + 1 ? at : z + 1 : z + .25f; prOnWall(&q, shift, i ? .55f*i : .05f, y, p); if (prRay(f, nf, p, prDown, y + .3f - z, &d) < 0) return PR_NODATA; if (ab(y - d - z) > PR_CURB) return PR_VOLUME; }      /* под местом улица, а не балкон */
    prOnWall(&q, shift, 0, at, o->p); o->c = t[0]; o->s = t[1]; o->g[0] = o->g[1] = 0; o->kind = kind; return PR_OK; }
#endif
