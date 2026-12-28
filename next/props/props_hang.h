/* Что висит на стенах: фонарь на кованом кронштейне, верёвка с бельём, плющ под краем стены и вдоль угла.
   Чистый расчёт. Местные оси сетки: s вдоль стены, o наружу, z вверх; точка крепления в нуле. В вершине x = s, y = -o. */
#ifndef PROPS_HANG_H
#define PROPS_HANG_H
enum { PR_LANTERN = PR_KINDS, PR_LINEN, PR_IVY, PR_CREEPER, PR_ALL };
enum { PR_FWINDOW = 4 };
#define PR_CLEAR 3.05f      /* ниже этого над землёй торчать нечему: там руки и места хвата */
/* Полуширина вдоль стены, вылет, верх и низ от точки крепления. Сетка не выходит за них. */
static const struct { float s, o, up, down; } prHung[4] = { { .24f, .98f, .22f, .86f }, { 1.27f, .82f, .20f, 1.12f }, { .50f, .14f, .03f, 1.70f }, { .38f, .14f, .03f, 2.70f } };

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
static void prArm(PrMesh *m, float s, float out, int coarse, DWORD c) {      /* планка на стене, вынос и кованая подпорка */
    static const float X[3] = { 1, 0, 0 }; float p[20][3]; for (int i = 0; i < 20; i++) p[i][0] = s;
    prBox(m, s, -.012f, -.10f, .022f, .012f, .26f, .5f, c); prBox(m, s, -(out*.5f + .01f), 0, .012f, out*.5f, .012f, .5f, c);
    if (coarse) { p[0][1] = -.02f; p[0][2] = -.30f; p[1][1] = -out*.72f; p[1][2] = -.01f; prTube(m, p, 2, .010f, 4, X, c); return; }
    int n = prCurl(p, 13, out*.46f, -.36f, out*.44f, PR_PI, -PR_PI*.62f, 0); for (int i = 0; i < n; i++) p[i][2] = -.32f + (p[i][2] + .36f)*.66f; prTube(m, p, n, .010f, 4, X, c);
    prTube(m, p, prCurl(p, 12, out*.30f, -.105f, .085f, PR_PI*.5f, PR_PI*2.4f, .72f), .007f, 4, X, c);
    prTube(m, p, prCurl(p, 10, out - .035f, .055f, .055f, -PR_PI*.5f, PR_PI*2.2f, .70f), .007f, 4, X, c);
}
static void prShift(PrMesh *m, int from, float y, float z) { for (int i = from; i < m->nv; i++) { m->v[i].p[1] += y*PR_SC; m->v[i].p[2] += z*PR_SC; } }
/* Плющ: карточки с кусками карты aa762694, форму листа режет её альфа. Окна (x, y, ширина, высота на карте 512) выбраны так, чтобы край почти не резал листья. */
static const short prLeaves[12][4] = { { 336, 117, 48, 42 }, { 42, 39, 30, 36 }, { 270, 162, 54, 66 }, { 72, 24, 42, 42 }, { 225, 123, 30, 36 }, { 333, 450, 72, 36 }, { 378, 291, 30, 42 }, { 240, 66, 36, 60 }, { 63, 123, 30, 48 }, { 378, 66, 30, 60 }, { 39, 171, 30, 60 }, { 48, 291, 36, 54 } };
/* Ноль сетки — верх листвы. Под ним густой ком, книзу пряди редеют. Карточки идут от стены наружу: ближние к ней темнее. */
static void prIvy(PrMesh *m, int creeper, int coarse) {
    unsigned r = creeper ? 911 : 407; int strands = creeper ? 3 : 6, cards = coarse ? 118 : 262; float L = creeper ? 2.6f : 1.7f, W = creeper ? .36f : .49f, at[6], len[6], ph[6];
    for (int k = 0; k < strands; k++) { at[k] = .66f*W*(2*(k + .5f)/strands - 1); len[k] = L*(k == 1 ? 1 : .3f + .65f*prRnd(&r)); ph[k] = 6*prRnd(&r); }
#define SX(k, z) (at[k]*(1 + .15f*(z)/L) + .03f*sinf_((z)*5 + ph[k]))
    for (int k = 0; k < strands && !coarse; k++) for (int i = 0, b = m->nv; i <= 6; i++) { float z = -.1f - (.94f*len[k] - .1f)*i/6, t[3] = { 1, 0, 0 }; for (int e = 0; e < 2; e++) prVert(m, SX(k, z) + (e ? .006f : -.006f), -.02f, z, t, e ? .842f : .830f, -z*.7f, 0xB0B0B0); if (i) { int q = b + 2*i; prTri(m, q - 2, q, q + 1); prTri(m, q - 2, q + 1, q - 1); } }      /* стебель с той же карты */
    for (int i = 0; i < cards; i++) { static const float size[3] = { .95f, 1.25f, 1.65f }; const short *q = prLeaves[(int)(prRnd(&r)*11.99f)]; int k = (int)(prRnd(&r)*(strands - .01f)); float f = i/(float)cards, d = prRnd(&r), T = size[(int)(prRnd(&r)*2.99f)]*(coarse ? 1.55f : 1); d *= creeper ? .35f + .65f*d : d; T *= 1.1f - .35f*d;
        float w = q[2]*T/1024, h = q[3]*T/1024, wide = W*.62f*(1 - d)*(1 - d) + .035f, s = SX(k, -len[k]*d) + wide*(prRnd(&r) + prRnd(&r) - 1), z = -h*1.25f - (len[k] - 2.5f*h)*d - .15f*(s*s/(W*W)) - .1f*prRnd(&r)*(1 - d), o = .015f + .085f*f*(1 - .5f*d), roll = .9f*(prRnd(&r) - .5f), lift = .05f + .25f*prRnd(&r), C = prCos(roll), S = sinf_(roll), t[3] = { C, 0, S }, side = W - w - .4f*h; if (s > side) s = side; if (s < -side) s = -side;
        DWORD c = prShade(f > .7f && prRnd(&r) > .6f ? 0xF4FFC8 : 0xFFFFFF, .34f + .52f*f + .14f*prRnd(&r)); int b = m->nv; for (int j = 0; j < 4; j++) { float x = (j == 1 || j == 2 ? w : -w), y = j > 1 ? h : -h; prVert(m, s + x*C - y*S, -(o + lift*(h - y)*.5f), z + x*S + y*C, t, (q[0] + (x > 0 ? q[2] : 0))/512.f, (q[1] + (y > 0 ? 0 : q[3]))/512.f, c); }
        prTri(m, b, b + 1, b + 2); prTri(m, b, b + 2, b + 3); }
#undef SX
}
static void prBuildHung(PrMesh *m, int kind, int coarse) {
    const DWORD I = 0x9A948C, G = 0xFFC070; static const float X[3] = { 1, 0, 0 }, U[3] = { 0, 0, 1 }; m->nv = m->nt = m->solid = 0;
    if (kind == PR_LANTERN) { const float o = .74f; float p[3][3] = { { 0, -o, -.01f }, { 0, -o, -.10f }, { 0, -o, -.20f } }; prArm(m, 0, .80f, coarse, I); prTube(m, p, 3, .006f, 4, X, I);
        const PrRow cap[7] = { { 0, .470f, I }, { .150f, .470f, I }, { .155f, .485f, I }, { .090f, .555f, I }, { .040f, .590f, I }, { .030f, .620f, I }, { 0, .635f, I } }, base[6] = { { 0, .02f, I }, { .030f, .035f, I }, { .080f, .10f, I }, { .112f, .115f, I }, { .112f, .135f, I }, { 0, .135f, I } }, glass[4] = { { 0, .132f, G }, { .098f, .132f, G }, { .138f, .472f, G }, { 0, .472f, G } };
        int f = m->nv; prLathe(m, cap, 7, 6, 1, 2, 0); prLathe(m, base, 6, 6, 1, 2, 0);
        if (!coarse) for (int i = 0; i < 6; i++) { float a = i*(PR_PI/3), c = prCos(a), s = sinf_(a), q[2][3] = { { .106f*c, .106f*s, .13f }, { .146f*c, .146f*s, .475f } }, B[3] = { -s, c, 0 }; prTube(m, q, 2, .008f, 4, B, I); }
        m->solid = m->nt; int w = m->nv; prLathe(m, glass, 4, 6, 6, 1, 0); for (int i = w; i < m->nv; i++) ((short *)&m->v[i].uv)[1] = (short)((1 - (m->v[i].p[2]/PR_SC - .132f)/.34f)*2047.9f);      /* v 0..1 на всё стекло */
        prShift(m, f, -o, -.80f);
    } else if (kind == PR_LINEN) { float p[10][3]; int n = coarse ? 4 : 9; prArm(m, 1.15f, .70f, coarse, I);
#define LO(f) (.05f + .57f*(f))
#define LZ(f) (-.02f - .36f*(f)*(1 - (f)))
        for (int i = 0; i < n; i++) { float f = i/(float)(n - 1); p[i][0] = -1.15f + 2.30f*f; p[i][1] = -LO(f); p[i][2] = LZ(f); } prTube(m, p, n, .007f, 4, U, 0xB0A080); prBox(m, -1.15f, -.03f, -.02f, .012f, .03f, .012f, .5f, I); m->solid = m->nt;
        static const struct { float a, w, h; DWORD c; } C[3] = { { .13f, .19f, .62f, 0xE8DCC4 }, { .38f, .15f, .84f, 0xC4AA84 }, { .62f, .24f, .72f, 0xF4EEE2 } };
        for (int k = 0; k < 3; k++) { int nx = coarse ? 3 : 7, nz = coarse ? 2 : 5, b = m->nv; for (int j = 0; j <= nz; j++) for (int i = 0; i <= nx; i++) { float u = i/(float)nx, v = j/(float)nz, f = C[k].a + C[k].w*(u*(1 - .10f*v) + .05f*v), wave = v*(.042f*sinf_(u*13 + 2*k) + .018f*sinf_(u*5 + 3*v + k)), drop = v*C[k].h*(1 + .07f*sinf_(3*u + 2*k)), t[3] = { .971f, -.240f, 0 }; prVert(m, -1.15f + 2.30f*f + .24f*wave, -(LO(f) + .97f*wave), LZ(f) + .006f - drop, t, u*C[k].w*1.6f, v*C[k].h*.7f, C[k].c); }
            for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) { int a = b + j*(nx + 1) + i, c = a + nx + 1; prTri(m, a, c, c + 1); prTri(m, a, c + 1, a + 1); } }
#undef LO
#undef LZ
    } else prIvy(m, kind == PR_CREEPER, coarse);
    prNormals(m); for (int i = 0; i < m->nv; i++) m->v[i].ao = 0xE00000;
}

