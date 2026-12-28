/* Процедурные сетки предметов: чистый расчёт, его же гоняет test_props.c.
   Вершины в виде V из blades.c (место в метрах*262136), +z вверх, низ на z = 0. */
#ifndef PROPS_MESH_H
#define PROPS_MESH_H
enum { PR_BARREL, PR_CRATE, PR_PLANT, PR_SACK, PR_ROPE, PR_BASKET, PR_JUG, PR_BOARDS, PR_KINDS };
enum { PR_MAXV = 1800, PR_MAXT = 600 };
#define PR_SC 262136.f
#define PR_PI 3.14159265f
/* Радиус до стены и высота. Сетка не выходит за них. */
static const struct { float r, h; } prSize[PR_KINDS] = { { .33f, .85f }, { .36f, .64f }, { .30f, .78f }, { .33f, .70f }, { .28f, .17f }, { .26f, .57f }, { .22f, .69f }, { .28f, 1.62f } };
typedef struct { V *v; unsigned short *i; float (*n)[3]; int nv, nt, solid; } PrMesh;      /* solid: треугольников замкнутых тел, дальше листва */
static float prCos(float a) { return sinf_(a + .5f*PR_PI); }
static unsigned prHash(unsigned h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; return h ^ h >> 16; }
static float prRnd(unsigned *s) { *s = prHash(*s + 0x9e3779b9u); return (*s >> 8)*(1.f/16777216); }
static float prDot(const float *a, const float *b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
static void prCross(float *o, const float *a, const float *b) { for (int k = 0; k < 3; k++) o[k] = a[(k+1)%3]*b[(k+2)%3] - a[(k+2)%3]*b[(k+1)%3]; }
static int prUnit(float *a) { float l = prDot(a, a); if (l < 1e-16f) return 0; l = 1/sq(l); for (int k = 0; k < 3; k++) a[k] *= l; return 1; }
static DWORD prPack(const float *a) { DWORD r = 0; for (int k = 0; k < 3; k++) r |= (DWORD)(int)(a[k]*127 + 127.5f) << 8*k; return r; }
static DWORD prShade(DWORD c, float k) { DWORD r = 0xFF000000u; for (int i = 0; i < 24; i += 8) { float q = (c >> i & 255)*k; r |= (DWORD)(q > 255 ? 255 : (int)q) << i; } return r; }
static int prVert(PrMesh *m, float x, float y, float z, const float *t, float u, float w, DWORD c) {
    V *v = m->v + m->nv; v->p[0] = x*PR_SC; v->p[1] = y*PR_SC; v->p[2] = z*PR_SC;
    v->n = 0; v->t = prPack(t); v->c = c | 0xFF000000u;
    v->uv = (DWORD)(unsigned short)(short)(int)(u*2047.9f) | (DWORD)(unsigned short)(short)(int)(w*2047.9f) << 16;      /* SHORT2N, шейдер умножает на 16 */
    v->ao = 0xE00000;      /* у уличных пересчитает prGrime */
    return m->nv++;
}
static void prTri(PrMesh *m, int a, int b, int c) {
    const float *p = m->v[a].p, *q = m->v[b].p, *r = m->v[c].p; float e[3], f[3], n[3];
    for (int k = 0; k < 3; k++) { e[k] = (q[k] - p[k])/PR_SC; f[k] = (r[k] - p[k])/PR_SC; } prCross(n, e, f);
    if (prDot(n, n) < 1e-14f) return;      /* полюс */
    unsigned short *i = m->i + 3*m->nt++; i[0] = (unsigned short)a; i[1] = (unsigned short)b; i[2] = (unsigned short)c;
}
/* Запечённый свет неба: снизу и у земли его меньше, а грязь у земли темнит и освещённую сторону. Без этого в тени предмет одинаково светлый со всех сторон: свет неба там почти ровный. */
static void prGrime(PrMesh *m) {
    for (int i = 0; i < m->nv; i++) { V *v = m->v + i; float z = v->p[2]/PR_SC, up = ((int)(v->n >> 16 & 255) - 127)*(.5f/127) + .5f, a = z*2.6f, g = z*5; if (a > 1) a = 1; if (g > 1) g = 1; v->ao = (DWORD)(int)(255*(.72f + .28f*up)*(.62f + .38f*a)) << 16; v->c = prShade(v->c, .80f + .20f*g*(2 - g)); }
}
/* Мешок: тугие складки у завязки, осевшее брюхо, шов сбоку. Впадины складок темнее. */
static void prSack(PrMesh *m, int coarse) {
    static const float P[12][3] = { { 0, 0, 1 }, { .20f, .004f, 1 }, { .262f, .05f, .97f }, { .286f, .13f, 1 }, { .288f, .22f, 1 }, { .270f, .31f, 1 }, { .232f, .39f, .98f }, { .170f, .47f, .94f }, { .092f, .545f, .86f }, { .046f, .580f, .50f }, { .060f, .612f, .92f }, { 0, .695f, .75f } };      /* радиус, высота, яркость */
    static const unsigned char row[2][15] = { { 0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 10, 10, 11 }, { 0, 1, 1, 3, 5, 7, 9, 9, 10, 10, 11 } };      /* дважды — излом: у каждой стороны своя нормаль */ int rows = coarse ? 11 : 15, seg = coarse ? 14 : 24, b = m->nv;
    for (int j = 0; j < rows; j++) { const float *q = P[row[coarse][j]]; float z = q[1], pl = (z - .30f)*4.2f, sag = z*(.42f - z)*22; if (pl < 0) pl = 0; if (pl > 1) pl = 1; if (sag < 0) sag = 0;
        for (int i = 0; i <= seg; i++) { float a = (i % seg)*(2*PR_PI/seg), fold = sinf_(8*a + 5*z) + .5f*sinf_(5*a - 11*z), dent = sinf_(3*a + 9*z) + .7f*sinf_(2*a - 13*z + 1), w = .085f*pl*fold + .032f*sag*dent, r = q[0]*(1 + w), t[3] = { -sinf_(a), prCos(a), 0 }, k = q[2]*(1 + 1.9f*w); if (i % seg == 0) k *= .80f; if (r > .315f) r = .315f; prVert(m, r*prCos(a) + (z > .40f ? .4f*(z - .40f) : 0), r*sinf_(a), z, t, 2.f*i/seg, -z*1.25f, prShade(row[coarse][j] == 9 ? 0x8A7050 : 0xFFF2DC, k > 1 ? 1 : k)); } }
    for (int j = 0; j + 1 < rows; j++) for (int i = 0; i < seg; i++) { int a = b + j*(seg + 1) + i, c = a + seg + 1; prTri(m, a, a + 1, c + 1); prTri(m, a, c + 1, c); }
}
/* Гладко там, где соседние грани расходятся меньше чем на 53°. */
static void prNormals(PrMesh *m) {
    float (*n)[3] = m->n; for (int i = 0; i < m->nv; i++) n[i][0] = n[i][1] = n[i][2] = 0;
    for (int t = 0; t < m->nt; t++) { const unsigned short *x = m->i + 3*t; float e[3], f[3], g[3]; for (int k = 0; k < 3; k++) { e[k] = (m->v[x[1]].p[k] - m->v[x[0]].p[k])/PR_SC; f[k] = (m->v[x[2]].p[k] - m->v[x[0]].p[k])/PR_SC; } prCross(g, e, f); for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) n[x[j]][k] += g[k]; }
    for (int i = 0; i < m->nv; i++) { float u[3] = { n[i][0], n[i][1], n[i][2] }, s[3] = { u[0], u[1], u[2] }, t[3]; if (!prUnit(u)) { u[2] = s[2] = 1; }
        for (int j = 0; j < m->nv; j++) if (j != i && m->v[j].p[0] == m->v[i].p[0] && m->v[j].p[1] == m->v[i].p[1] && m->v[j].p[2] == m->v[i].p[2]) { float w[3] = { n[j][0], n[j][1], n[j][2] }; if (prUnit(w) && prDot(w, u) > .6f) for (int k = 0; k < 3; k++) s[k] += n[j][k]; }
        prUnit(s); m->v[i].n = prPack(s);
        for (int k = 0; k < 3; k++) t[k] = ((int)(m->v[i].t >> 8*k & 255) - 127)*(1/127.f);
        float q = prDot(t, s); for (int k = 0; k < 3; k++) t[k] -= q*s[k];
        if (prUnit(t)) m->v[i].t = prPack(t); }
}
typedef struct { float r, z; DWORD c; } PrRow;
/* Тело вращения. Цвет отрезка берётся от его нижнего конца. lump — вмятины мешка. */
static void prLathe(PrMesh *m, const PrRow *p, int rows, int seg, float ru, float vs, float lump) {
    for (int j = 0; j + 1 < rows; j++) { int b = m->nv; float dr = p[j+1].r - p[j].r, dz = p[j+1].z - p[j].z; int cap = ab(dz) < .3f*ab(dr);
        for (int e = 0; e < 2; e++) for (int i = 0; i <= seg; i++) { const PrRow *q = p + j + e; float a = (i % seg)*(2*PR_PI/seg), c = prCos(a), s = sinf_(a), r = q->r*(1 + lump*(sinf_(3*a + 9*q->z) + .6f*sinf_(5*a - 14*q->z))), x = r*c, y = r*s, t[3] = { -s, c, 0 };
            if (cap) { t[0] = 1; t[1] = 0; prVert(m, x, y, q->z, t, x*1.5f, dr < 0 ? -y*1.5f : y*1.5f, p[j].c); }
            else prVert(m, x, y, q->z, t, ru*i/seg, (dz < 0 ? q->z : -q->z)*vs, p[j].c); }
        for (int i = 0; i < seg; i++) { int a = b + i, c = b + seg + 1 + i; prTri(m, a, a + 1, c + 1); prTri(m, a, c + 1, c); } }
}
/* Брус. span > 0: развёртка в метрах/span вдоль длинной стороны, иначе картинка целиком на каждую грань. */
static void prBox(PrMesh *m, float cx, float cy, float cz, float hx, float hy, float hz, float span, DWORD c) {
    const float h[3] = { hx, hy, hz }, o[3] = { cx, cy, cz };
    for (int f = 0; f < 6; f++) { int k = f/2, base = m->nv; float n[3] = {0}, t[3], b[3], up[3] = { 0, 0, 1 }; n[k] = f & 1 ? 1 : -1; if (k == 2) { t[0] = 1; t[1] = t[2] = 0; } else prCross(t, up, n); prCross(b, n, t);
        float ht = ab(t[0])*hx + ab(t[1])*hy + ab(t[2])*hz, hb = ab(b[0])*hx + ab(b[1])*hy + ab(b[2])*hz;
        for (int i = 0; i < 4; i++) { float s = i == 1 || i == 2 ? 1 : -1, w = i > 1 ? 1 : -1, p[3], u = (s + 1)*.5f, v = (1 - w)*.5f; for (int q = 0; q < 3; q++) p[q] = o[q] + n[q]*h[k] + t[q]*s*ht + b[q]*w*hb;
            if (span > 0) { float g[3] = { t[0], t[1], t[2] }; u = .01f + .10f*u; v *= 2*hb/span; if (ht > hb) { u = (s + 1)*.5f*2*ht/span; v = .01f + .10f*(1 - w)*.5f; for (int q = 0; q < 3; q++) g[q] = t[q]; } prVert(m, p[0], p[1], p[2], g, u, v, c); }
            else prVert(m, p[0], p[1], p[2], t, u, v, c); }
        prTri(m, base, base + 1, base + 2); prTri(m, base, base + 2, base + 3); }
}
static void prTorus(PrMesh *m, float R, float r, float z, int seg, int side, float phase) {
    int b = m->nv; for (int i = 0; i <= seg; i++) for (int j = 0; j <= side; j++) { float a = (i % seg)*(2*PR_PI/seg) + phase, h = (j % side)*(2*PR_PI/side), c = prCos(a), s = sinf_(a), q = R + r*prCos(h), t[3] = { -s, c, 0 }; prVert(m, q*c, q*s, z + r*sinf_(h), t, 6.f*i/seg, .5f - .14f*j/side, 0xFFF0D8); }
    for (int i = 0; i < seg; i++) for (int j = 0; j < side; j++) { int a = b + i*(side + 1) + j, c = a + side + 1; prTri(m, a, c, c + 1); prTri(m, a, c + 1, a + 1); }
}
/* Листья и цветы: открытые лоскуты, рисуются с двух сторон. */
static void prFoliage(PrMesh *m, int leaves, int flowers, float z0) {
    unsigned s = 77; for (int k = 0; k < leaves + flowers; k++) { int fl_ = k >= leaves; float a = k*2.39996f + .5f*prRnd(&s), up = .25f + .7f*prRnd(&s), len = .15f + .11f*prRnd(&s), c = prCos(a), d = sinf_(a), out = len*(1.05f - .7f*up), hi = len*(.3f + 1.05f*up), r0 = .06f*prRnd(&s), t[3] = { -d, c, 0 }; if (!k) { up = 1; len = .31f; out = .35f*len; hi = 1.35f*len; } DWORD g = prShade(0x86A848, .6f + .4f*prRnd(&s));
        if (!fl_) { float w = .034f + .02f*prRnd(&s), q = r0 + .55f*out; int b = prVert(m, r0*c, r0*d, z0, t, 0, .3f, prShade(g, .55f)), l = prVert(m, q*c - w*d, q*d + w*c, z0 + hi*.6f, t, .12f, .15f, g), o = prVert(m, q*c + w*d, q*d - w*c, z0 + hi*.6f, t, -.12f, .15f, g), e = prVert(m, q*c, q*d, z0 + hi*.56f, t, 0, .15f, prShade(g, .8f)), p = prVert(m, (r0 + out)*c, (r0 + out)*d, z0 + hi*.85f, t, 0, 0, g); prTri(m, b, o, e); prTri(m, b, e, l); prTri(m, o, p, e); prTri(m, e, p, l); }
        else { float x = (r0 + .5f*out)*c, y = (r0 + .5f*out)*d, z = z0 + .11f + .13f*prRnd(&s), q[3] = { 1, 0, 0 }; int b = prVert(m, x, y, z, q, 0, 0, 0xE0B040); for (int i = 0; i < 5; i++) { float h = i*1.256637f + a; prVert(m, x + .034f*prCos(h), y + .034f*sinf_(h), z + .016f, q, .1f*prCos(h), .1f*sinf_(h), 0xD83018); } for (int i = 0; i < 5; i++) prTri(m, b, b + 1 + i, b + 1 + (i + 1)%5); } }
}
/* На верх предмета нельзя встать, поэтому ровного края там нет: горка плодов, ткань на поклаже, завязанный угол. */
static void prFruit(PrMesh *m, int coarse, float z0) {
    static const DWORD C[4] = { 0x9CB468, 0xD89048, 0xB4C480, 0xC8B060 }; int seg = coarse ? 5 : 6, low = coarse ? 4 : 6, mid = coarse ? 1 : 3;
    for (int i = 0; i < low + mid + 1; i++) { int top = i == low + mid; float a = i < low ? i*(2*PR_PI/low) + .3f : (i - low)*2.0944f, q = i < low ? .150f : top ? .012f : .080f, R = top ? .078f : i & 1 ? .092f : .086f, z = i < low ? z0 + .03f + .014f*(i & 1) : top ? z0 + .197f : z0 + .115f; DWORD c = C[i*7 % 4]; int from = m->nv;
        const PrRow p[4] = { { 0, -R, prShade(c, .6f) }, { .87f*R, -.5f*R, c }, { .87f*R, .5f*R, c }, { 0, R, c } }; prLathe(m, p, 4, seg, 1, 2, 0);
        for (int k = from; k < m->nv; k++) { V *v = m->v + k; float n[3] = { v->p[0], v->p[1], v->p[2] }, t[3]; for (int e = 0; e < 3; e++) n[e] /= PR_SC; prUnit(n); t[0] = -n[1]; t[1] = n[0]; t[2] = 0; if (!prUnit(t)) t[0] = 1; v->n = prPack(n); v->t = prPack(t); v->p[0] += q*prCos(a)*PR_SC; v->p[1] += q*sinf_(a)*PR_SC; v->p[2] += z*PR_SC; } }      /* нормаль шара: граней не видно */
}
#define PR_BOX .36f      /* ящик с тканью ниже 40 см, выше только горка плодов: сверху нет края, похожего на опору */
static void prCover(PrMesh *m, int n, float top) {
    static const float P[3][4] = { { .19f, .15f, .022f, .16f }, { .16f, -.17f, .018f, .14f }, { -.18f, -.12f, .024f, .17f } }; int b = m->nv; const float in = 1 - 2*(n/7)/(float)n;      /* место, высота и ширина бугров; сгиб ткани попадает на ряд сетки */
    for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) { float g[2] = { 2*i/(float)n - 1, 2*j/(float)n - 1 }, x[2], down = 0, z = 0, t[3] = { 1, 0, 0 }; for (int k = 0; k < 2; k++) { float a = ab(g[k]), e = a > in + .001f ? (a - in)/(1 - in) : 0; x[k] = (g[k] < 0 ? -1 : 1)*(e > 0 ? .306f + .006f*e : a/in*.306f); if (e > down) down = e; }
        float fold = down*(sinf_(23*(x[0] - x[1])) + .6f*sinf_(41*(x[0] + x[1]) + 1)); for (int k = 0; k < 2; k++) if (ab(g[k]) > in) x[k] += (g[k] < 0 ? -1 : 1)*.0034f*(fold + 1);      /* складки свеса */
        for (int k = 0; k < 3; k++) { float d = sq((x[0] - P[k][0])*(x[0] - P[k][0]) + (x[1] - P[k][1])*(x[1] - P[k][1]))/P[k][3], q = d < 1 ? P[k][2]*(.45f*(1 - d) + .75f*(1 - sq(d))) : 0; if (q > z) z = q; }
        z = down > 0 ? .004f - down*(.15f + .04f*sinf_(9*x[0] + 6*x[1])) : z + .006f; prVert(m, x[0], x[1], top + z, t, g[0]*.7f, -g[1]*.7f, prShade(0xE4CDB0, down > 0 ? .84f + .13f*fold : .80f + 1.2f*z)); }
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { int a = b + j*(n + 1) + i, c = a + n + 1; prTri(m, a, a + 1, c + 1); prTri(m, a, c + 1, c); }
}
/* coarse: дальний вариант с тем же силуэтом. */
static void prBuild(PrMesh *m, int kind, int coarse) {
    m->nv = m->nt = 0;
    if (kind == PR_BARREL) { PrRow p[24]; int n = 0; const DWORD W = 0xFFF0DC, H = 0x5A5450; static const float hoop[3] = { .07f, .22f, .46f };
#define BR(z) (.245f + .070f*(1 - ((z) - .285f)*((z) - .285f)/.0812f))
#define ROW(a, b, c_) { p[n].r = a; p[n].z = b; p[n++].c = c_; }
        ROW(0, 0, W) ROW(BR(0), 0, W)
        if (coarse) { ROW(BR(.15f), .15f, W) ROW(BR(.285f), .285f, W) ROW(BR(.43f), .43f, W) }
        else for (int k = 0; k < 3; k++) { float a = hoop[k], b = a + .045f; ROW(BR(a), a, H) ROW(BR(a) + .008f, a, H) ROW(BR(b) + .008f, b, H) ROW(BR(b), b, W) }
        ROW(BR(.57f), .57f, W) ROW(.222f, .57f, W) ROW(.222f, .53f, prShade(W, .5f)) ROW(0, .53f, prShade(W, .5f))
        prLathe(m, p, n, coarse ? 9 : 11, 3, .8f, 0);
#undef BR
    } else if (kind == PR_CRATE) { const DWORD C = 0xFFFFFF, F = 0xD0C4B8;
        if (coarse) prBox(m, 0, 0, .22f, .30f, .30f, .22f, 0, C);
        else { prBox(m, 0, 0, .22f, .285f, .285f, .205f, 0, C); for (int i = 0; i < 4; i++) { float x = i & 1 ? .275f : -.275f, y = i & 2 ? .275f : -.275f; prBox(m, x, y, .22f, .027f, .027f, .22f, .6f, F); prBox(m, 0, x, i & 2 ? .413f : .027f, .248f, .025f, .025f, .6f, F); prBox(m, x, 0, i & 2 ? .413f : .027f, .025f, .248f, .025f, .6f, F); } }
    } else if (kind == PR_PLANT) { PrRow p[16]; int n = 0; const DWORD C = 0xFFF0E0, S = 0x584030;
        ROW(0, 0, C) ROW(.13f, 0, C) if (!coarse) ROW(.185f, .10f, C) ROW(.215f, .22f, C) if (!coarse) ROW(.195f, .33f, C) ROW(.17f, .38f, C) ROW(.205f, .395f, C) ROW(.190f, .435f, C) ROW(.165f, .400f, S) ROW(0, .575f, S)      /* край острый, земля горкой: ровной площадки сверху нет */
        prLathe(m, p, n, coarse ? 9 : 14, 2, 2, 0);
    } else if (kind == PR_SACK) { prSack(m, coarse);
    } else if (kind == PR_BASKET) { PrRow p[8]; int n = 0; const DWORD C = 0xFFF4E0;
        ROW(0, 0, C) ROW(.165f, 0, C) if (!coarse) ROW(.205f, .13f, C) ROW(.225f, .25f, C) ROW(.238f, .265f, C) ROW(.225f, .285f, C) ROW(.200f, .24f, C) ROW(0, .24f, C)
        prLathe(m, p, n, coarse ? 9 : 14, 8, 5, 0);
    } else if (kind == PR_JUG) { PrRow p[14]; int n = 0; const DWORD C = 0xFFE0C8, S = 0x302018;
        ROW(0, 0, C) ROW(.095f, 0, C) if (!coarse) ROW(.165f, .13f, C) ROW(.205f, .28f, C) if (!coarse) ROW(.195f, .38f, C) ROW(.145f, .48f, C) ROW(.060f, .57f, C) if (!coarse) ROW(.050f, .61f, C) ROW(.070f, .66f, C) ROW(.045f, .655f, S) ROW(0, .58f, S)
        prLathe(m, p, n, coarse ? 9 : 14, 2, 2, 0);
    } else if (kind == PR_BOARDS) { static const float B[4][4] = { { -.135f, 1.38f, .02f, 0 }, { -.035f, 1.60f, -.03f, .020f }, { .060f, 1.12f, .04f, .003f }, { .135f, 1.27f, -.03f, .022f } };      /* место, длина, наклон вбок, слой: верхи вразнобой, ступени не выходит */
        for (int i = 0; i < 4; i++) { int from = m->nv; float L = B[i][1]; prBox(m, 0, 0, .5f*L, .046f + .006f*(i & 1), .011f, .5f*L, .6f, i & 1 ? 0xF0E0D0 : 0xD0C0B0);
            for (int k = from; k < m->nv; k++) { V *v = m->v + k; float z = v->p[2]/PR_SC, top = z > .5f*L ? .35f*v->p[0] : 0; v->p[0] += (B[i][0] + B[i][2]*z)*PR_SC; v->p[1] += (-.155f + .37f*z/L - B[i][3])*PR_SC; v->p[2] += top; } }
#undef ROW
    } else { static const float R[3] = { .215f, .20f, .212f }; for (int i = 0; i < 3; i++) prTorus(m, R[i], .027f, .027f + .046f*i, coarse ? 10 : 18, coarse ? 4 : 5, .3f*i); }
    if (kind == PR_CRATE) for (int i = 0; i < m->nv; i++) m->v[i].p[2] *= PR_BOX/.44f;
    m->solid = m->nt;
    if (kind == PR_CRATE) prCover(m, coarse ? 6 : 10, PR_BOX);
    if (kind == PR_PLANT) prFoliage(m, coarse ? 18 : 40, coarse ? 0 : 8, .39f);
    prNormals(m); if (kind == PR_BARREL) prFruit(m, coarse, .57f); if (kind == PR_BASKET) prFruit(m, coarse, .285f); if (kind == PR_CRATE) prFruit(m, coarse, PR_BOX - .012f); prGrime(m);
}
#endif
