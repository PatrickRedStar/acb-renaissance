/* ---- ткань. Игра сама считает плащ и полы, но грубо: ячейка 7 см, резиновая. Её точки G остаются ориентиром (тело и лошадь она уже обошла), а поверх своя ткань: сетка вчетверо гуще, нерастяжимая, с весом, встречным ветром и волнами.
   Один файл для игры и для стенда gfx/capetest.c; ничего из Windows здесь нет ---- */
#define CLS 800       /* до стольких частиц ткань не проходит сквозь себя */
#define CLV 700       /* вершин у родной сетки */
#define CLT 800       /* треугольников */
#define CLP 2400      /* частиц: точки + середины рёбер */
#ifndef CLBEND
#define CLBEND .9f    /* упругость на изгиб */
#endif
#ifndef CLDAMP
#define CLDAMP 2.8f
#endif
#ifndef CLLA
#define CLLA .62f
#define CLMU -.68f
#endif
#ifndef CLDT
#define CLDT .12f     /* с */
#endif
#ifndef CLDS
#define CLDS 2        /* сколько раз сгладить отход от ориентира: соседи не обгоняют друг друга */
#endif
#define CLE 1300      /* рёбер родной сетки */
typedef struct { float D, eps, air, flut; int sm; float lag; } ClPar;      /* насколько далеко можно уйти от ориентира внизу, насколько внутрь, сила ветра, волны; sm — разгладить движение игры (проходов), 0 — как есть; lag — инерция, с: рывки на каждый шаг гасятся */
typedef struct {
    int nv, nt, np0, ne, np, nc, nft, nrv, ready, seen; ClPar k; unsigned short rep[CLV], pt[CLV], tri[CLT][3];      /* вершина -> частица */
    unsigned short ea[CLE], eb[CLE]; float len[CLE], geo[CLP]; int cnt;
    struct { unsigned short a, b; float l, s; } c[CLE*4 + CLT*6]; unsigned short ft[CLT*4][3], rv[CLV + CLE*2][3], rt[CLT*4][3];      /* rv: вершина рисования: частица и две родные вершины, между которыми она лежит */
    int a0, a1; float yc, ys, lg[CLP][3], dl[CLP][3]; float x[CLP][3], y[CLP][3], o[CLP][3], g[CLP][3], g0[CLP][3], n[CLP][3], f[CLP][3], w[CLP], md[CLP], t, phs, vel[3]; unsigned char bd[CLP]; int self; unsigned char nb[CLS][CLS/8];      /* соседи по ткани: их друг от друга не расталкиваем */
} Cloth;
static float cl_sq(float v) { if (!(v > 0)) return 0; __asm__("sqrtss %0, %0" : "+x"(v)); return v; }
static float cl_wave(float x) { x -= (float)(int)x - (x < 0); x = x*4 - 2; float a = x < 0 ? -x : x; return x*(2 - a); }      /* синус без библиотеки: период 1 */
static int cl_edge(Cloth *c, int a, int b) { if (a > b) { int t = a; a = b; b = t; } for (int i = 0; i < c->ne; i++) if (c->ea[i] == a && c->eb[i] == b) return i; if (c->ne == CLE) return -1; c->ea[c->ne] = a; c->eb[c->ne] = b; return c->ne++; }
/* pos: точки игры (шаг st байт), ix: треугольники, geo: расстояние вершины по ткани от пришитого края, см (0 — пришита); len0: длины рёбер в покое, мм, в порядке обхода (или 0 — взять из позы) */
static int cl_make(Cloth *c, const unsigned char *pos, int st, int nv, const unsigned short *ix, int mi, int nt, const unsigned char *geo, const unsigned short *len0, int nlen, ClPar k) {
    if (nv > CLV || nt > CLT) return 0; __builtin_memset(c, 0, sizeof *c); c->nv = nv; c->nt = nt; c->k = k;
    #define CLG(i) ((const float *)(pos + (i)*st))
    for (int i = 0; i < nv; i++) { int j = 0; for (; j < i; j++) { const float *a = CLG(i), *b = CLG(j); if (c->rep[j] == j && a[0] == b[0] && a[1] == b[1] && a[2] == b[2]) break; } c->rep[i] = j; if (j == i) { c->pt[i] = c->np0; c->geo[c->np0++] = geo[i]*.01f; } else c->pt[i] = c->pt[j]; }
    for (int i = 0; i < nt; i++) for (int j = 0; j < 3; j++) { int v = ix[3*i + j] - mi; if (v < 0 || v >= nv) return 0; c->tri[i][j] = v; }
    static unsigned short vm[CLT][3]; int r = nv; for (int i = 0; i < nv; i++) { c->rv[i][0] = c->pt[i]; c->rv[i][1] = c->rv[i][2] = i; }
    for (int i = 0; i < nt; i++) for (int j = 0; j < 3; j++) { int a = c->tri[i][j], b = c->tri[i][(j+1)%3], e = cl_edge(c, c->pt[a], c->pt[b]), m = -1; if (e < 0) return 0; for (int q = nv; q < r && m < 0; q++) if ((c->rv[q][1] == a && c->rv[q][2] == b) || (c->rv[q][1] == b && c->rv[q][2] == a)) m = q; if (m < 0) { if (r == CLV + CLE*2) return 0; m = r++; c->rv[m][0] = e; c->rv[m][1] = a; c->rv[m][2] = b; } vm[i][j] = m; }
    c->np = c->np0 + c->ne; if (c->np > CLP || (nlen && nlen != c->ne)) return 0; c->nrv = r; for (int i = nv; i < r; i++) c->rv[i][0] += c->np0;
    for (int e = 0; e < c->ne; e++) { c->geo[c->np0 + e] = (c->geo[c->ea[e]] + c->geo[c->eb[e]])*.5f; if (nlen) c->len[e] = len0[e]*.001f; }
    if (!nlen) for (int i = 0; i < nt; i++) for (int j = 0; j < 3; j++) { const float *a = CLG(c->tri[i][j]), *b = CLG(c->tri[i][(j+1)%3]); float d[3] = { a[0]-b[0], a[1]-b[1], a[2]-b[2] }; c->len[cl_edge(c, c->pt[c->tri[i][j]], c->pt[c->tri[i][(j+1)%3]])] = cl_sq(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]); }
    #define CLC(A, B, L, S) { c->c[c->nc].a = A; c->c[c->nc].b = B; c->c[c->nc].l = L; c->c[c->nc++].s = S; }
    for (int e = 0; e < c->ne; e++) { int m = c->np0 + e; CLC(c->ea[e], m, c->len[e]*.5f, 1) CLC(m, c->eb[e], c->len[e]*.5f, 1) CLC(c->ea[e], c->eb[e], c->len[e], .6f) }      /* длинная связь держит изгиб */
    for (int i = 0; i < nt; i++) { int e[3], v[3]; for (int j = 0; j < 3; j++) { v[j] = c->pt[c->tri[i][j]]; e[j] = cl_edge(c, v[j], c->pt[c->tri[i][(j+1)%3]]); } for (int j = 0; j < 3; j++) CLC(c->np0 + e[j], c->np0 + e[(j+1)%3], c->len[e[(j+2)%3]]*.5f, .8f)
        for (int j = 0; j < 3; j++) CLC(v[j], c->np0 + e[(j+1)%3], cl_sq(.5f*(c->len[e[j]]*c->len[e[j]] + c->len[e[(j+2)%3]]*c->len[e[(j+2)%3]]) - .25f*c->len[e[(j+1)%3]]*c->len[e[(j+1)%3]]), .25f)
        int M[3] = { c->np0 + e[0], c->np0 + e[1], c->np0 + e[2] }, T[4][3] = { { v[0], M[0], M[2] }, { M[0], v[1], M[1] }, { M[2], M[1], v[2] }, { M[0], M[1], M[2] } }; int *t = 0; (void)t; int R[3] = { vm[i][0], vm[i][1], vm[i][2] }, Q[4][3] = { { c->tri[i][0], R[0], R[2] }, { R[0], c->tri[i][1], R[1] }, { R[2], R[1], c->tri[i][2] }, { R[0], R[1], R[2] } }; for (int q = 0; q < 4; q++) { for (int j = 0; j < 3; j++) { c->ft[c->nft][j] = T[q][j]; c->rt[c->nft][j] = Q[q][j]; } c->nft++; } }
    static int op[CLE][2]; for (int e = 0; e < c->ne; e++) op[e][0] = op[e][1] = -1; for (int i = 0; i < nt; i++) for (int j = 0; j < 3; j++) { int v = c->pt[c->tri[i][(j+2)%3]], e = cl_edge(c, c->pt[c->tri[i][j]], c->pt[c->tri[i][(j+1)%3]]); op[e][op[e][0] >= 0] = v; }      /* изгиб: через ребро напротив друг друга */
    for (int e = 0; e < c->ne; e++) if (op[e][1] < 0) c->bd[c->ea[e]] = c->bd[c->eb[e]] = c->bd[c->np0 + e] = 1;      /* край: его не скругляем */
    for (int e = 0; e < c->ne; e++) if (op[e][1] >= 0) { int m = c->np0 + e; float L[2]; for (int q = 0; q < 2; q++) { float A = 0, B = 0; for (int z = 0; z < c->ne; z++) { if ((c->ea[z] == op[e][q] && c->eb[z] == c->ea[e]) || (c->eb[z] == op[e][q] && c->ea[z] == c->ea[e])) A = c->len[z]; if ((c->ea[z] == op[e][q] && c->eb[z] == c->eb[e]) || (c->eb[z] == op[e][q] && c->ea[z] == c->eb[e])) B = c->len[z]; } L[q] = cl_sq(.5f*(A*A + B*B) - .25f*c->len[e]*c->len[e]); } (void)m; CLC(op[e][0], op[e][1], (L[0] + L[1])*.97f, .3f) }
    for (int i = 0; i < c->np; i++) { float s = (c->geo[i] - .04f)/.85f; s = s < 0 ? 0 : s > 1 ? 1 : s; c->w[i] = c->geo[i] < .005f ? 0 : 1; c->md[i] = .004f + k.D*s*s*(3 - 2*s); }
    c->self = c->np <= CLS; if (c->self) { static unsigned char q[CLS][CLS/8]; for (int i = 0; i < c->np; i++) c->nb[i][i >> 3] |= 1 << (i & 7); for (int r = 0; r < 4; r++) { __builtin_memcpy(q, c->nb, sizeof q); for (int i = 0; i < c->nft; i++) for (int j = 0; j < 3; j++) { int a = c->ft[i][j], b = c->ft[i][(j+1)%3]; for (int z = 0; z < CLS/8; z++) c->nb[a][z] |= q[b][z], c->nb[b][z] |= q[a][z]; } } }
    return c->ready = 1;
}
static void cl_self(Cloth *c, float R) {   /* слои отталкиваются; сетка ячеек по 3 см */
    static short hd[4096], nx[CLS]; static int cx[CLS][3]; for (int i = 0; i < 4096; i++) hd[i] = -1; for (int i = 0; i < c->np; i++) { for (int j = 0; j < 3; j++) cx[i][j] = (int)((c->x[i][j] - c->g[0][j])*33.f + 1000); int h = (cx[i][0]*73 ^ cx[i][1]*179 ^ cx[i][2]*283) & 4095; nx[i] = hd[h]; hd[h] = i; }
    for (int i = 0; i < c->np; i++) if (c->w[i]) for (int a = -1; a < 2; a++) for (int b = -1; b < 2; b++) for (int e = -1; e < 2; e++) for (int k = hd[((cx[i][0]+a)*73 ^ (cx[i][1]+b)*179 ^ (cx[i][2]+e)*283) & 4095]; k >= 0; k = nx[k]) { if (k <= i || (c->nb[i][k >> 3] >> (k & 7) & 1)) continue; float d[3] = { c->x[k][0]-c->x[i][0], c->x[k][1]-c->x[i][1], c->x[k][2]-c->x[i][2] }, l = d[0]*d[0] + d[1]*d[1] + d[2]*d[2]; if (l > R*R || l < 1e-10f) continue; l = cl_sq(l); float q = (R - l)/l*.35f, W = c->w[i] + c->w[k]; q /= W; for (int j = 0; j < 3; j++) { float m = d[j]*q; c->x[i][j] -= m*c->w[i]; c->x[k][j] += m*c->w[k]; c->o[i][j] -= m*c->w[i]*.8f; c->o[k][j] += m*c->w[k]*.8f; } }
}
static void cl_target(Cloth *c, const unsigned char *pos, int st) { for (int i = 0; i < c->nv; i++) if (c->rep[i] == i) for (int j = 0; j < 3; j++) c->g[c->pt[i]][j] = CLG(i)[j]; for (int e = 0; e < c->ne; e++) for (int j = 0; j < 3; j++) c->g[c->np0 + e][j] = (c->g[c->ea[e]][j] + c->g[c->eb[e]][j])*.5f; }
static void cl_normals(Cloth *c, float (*x)[3], float (*n)[3]) { for (int i = 0; i < c->np; i++) n[i][0] = n[i][1] = n[i][2] = 0; for (int i = 0; i < c->nft; i++) { const unsigned short *t = c->ft[i]; float *a = x[t[0]], *b = x[t[1]], *q = x[t[2]], u[3] = { b[0]-a[0], b[1]-a[1], b[2]-a[2] }, v[3] = { q[0]-a[0], q[1]-a[1], q[2]-a[2] }, m[3] = { u[1]*v[2] - u[2]*v[1], u[2]*v[0] - u[0]*v[2], u[0]*v[1] - u[1]*v[0] }; for (int j = 0; j < 3; j++) for (int r = 0; r < 3; r++) n[t[j]][r] += m[r]; } }
/* среднее соседей; у края — только соседи по краю, иначе он втягивается */
static void cl_avg(Cloth *c, float (*x)[3], float (*o)[3]) {
    static float m[CLP]; for (int i = 0; i < c->np; i++) o[i][0] = o[i][1] = o[i][2] = m[i] = 0;
    for (int i = 0; i < c->nft; i++) { const unsigned short *t = c->ft[i]; for (int j = 0; j < 3; j++) { int u = t[j], v = t[(j+1)%3], U = c->bd[u], V = c->bd[v]; if (!U || V) { for (int r = 0; r < 3; r++) o[u][r] += x[v][r]; m[u]++; } if (!V || U) { for (int r = 0; r < 3; r++) o[v][r] += x[u][r]; m[v]++; } } }
    for (int i = 0; i < c->np; i++) for (int r = 0; r < 3; r++) o[i][r] = m[i] ? o[i][r]/m[i] : x[i][r]; }