/* ---- где вешать ---- */
#define PR_LAMPS 160      /* из 256 квадратов по 8 м */
#define PR_EDGE .22f      /* край стены и карниз оставляем открытыми: за них хватаются */
/* Что положено месту по мировым координатам. -1 — ничего. В квадрате 8 м не больше одного фонаря и одной верёвки, плющ пучками. */
static int prHungKind(const PrSlot *s) {
    unsigned b = s->b; int k = s->k & 7, lamp = (b & 255) < PR_LAMPS ? (int)(b >> 8 & 7) : -9, line = (b >> 11 & 255) < 50 ? 2 + (int)(b >> 19 & 3) : -9; if (line - lamp < 3 && lamp - line < 3) line = -9;
    if (k == lamp) return PR_LANTERN; if (k == line) return PR_LINEN;
    int dl = k - lamp, dc = k - line; return (b >> 21 & 255) < 70 && (dl > 1 || dl < -1) && (dc > 2 || dc < -2) && (prHash(s->h ^ 0x77u) & 255) < 190 ? PR_IVY : -1; }
typedef struct { const PrFace *f; int n; const float *x, *w; float t[2]; } PrWall;      /* точка стены и её нормаль */
static void prOnWall(const PrWall *q, float s, float o, float z, float *p) { p[0] = q->x[0] + q->t[0]*s + q->w[0]*o; p[1] = q->x[1] + q->t[1]*s + q->w[1]*o; p[2] = z; }
/* Есть ли в коробке у стены треугольник с одним из признаков (0 — любой). По охватам, поэтому тонкое не проскочит. */
static int prInBox(const PrWall *q, float s0, float s1, float o0, float o1, float z0, float z1, int flag) {
    for (int i = 0; i < q->n; i++) { const PrFace *f = q->f + i; if (flag && !(f->flag & flag)) continue; float s[3], o[3]; if (prMax3(f->p[2], f->p[5], f->p[8]) < z0 || prMin3(f->p[2], f->p[5], f->p[8]) > z1) continue;
        for (int k = 0; k < 3; k++) { float x = f->p[3*k] - q->x[0], y = f->p[3*k+1] - q->x[1]; s[k] = x*q->t[0] + y*q->t[1]; o[k] = x*q->w[0] + y*q->w[1]; }
        if (prMax3(s[0], s[1], s[2]) > s0 && prMin3(s[0], s[1], s[2]) < s1 && prMax3(o[0], o[1], o[2]) > o0 && prMin3(o[0], o[1], o[2]) < o1) return 1; }
    return 0; }
