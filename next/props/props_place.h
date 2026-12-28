/* Правила размещения: чистый расчёт по треугольникам мира, без D3D.
   Место задаёт сама стена: шаг вдоль неё отсчитан от угла мирового квадрата 8 м, поэтому камера не влияет. */
#ifndef PROPS_PLACE_H
#define PROPS_PLACE_H
#define PR_PITCH .95f
#define PR_BLOCK 8.f
enum { PR_FGROUND = 1, PR_FDOOR = 2 };
enum { PR_OK, PR_NODATA, PR_FLOOR, PR_STEP, PR_WALL, PR_OPEN, PR_DOORWAY, PR_NARROW, PR_VOLUME, PR_CORNER, PR_RARE, PR_GLAZED, PR_CLIMB, PR_REASONS };
typedef struct { float p[9], n[3]; int flag; } PrFace;      /* n смотрит из стены наружу */
typedef struct { float x[3], n[3], top, bottom; unsigned h, b; int k; } PrSlot;      /* точка на стене, нормаль, высоты треугольника; h — место, b — весь квадрат, k — номер в нём */
typedef struct { float p[3], c, s, g[2]; int kind; } PrSpot;      /* g: наклон земли под предметом по x и y */
static float prMin3(float a, float b, float c) { return a < b ? (a < c ? a : c) : b < c ? b : c; }
static float prMax3(float a, float b, float c) { return a > b ? (a > c ? a : c) : b > c ? b : c; }
static int prBucket(const float *n) { return (fl(n[0]*3 + .5f) + 4)*16 + fl(n[1]*3 + .5f) + 4; }      /* стены вдоль осей попадают в середину корзины */
/* Места на одном треугольнике. Возвращает число, не больше cap. */
static int prSlots(const PrFace *f, PrSlot *o, int cap) {
    float n[3] = { f->n[0], f->n[1], 0 }, lo[3], hi[3]; int m = 0; if (ab(f->n[2]) > .1f || !prUnit(n)) return 0;
    for (int k = 0; k < 3; k++) { lo[k] = prMin3(f->p[k], f->p[3+k], f->p[6+k]); hi[k] = prMax3(f->p[k], f->p[3+k], f->p[6+k]); }
    if (hi[2] - lo[2] < .25f || hi[0] - lo[0] > 64 || hi[1] - lo[1] > 64) return 0;
    float t[2] = { -n[1], n[0] };
    for (int by = fl(lo[1]/PR_BLOCK); by <= fl(hi[1]/PR_BLOCK); by++) for (int bx = fl(lo[0]/PR_BLOCK); bx <= fl(hi[0]/PR_BLOCK); bx++) {
        float cx = bx*PR_BLOCK, cy = by*PR_BLOCK, D = (f->p[0] - cx)*n[0] + (f->p[1] - cy)*n[1], s[3];
        for (int k = 0; k < 3; k++) s[k] = (f->p[3*k] - cx)*t[0] + (f->p[3*k+1] - cy)*t[1];
        float a = prMin3(s[0], s[1], s[2]), b = prMax3(s[0], s[1], s[2]);
        for (int k = fl(a/PR_PITCH); k <= fl(b/PR_PITCH) && m < cap; k++) { float q = (k + .5f)*PR_PITCH; if (q < a || q > b) continue;
            int in = 1; for (int e = -1; e < 2; e += 2) { float x = D*n[0] + t[0]*(q + e*.5f*PR_PITCH), y = D*n[1] + t[1]*(q + e*.5f*PR_PITCH); if (ab(t[0]) > .02f && (x < 0 || x >= PR_BLOCK)) in = 0; if (ab(t[1]) > .02f && (y < 0 || y >= PR_BLOCK)) in = 0; } if (!in) continue;
            PrSlot *z = o + m++; z->x[0] = cx + D*n[0] + t[0]*q; z->x[1] = cy + D*n[1] + t[1]*q; z->x[2] = hi[2]; for (int e = 0; e < 3; e++) z->n[e] = n[e]; z->top = hi[2]; z->bottom = lo[2];
            z->h = prHash((unsigned)bx*73856093u ^ (unsigned)by*19349663u ^ (unsigned)k*83492791u ^ (unsigned)prBucket(n)*2654435761u); z->k = k; z->b = prHash((unsigned)bx*2246822519u ^ (unsigned)by*3266489917u ^ (unsigned)prBucket(n)*668265263u); } }
    return m;
}
/* Ближайшее пересечение луча, -1 — пусто. */
static int prRay(const PrFace *f, int n, const float *o, const float *d, float max, float *dist) {
    int hit = -1; float e[3]; for (int k = 0; k < 3; k++) e[k] = o[k] + d[k]*max; *dist = max;
    for (int i = 0; i < n; i++) { const float *p = f[i].p; int out = 0;
        for (int k = 0; k < 3 && !out; k++) { float a = o[k] < e[k] ? o[k] : e[k], b = o[k] < e[k] ? e[k] : o[k]; out = (p[k] < a && p[3+k] < a && p[6+k] < a) || (p[k] > b && p[3+k] > b && p[6+k] > b); } if (out) continue;
        float u[3], v[3], w[3], q[3], r[3]; for (int k = 0; k < 3; k++) { u[k] = p[3+k] - p[k]; v[k] = p[6+k] - p[k]; w[k] = o[k] - p[k]; } prCross(q, d, v); float D = prDot(u, q); if (ab(D) < 1e-9f) continue; D = 1/D;
        float a = prDot(w, q)*D; prCross(r, w, u); float b = prDot(d, r)*D, t = prDot(v, r)*D; if (a < -1e-4f || b < -1e-4f || a + b > 1.0002f || t < 0 || t >= *dist) continue; *dist = t; hit = i; }
    return hit;
}
#define PR_SEED 6.f      /* низ домов сложен из мелких камней, поэтому место задаёт и треугольник стены выше; что внизу, решают лучи с улицы */
#define PR_CURB .25f     /* на столько пол под предметом может быть выше мостовой: отмостка, край тротуара. Телега, скамья и балкон выше */
static const float prOut[3] = { .40f, 1.f, 1.6f };      /* где искать мостовую перед стеной, от стены */
static const float prDown[3] = { 0, 0, -1 };
/* Верхняя поверхность в столбе на 1,9 м над полом. */
static int prColumn(const PrFace *f, int n, float x, float y, float z, float *h) { float o[3] = { x, y, z + 1.9f }, d; int i = prRay(f, n, o, prDown, 2.5f, &d); *h = 1.9f - d; return i; }
static int prAbove(const float *a, const float *b) { return a[0]*.8312f + a[1]*.5560f > b[0]*.8312f + b[1]*.5560f; }
/* Людные куски стены и тихие: в людном квадрате 8 м занято почти каждое место, поэтому предметы стоят кучками, а не цепью. */
static int prSeldom(const PrSlot *s) { return (s->h & 255) >= ((s->b >> 3 & 255) < 160 ? 256u : 180u); }
static int prKind(const PrSlot *s, int i) { static const unsigned char K[16] = { PR_BARREL, PR_BARREL, PR_BARREL, PR_CRATE, PR_CRATE, PR_CRATE, PR_PLANT, PR_PLANT, PR_SACK, PR_SACK, PR_ROPE, PR_BASKET, PR_BASKET, PR_JUG, PR_JUG, PR_BOARDS }; unsigned r = prHash(s->h ^ 0x51u); int k = K[r & 15]; if (!i) return k; return (i == 1) == (r >> 4 & 1) ? PR_JUG : PR_BASKET; }      /* 0 — что положено месту, дальше узкие замены */
/* Предмет стоит, только если каждый луч нашёл то, что нужно. Нет данных — нет предмета. */
static int prPlace(const PrFace *f, int nf, const PrSlot *s, int kind, PrSpot *o) {
    float d; unsigned r2 = prHash(s->h ^ 0x51u); o->kind = kind;
    const float *n = s->n; float r = prSize[kind].r, g = r + .03f, t[3] = { -n[1], n[0], 0 }, b[3] = { -n[0], -n[1], 0 }, c[3] = { s->x[0] + n[0]*g, s->x[1] + n[1]*g, 0 }, z = -1e9f;
    int fi = -1; for (int j = 0; j < 3 && fi < 0; j++) for (int i = 0; i < nf; i++) if (f[i].flag & PR_FGROUND) { float a[3] = { s->x[0] + n[0]*prOut[j], s->x[1] + n[1]*prOut[j], s->top }, q; int k = prRay(f + i, 1, a, prDown, s->top - s->bottom + PR_SEED, &q); if (k >= 0 && s->top - q > z) { z = s->top - q; fi = i; } }
    if (fi < 0) return PR_NODATA; if (ab(f[fi].n[2]) < .985f) return PR_STEP;
    /* у домов есть цоколь, а верхний этаж нависает: предмет стоит вплотную к тому, что найдено у земли */
    float front = -9; for (int i = 0; i < 9; i++) { static const float H[3] = { .12f, .45f, .80f }; float w = (i%3 - 1)*r, a[3] = { s->x[0] + n[0]*1.7f + t[0]*w, s->x[1] + n[1]*1.7f + t[1]*w, z + H[i/3] }; if (prRay(f, nf, a, b, 2.9f, &d) >= 0 && 1.7f - d > front) front = 1.7f - d; }
    if (front < -2) return PR_OPEN; if (front > 1.1f) return PR_VOLUME; c[0] += n[0]*front; c[1] += n[1]*front;
    { float h; int k = prColumn(f, nf, c[0], c[1], z, &h); if (k < 0) return PR_NODATA; if (h > PR_CURB) return PR_VOLUME; if (h < -.1f || ab(f[k].n[2]) < .985f) return PR_STEP; z += h; }      /* у фасада бывает каменная отмостка выше мостовой */
    for (int i = 0; i < nf; i++) if (f[i].flag & PR_FDOOR && ab(f[i].n[2]) < .3f) { const float *p = f[i].p; int away = 0; for (int k = 0; k < 2; k++) { const float *e = k ? n : t; float u[3], m = k ? 1.5f : r + .25f; for (int j = 0; j < 3; j++) u[j] = (p[3*j] - c[0])*e[0] + (p[3*j+1] - c[1])*e[1]; away |= prMax3(u[0], u[1], u[2]) < -m || prMin3(u[0], u[1], u[2]) > m; } if (!away && prMax3(p[2], p[5], p[8]) > z - .1f && prMin3(p[2], p[5], p[8]) < z + 2.2f) return PR_DOORWAY; }
    /* пол ровный под предметом и перед ним, сверху и на его месте пусто */
    o->g[0] = o->g[1] = 0; for (int i = 0; i < 14; i++) { float x = c[0], y = c[1], h, tol = .035f; if (i < 9) { if (i) { float a = i*(PR_PI/4); x += r*prCos(a)*.98f; y += r*sinf_(a)*.98f; } } else { static const float F[5][2] = { { .7f, 0 }, { 1.2f, 0 }, { .5f, .6f }, { .5f, -.6f }, { 1.8f, 0 } }; x += n[0]*F[i-9][0] + t[0]*F[i-9][1]; y += n[1]*F[i-9][0] + t[1]*F[i-9][1]; tol = F[i-9][0] > 1 ? .3f : .2f; }      /* край тротуара перед предметом не мешает */
        if (prColumn(f, nf, x, y, z, &h) < 0) return PR_NODATA; if (h > tol || h < (i < 9 ? -tol : -.5f)) return h > .25f ? PR_VOLUME : PR_STEP; if (i && i < 9) { float a = i*(PR_PI/4); o->g[0] += h*prCos(a)/(4*.98f*r); o->g[1] += h*sinf_(a)/(4*.98f*r); } }
    int flush = 0; for (int i = 0; i < 9; i++) { static const float H[3] = { .12f, .45f, .80f }; float w = (i%3 - 1)*r, a[3] = { c[0] + t[0]*w, c[1] + t[1]*w, z + H[i/3] }; int k = prRay(f, nf, a, b, g + .5f, &d); if (k < 0) return PR_OPEN; if (f[k].flag & PR_FDOOR) return PR_DOORWAY; d -= g; if (d < -.01f || d > .35f) return PR_WALL; flush += d < .03f; }
    if (flush < 3) return PR_WALL;
    /* бока: либо стена тянется ещё на 40 см, либо это внутренний угол */
    for (int e = -1; e < 2; e += 2) { float q[3] = { t[0]*e, t[1]*e, 0 }; int side = -1; for (int j = 0; j < 2; j++) { float a[3] = { c[0], c[1], z + .3f + .8f*j }; int k = prRay(f, nf, a, q, 1.05f, &d); if (k < 0) continue; if (f[k].flag & PR_FDOOR) return PR_DOORWAY; if (d < r + .02f) return PR_VOLUME; side = k; }
        if (side >= 0) { if (ab(f[side].n[2]) > .2f) return PR_VOLUME; if (!prAbove(n, f[side].n)) return PR_CORNER; continue; }      /* в углу место одной из двух стен */
        for (int j = 0; j < 4; j++) { float w = e*(r + (j & 1 ? .40f : .20f)), a[3] = { c[0] + t[0]*w, c[1] + t[1]*w, z + (j & 2 ? 1.4f : .5f) }; int k = prRay(f, nf, a, b, g + .3f, &d); if (k < 0) return PR_OPEN; if (f[k].flag & PR_FDOOR) return PR_DOORWAY; } }
    for (int i = 0; i < 6; i++) { float w = (i%3 - 1)*.5f, a[3] = { c[0] + t[0]*w, c[1] + t[1]*w, z + (i < 3 ? .5f : 1.2f) }; if (prRay(f, nf, a, n, r + 2.4f, &d) >= 0) return PR_NARROW; }
    for (int i = 0; i < 16; i++) { float a = (i & 7)*(PR_PI/4) + .2f, q[3] = { prCos(a), sinf_(a), 0 }, p[3] = { c[0], c[1], z + prSize[kind].h*(i < 8 ? .3f : .8f) }; if (prRay(f, nf, p, q, r - .02f, &d) >= 0) return PR_VOLUME; }
    float turn = kind == PR_CRATE || kind == PR_BOARDS ? (((r2 >> 8 & 255)/255.f) - .5f)*(kind == PR_CRATE ? .24f : .06f) : (r2 >> 8 & 255)*(2*PR_PI/256), cs = prCos(turn), sn = sinf_(turn);
    o->p[0] = c[0]; o->p[1] = c[1]; o->p[2] = z; o->c = t[0]*cs - t[1]*sn; o->s = t[1]*cs + t[0]*sn; return PR_OK;
}
/* Пятна тени под предметом и за ним: по 6 вершин, места от глаза. Пятно сдвинуто к глазу на lift вдоль луча: на экране стоит там же, а с землёй не спорит. */
static int prShadow(V *v, const PrSpot *p, const PrSlot *w, const float *eye, float g, float lift) {
    static const float base[PR_KINDS] = { .25f, .30f, .15f, .23f, .24f, .18f, .12f, .20f }; float R = base[p->kind] + .34f, H = prSize[p->kind].h > .9f ? .9f : prSize[p->kind].h, W = prSize[p->kind].r + .14f, t[2] = { -w->n[1], w->n[0] }; int n = 0;
    for (int e = 0; e < 2; e++) for (int i = 0; i < 6; i++, n++) { static const float Q[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } }; float a = Q[i][0], b = Q[i][1], q[3];
        if (e) { q[0] = p->p[0] - w->n[0]*(prSize[p->kind].r + .03f) + t[0]*a*W; q[1] = p->p[1] - w->n[1]*(prSize[p->kind].r + .03f) + t[1]*a*W; q[2] = p->p[2] + H*(.48f + .62f*b); } else { q[0] = p->p[0] + a*R; q[1] = p->p[1] + b*R; q[2] = p->p[2] + p->g[0]*a*R + p->g[1]*b*R; }
        for (int k = 0; k < 3; k++) q[k] -= eye[k]; float l = sq(prDot(q, q)), m = l > 4*lift ? .994f - lift/l : .75f; for (int k = 0; k < 3; k++) v[n].p[k] = q[k]*m*PR_SC;
        v[n].n = 0xFF7F7Fu; v[n].t = 0x7F7FFFu; v[n].ao = 0xFF0000u; v[n].c = (DWORD)(int)(255*g*(e ? .45f : .92f)) << 24; v[n].uv = (DWORD)(unsigned short)(short)(int)(a*2047.9f) | (DWORD)(unsigned short)(short)(int)(b*2047.9f) << 16; }
    return n; }
#endif