/* мелкие изломы долой, размах и длина остаются (сглаживание Таубина: шаг вперёд, шаг назад) */
static void cl_calm(Cloth *c, int n) { static float a[CLP][3]; for (int k = 0; k < n; k++) for (int z = 0; z < 2; z++) { float q = z ? CLMU : CLLA; cl_avg(c, c->g, a); for (int i = 0; i < c->np; i++) if (c->w[i]) for (int r = 0; r < 3; r++) c->g[i][r] += (a[i][r] - c->g[i][r])*q; } }
/* движение игры с инерцией: в осях плеч (центр пришитого края, поворот вокруг вертикали) точка догоняет цель тем позже, чем дальше она от пришитого края */
static void cl_lag(Cloth *c, float dt, int fresh) {
    float o[3] = {0}, n = 0; for (int i = 0; i < c->np; i++) if (!c->w[i]) { for (int j = 0; j < 3; j++) o[j] += c->g[i][j]; n++; } if (!n) return; for (int j = 0; j < 3; j++) o[j] /= n;
    if (fresh) { float m = -1; c->a0 = c->a1 = 0; for (int i = 0; i < c->np0; i++) if (!c->w[i]) for (int k = i + 1; k < c->np0; k++) if (!c->w[k]) { float x = c->g[i][0]-c->g[k][0], y = c->g[i][1]-c->g[k][1], d = x*x + y*y; if (d > m) m = d, c->a0 = i, c->a1 = k; } }
    float X = c->g[c->a1][0] - c->g[c->a0][0], Y = c->g[c->a1][1] - c->g[c->a0][1], l = cl_sq(X*X + Y*Y); if (l < 1e-4f) return; X /= l; Y /= l; float q = dt/(dt + c->k.lag*.6f); if (fresh) c->yc = X, c->ys = Y; else { c->yc += (X - c->yc)*q; c->ys += (Y - c->ys)*q; l = cl_sq(c->yc*c->yc + c->ys*c->ys); if (l < .2f) c->yc = X, c->ys = Y; else c->yc /= l, c->ys /= l; } X = c->yc; Y = c->ys;
    for (int i = 0; i < c->np; i++) { float d[3] = { c->g[i][0]-o[0], c->g[i][1]-o[1], c->g[i][2]-o[2] }, p[3] = { d[0]*X + d[1]*Y, d[1]*X - d[0]*Y, d[2] }; float s = c->geo[i]/.45f; if (s > 1) s = 1; s = s*s*(3 - 2*s); float a = fresh ? 1 : dt/(dt + c->k.lag*s); for (int j = 0; j < 3; j++) c->lg[i][j] += (p[j] - c->lg[i][j])*a; if (c->w[i]) { float *u = c->lg[i]; c->g[i][0] = o[0] + u[0]*X - u[1]*Y; c->g[i][1] = o[1] + u[1]*X + u[0]*Y; c->g[i][2] = o[2] + u[2]; } }
}
/* шаг: G уже положены cl_target(); side: +1, если нормаль сетки смотрит наружу */
static void cl_step(Cloth *c, float dt, float side) {
    if (c->k.lag > 0) { float o[3] = {0}, n = 0, z = 0; for (int i = 0; i < c->np; i++) if (!c->w[i]) { for (int j = 0; j < 3; j++) o[j] += c->g[i][j] - c->g0[i][j]; n++; } for (int j = 0; n && j < 3; j++) z += o[j]*o[j]/(n*n); cl_lag(c, dt < .004f ? .004f : dt > .034f ? .034f : dt, !c->seen || z > 1.f); }
    if (c->k.sm) cl_calm(c, c->k.sm);
    float jump = 0, V[3] = {0}; int np = 0; for (int i = 0; i < c->np; i++) if (!c->w[i]) { for (int j = 0; j < 3; j++) V[j] += c->g[i][j] - c->g0[i][j]; np++; } if (!np) return; for (int j = 0; j < 3; j++) { V[j] /= np; jump += V[j]*V[j]; }
    if (!c->seen || jump > 1.f) { for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) c->x[i][j] = c->y[i][j] = c->o[i][j] = c->g0[i][j] = c->g[i][j], c->dl[i][j] = 0; for (int j = 0; j < 3; j++) c->vel[j] = 0; c->seen = 1; cl_normals(c, c->x, c->n); return; }
    if (dt < .004f) dt = .004f; if (dt > .034f) dt = .034f; c->t += dt; if (c->t > 600) c->t -= 600; for (int j = 0; j < 3; j++) c->vel[j] += (V[j]/dt - c->vel[j])*(dt*6 > 1 ? 1 : dt*6); float sp = cl_sq(c->vel[0]*c->vel[0] + c->vel[1]*c->vel[1] + c->vel[2]*c->vel[2]); c->phs += dt*(.7f + .17f*(sp > 14 ? 14 : sp)); if (c->phs > 600) c->phs -= 600;      /* частота волны растёт со скоростью: шаг около 0,7 Гц, галоп около 2,7 */
    static float gn[CLP][3]; cl_normals(c, c->g, gn); for (int i = 0; i < c->np; i++) { float l = cl_sq(gn[i][0]*gn[i][0] + gn[i][1]*gn[i][1] + gn[i][2]*gn[i][2]); l = l > 1e-9f ? side/l : 0; for (int j = 0; j < 3; j++) gn[i][j] *= l, c->f[i][j] = 0; }
    const int S = c->self ? 4 : 2; float h = dt/S, ih = 1/h, gust = .5f + .5f*cl_wave(c->t*.13f) + .3f*cl_wave(c->t*.31f); float wind[3] = { .7f*gust, .45f*gust, 0 };
    for (int i = 0; i < c->nft; i++) { const unsigned short *t = c->ft[i]; float *a = c->x[t[0]], *b = c->x[t[1]], *q = c->x[t[2]], r[3], u[3], v[3], m[3], N, F; for (int j = 0; j < 3; j++) { u[j] = b[j] - a[j]; v[j] = q[j] - a[j]; r[j] = wind[j] - ((a[j] - c->o[t[0]][j]) + (b[j] - c->o[t[1]][j]) + (q[j] - c->o[t[2]][j]))*(ih/3); }
        m[0] = u[1]*v[2] - u[2]*v[1]; m[1] = u[2]*v[0] - u[0]*v[2]; m[2] = u[0]*v[1] - u[1]*v[0]; float A = cl_sq(m[0]*m[0] + m[1]*m[1] + m[2]*m[2]); if (A < 1e-8f) continue; for (int j = 0; j < 3; j++) m[j] /= A;
        float s = c->geo[t[0]], ph = c->phs - s*.95f, ed = (a[0] + a[1]*.7f)*1.7f; N = r[0]*m[0] + r[1]*m[1] + r[2]*m[2] + c->k.flut*((sp > 6 ? 6 + (sp - 6)*.25f : sp)*.24f + .12f)*s*(cl_wave(ph) + .45f*cl_wave(ph*1.7f + ed*.2f)); float R = cl_sq(r[0]*r[0] + r[1]*r[1] + r[2]*r[2]) + .4f; F = c->k.air*N*(R < 9 ? R : 9);
        for (int j = 0; j < 3; j++) for (int p = 0; p < 3; p++) c->f[t[p]][j] += (F*m[j] + c->k.air*.05f*R*r[j])*(1.f/6); }      /* на частицу приходится около шести треугольников: сила сразу делится на массу */
    float dmp = 1 - (c->k.sm ? 4.f : CLDAMP)*h; static float gs[CLP][3];
    for (int k = 1; k <= S; k++) { float q = (float)k/S; for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) { gs[i][j] = c->g0[i][j] + (c->g[i][j] - c->g0[i][j])*q; if (!c->w[i]) { c->x[i][j] = c->o[i][j] = gs[i][j]; continue; } float y = c->x[i][j], v = (y - c->o[i][j])*dmp, a = c->f[i][j] - (j == 2 ? 9.8f : 0); if (a > 160) a = 160; if (a < -160) a = -160; c->o[i][j] = y; c->x[i][j] = y + v + a*h*h; }
        for (int r = 0; r < 2; r++) for (int i = 0; i < c->nc; i++) { int A = c->c[i].a, B = c->c[i].b; float *a = c->x[A], *b = c->x[B], W = c->w[A] + c->w[B]; if (!W) continue; float d[3] = { b[0]-a[0], b[1]-a[1], b[2]-a[2] }, l2 = d[0]*d[0] + d[1]*d[1] + d[2]*d[2], L = c->c[i].l; if (l2 < 1e-10f) continue; float l = cl_sq(l2), e = (l - L)/l*c->c[i].s; if (l < L) e *= c->c[i].s < .7f ? CLBEND : .8f; e /= W; for (int j = 0; j < 3; j++) { a[j] += d[j]*e*c->w[A]; b[j] -= d[j]*e*c->w[B]; } }
        if (c->self && !c->k.sm && !(k & 1)) cl_self(c, .024f);
        for (int i = 0; i < c->np; i++) if (c->w[i]) { float d[3], l2 = 0, b = 0; for (int j = 0; j < 3; j++) { d[j] = c->x[i][j] - gs[i][j]; b += d[j]*gn[i][j]; } float ep = c->k.eps*(.3f + c->geo[i]); if (b < -ep) for (int j = 0; j < 3; j++) d[j] -= (b + ep)*gn[i][j]; for (int j = 0; j < 3; j++) l2 += d[j]*d[j]; float M = c->md[i]; if (l2 > M*M*.25f) { float l = cl_sq(l2), y = M*.5f + (l - M*.5f)/(1 + (l - M*.5f)/(M*.5f)); for (int j = 0; j < 3; j++) d[j] *= y/l; } for (int j = 0; j < 3; j++) c->x[i][j] = gs[i][j] + d[j]; }
        if (c->k.sm) { static float d[CLP][3], a[CLP][3]; for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) d[i][j] = c->x[i][j] - gs[i][j]; for (int z = 0; z < CLDS; z++) { cl_avg(c, d, a); for (int i = 0; i < c->np; i++) if (c->w[i]) for (int j = 0; j < 3; j++) d[i][j] += (a[i][j] - d[i][j])*.5f; } for (int i = 0; i < c->np; i++) if (c->w[i]) for (int j = 0; j < 3; j++) { float q = gs[i][j] + d[i][j]; c->o[i][j] += (q - c->x[i][j])*.7f; c->x[i][j] = q; } } }
    for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) c->g0[i][j] = c->g[i][j];
    if (c->k.sm) { float q = dt/(dt + CLDT); for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) { float v = c->x[i][j] - c->g[i][j]; c->dl[i][j] += (v - c->dl[i][j])*q; } }      /* отход от ориентира рисуется сглаженным во времени: волны есть, дрожи нет */
    float (*X)[3] = c->x; if (c->k.sm) { static float t[CLP][3]; for (int i = 0; i < c->np; i++) for (int j = 0; j < 3; j++) t[i][j] = c->g[i][j] + c->dl[i][j]; X = t; }
    /* рисуется слегка разглаженная ткань: точка тянется к середине соседей */
    static float a[CLP][3], m[CLP]; for (int i = 0; i < c->np; i++) a[i][0] = a[i][1] = a[i][2] = m[i] = 0; for (int e = 0; e < c->nft; e++) { const unsigned short *t = c->ft[e]; for (int j = 0; j < 3; j++) { int u = t[j], v = t[(j+1)%3]; for (int r = 0; r < 3; r++) a[u][r] += X[v][r], a[v][r] += X[u][r]; m[u]++; m[v]++; } }
    for (int i = 0; i < c->np; i++) { float q = c->geo[i]*3; q = q > .6f ? .6f : q; if (c->bd[i]) q *= .15f; for (int r = 0; r < 3; r++) c->y[i][r] = X[i][r] + (a[i][r]/m[i] - X[i][r])*q; } cl_normals(c, c->y, c->n);
}