/* Стена сплошная и плоская во всём прямоугольнике. */
static int prFlat(const PrWall *q, float s0, float s1, float z0, float z1) {
    int ns = fl((s1 - s0)/.3f) + 2, nz = fl((z1 - z0)/.3f) + 2; float in[3] = { -q->w[0], -q->w[1], 0 }, p[3], d;
    for (int i = 0; i < ns; i++) for (int j = 0; j < nz; j++) { prOnWall(q, s0 + (s1 - s0)*i/(ns - 1), .3f, z0 + (z1 - z0)*j/(nz - 1), p); int k = prRay(q->f, q->n, p, in, .7f, &d); if (k < 0) return PR_OPEN; if (q->f[k].flag & PR_FDOOR) return PR_DOORWAY; if (q->f[k].flag & PR_FWINDOW) return PR_GLAZED; if (ab(d - .3f) > .035f || ab(q->f[k].n[2]) > .1f) return PR_WALL; }
    return PR_OK; }
static int prFree(const PrWall *q, float z, float s0, float s1, float out, float up, float down) {      /* прямоугольник вокруг точки крепления на высоте z */
    if (prInBox(q, s0 - .45f, s1 + .45f, -1, 1.2f, z - down - .2f, z + up + .2f, PR_FDOOR | PR_FWINDOW)) return PR_GLAZED;
    int r = prFlat(q, s0, s1, z - down, z + up); if (r) return r;
    return prInBox(q, s0, s1, .04f, out + .1f, z - down, z + up, 0) ? PR_VOLUME : PR_OK; }
/* ceil: выше этой высоты сетки не читались. */
static int prHang(const PrFace *f, int nf, const PrSlot *s, float ceil, PrSpot *o) {
    int kind = prHungKind(s), r; if (kind < 0) return PR_RARE; float t[2] = { -s->n[1], s->n[0] }, z = -1e9f, p[3], d; PrWall q = { f, nf, s->x, s->n, { t[0], t[1] } };
    for (int i = 0; i < nf; i++) if (f[i].flag & PR_FGROUND && ab(f[i].n[2]) > .94f) { prOnWall(&q, 0, .35f, s->top, p); if (prRay(f + i, 1, p, prDown, 14, &d) >= 0 && s->top - d > z) z = s->top - d; }
    if (z < -1e8f) return PR_NODATA;
    float at = z + 4.15f + .35f*((s->h >> 17 & 255)/255.f), shift = 0; r = PR_WALL;
    if (kind == PR_IVY) { if (ceil < z + 3) return PR_NODATA; prOnWall(&q, 0, -.06f, ceil, p); int k = prRay(f, nf, p, prDown, ceil - z, &d); if (k < 0) return PR_NODATA; float top = ceil - d; if (ab(f[k].n[2]) < .95f || ceil - top < .5f) return PR_WALL; if (top < z + 2.5f) return PR_FLOOR;
        /* угол ближе метра: ползёт вдоль него, если хватает высоты */
        if (top - z > prHung[PR_CREEPER - PR_KINDS].down + .4f + PR_EDGE) for (int e = -1; e < 2 && !shift; e += 2) { float out[3] = { t[0]*e, t[1]*e, 0 }, in[3] = { -s->n[0], -s->n[1], 0 }, edge = 9; prOnWall(&q, 0, .1f, top - .6f, p); if (prRay(f, nf, p, out, 1, &d) >= 0) edge = d; else for (int j = 1; j <= 20 && edge > 8; j++) { prOnWall(&q, e*.05f*j, .1f, top - .6f, p); if (prRay(f, nf, p, in, .16f, &d) < 0) edge = .05f*(j - 1); }
            if (edge < 1) { shift = e*(edge - prHung[PR_CREEPER - PR_KINDS].s - .02f); if (ab(shift) < .001f) shift = .001f; kind = PR_CREEPER; } }
        const float S = prHung[kind - PR_KINDS].s, O = prHung[kind - PR_KINDS].o, D = prHung[kind - PR_KINDS].down;
        for (int i = 0; r && i < 28; i++) { at = top - PR_EDGE - .02f - .05f*i; if (at - D < z + .4f) return i ? r : PR_FLOOR; r = prFree(&q, at, shift - S, shift + S, O, PR_EDGE, D); }      /* карниз мешает — начинаем под ним */
    } else { const float S = prHung[kind - PR_KINDS].s, O = prHung[kind - PR_KINDS].o, U = prHung[kind - PR_KINDS].up, D = prHung[kind - PR_KINDS].down, base = at;
        /* окно или карниз мешает — ищем рядом. Порядок один и тот же, поэтому место не зависит от камеры. */
        for (int i = 0; r && i < 35; i++) { static const float up[5] = { 0, .4f, -.3f, .8f, 1.3f }; int j = i % 7; at = base + up[i/7]; shift = (j & 1 ? .35f : -.35f)*((j + 1)/2); if (at - D < z + PR_CLEAR || s->top < at - .6f) continue; r = prFree(&q, at, shift - S, shift + S, O, U + .1f, D); } }
    if (r) return r;
    for (int i = 0; i < 2; i++) { prOnWall(&q, shift, i ? 1.1f : .35f, at, p); if (prRay(f, nf, p, prDown, at + .2f - z, &d) < 0) return PR_NODATA; if (ab(at - d - z) > .12f) return PR_VOLUME; }      /* под местом улица, а не балкон */
    prOnWall(&q, shift, 0, at, o->p); o->c = t[0]; o->s = t[1]; o->g[0] = o->g[1] = 0; o->kind = kind; return PR_OK; }
#endif
