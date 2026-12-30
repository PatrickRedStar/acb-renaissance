/* order FILE [first] [count] [seeds] [frames]: the same street, other load order and camera walk. Prints how the hanging set differs. A mesh is drawn, and so read, only while the camera sees it. */
#define main main_
#include "test_draw.c"
#undef main
#ifndef NEWCODE
#define OVER(e)
static void take(PrRec *e, const float *P, int flag, const float *cam) { PrFace *f = pr.f + pr.nf; float u[3], v[3]; memcpy(f->p, P, 36);
    int out = prMin3(P[2], P[5], P[8]) > cam[2] + PR_UP || prMax3(P[2], P[5], P[8]) < cam[2] - 14; if (out || prFar(f, cam, pr.keep)) { e->clipped = 1; return; }
    for (int k = 0; k < 3; k++) { u[k] = P[3+k] - P[k]; v[k] = P[6+k] - P[k]; } prCross(f->n, u, v); if (!prUnit(f->n)) return; f->flag = flag; for (int k = 0; k < 9; k++) { if (P[k] < e->lo[k%3]) e->lo[k%3] = P[k]; if (P[k] > e->hi[k%3]) e->hi[k%3] = P[k]; } pr.nf++; }
static void begin(PrRec *e, const float *cam) { memcpy(e->cam, cam, 12); } static void done(PrRec *e) { if (e->n) for (int j = 0; j < PR_ACTIVE; j++) { PrItem *z = &prItem[j]; if (z->used && z->spot.p[0] > e->lo[0] - 2.5f && z->spot.p[0] < e->hi[0] + 2.5f && z->spot.p[1] > e->lo[1] - 2.5f && z->spot.p[1] < e->hi[1] + 2.5f) z->check = 1; } }
static int again(const PrRec *e, const float *c) { return e->clipped && (c[0]-e->cam[0])*(c[0]-e->cam[0]) + (c[1]-e->cam[1])*(c[1]-e->cam[1]) >= 64; } static void view(const float *e, const float *d) { (void)e; (void)d; }
#else
#include "neworder.h"
#endif
typedef struct { int kind; float p[3], c, s; double h; unsigned id; float x[2], z; } It; typedef struct { int at, n; float lo[3], hi[3]; } Ms;
static unsigned rs; static unsigned rnd(void) { rs = rs*1664525u + 1013904223u; return rs >> 8; }
static float EYE[3], DIR[2]; static int sees(const float *lo, const float *hi) {      /* 90 degrees, up to 60 m */
    float c[3], r = 0; for (int k = 0; k < 3; k++) { c[k] = (lo[k] + hi[k])*.5f - EYE[k]; r += (hi[k] - lo[k])*(hi[k] - lo[k])*.25f; } r = sqrtf(r); float f = c[0]*DIR[0] + c[1]*DIR[1], s = fabsf(c[1]*DIR[0] - c[0]*DIR[1]); return f > -r && f < 60 && s < f + r*1.415f; }
static double meshHash(const PrItem *q) { double h = 0; if (q->own.v) { const V *v = (const V *)q->own.v->data; for (int i = 0; i < q->own.nv; i++) h += fabs(v[i].p[0]/PR_SC) + 2*fabs(v[i].p[1]/PR_SC) + 3*fabs(v[i].p[2]/PR_SC); h = h/q->own.nv + 100*q->own.nv; } return h; }
#ifdef NEWCODE
static PrNode snap[16][PR_NODES]; static int snapF[16];
static void told(int z, const It *a) { int any = 0; for (int i = 0; i < PR_NODES; i++) { PrNode *n = &snap[z][i]; if (n->key && n->h == a->id && fabsf(n->x[0] - a->x[0]) + fabsf(n->x[1] - a->x[1]) < .3f) { any = 1; printf(" [st %d z %.2f x %.3f %.3f decided %d ago, seen %d ago]", n->st, n->z, n->x[0], n->x[1], snapF[z] - n->at, snapF[z] - n->seen); } } if (!any) printf(" [no node]"); }
#else
static void told(int z, const It *a) { (void)z; (void)a; }
#endif
static unsigned was_h[PR_ACTIVE]; static int peak, fulls, Us[5000];
static int run(const float *P, const int *F, const Ms *M, int nm, const float *c, unsigned seed, int frames, It *o, int *pops, int *flips) {
    prRelease(); frameNo = 5000 + (int)(seed*977 % 5000); env[0] = "0"; env[1] = 0; lamps = 0; prOn(); pr.f = malloc(PR_FACES*sizeof *pr.f); for (int i = 0; i < PR_TEX; i++) pr.t[i] = mk(4); rs = seed*7919 + 1; static int born[200000], id[200000]; for (int i = 0; i < nm; i++) born[i] = -1, id[i] = (int)(rnd() % 90);
    float a0 = seed*2.4f, R = 14; static char was[PR_ACTIVE]; memset(was, 0, sizeof was); static It old[PR_ACTIVE]; *pops = *flips = 0;
    for (int fr = 0; fr < frames; fr++) { frameNo++; float w = fr < frames*2/3 ? fr/(frames*2/3.f) : 1, a = a0 + 3*w; EYE[0] = c[0] + R*(1 - w)*cosf(a); EYE[1] = c[1] + R*(1 - w)*sinf(a); EYE[2] = c[2]; float t = (seed & 1 ? 1 : -1)*fr*.004f + seed; DIR[0] = cosf(t); DIR[1] = sinf(t); memcpy(pr.cam, EYE, 12); view(EYE, DIR);
        pr.reads = pr.load = 0; int off = (int)(rnd() % (unsigned)nm); for (int q = 0; q < nm; q++) { int i = (q + off) % nm; if (((frameNo ^ i) & 3) || M[i].lo[0] > EYE[0] + 45 || M[i].hi[0] < EYE[0] - 45 || M[i].lo[1] > EYE[1] + 45 || M[i].hi[1] < EYE[1] - 45 || !sees(M[i].lo, M[i].hi)) continue; PrRec *e = &prRec[i % PR_MESHES];
            if (born[i] < 0) born[i] = frameNo + id[i]; if (frameNo < born[i]) continue; if (e->id != (DWORD)i + 1) { if (e->id && e->seen >= frameNo - 8) continue; memset(e, 0, sizeof *e); e->id = i + 1; e->born = e->seen = frameNo; for (int k = 0; k < 3; k++) e->cam[k] = (M[i].lo[k] + M[i].hi[k])*.5f; continue; }
            e->seen = frameNo; if (frameNo - e->born < 24) continue; if (e->st == 1 && !again(e, EYE)) continue; if (pr.reads >= PR_READS || (pr.reads && pr.load + M[i].n > PR_LOAD)) { pr.late = frameNo; continue; }
            pr.reads++; pr.load += M[i].n; pr.got++; e->st = 1; e->read = frameNo; e->flag = F[M[i].at]; e->at = pr.nf; e->clipped = 0; for (int k = 0; k < 3; k++) { e->lo[k] = 1e9f; e->hi[k] = -1e9f; } begin(e, EYE);
            int over = 0; for (int j = 0; j < M[i].n && !over; j++) if (pr.nf == PR_FACES) over = 1; else take(e, P + 9*(M[i].at + j), F[M[i].at + j], EYE); e->n = pr.nf - e->at;
            if (over) { e->st = 0; e->n = 0; OVER(e); pr.nf = e->at; pr.late = frameNo; prSqueeze(EYE); fulls++; if (pr.nf > PR_FACES*4/5) { if (pr.keep > 15) pr.keep *= .85f; prSqueeze(EYE); pr.full = frameNo; } continue; }
            if (pr.keep < PR_KEEP && pr.nf < PR_FACES/2 && frameNo - pr.full > 600) { pr.keep *= 1.15f; if (pr.keep > PR_KEEP) pr.keep = PR_KEEP; pr.full = frameNo; } done(e); }
        { unsigned long long t0 = tsc(); prStep(&D); int us = (int)((tsc() - t0)/4700); Us[us < 5000 ? us : 4999]++; } if (pr.count > peak) peak = pr.count;
        for (int j = 0; j < PR_ACTIVE; j++) { PrItem *q = &prItem[j]; if (q->used) { float x = q->spot.p[0] - EYE[0], y = q->spot.p[1] - EYE[1]; q->dist = sqrtf(x*x + y*y); if (q->dead) q->fade -= 1/60.f; else q->fade = 1; if ((q->dead && q->fade <= 0) || q->dist > PR_FAR + 4) { q->used = 0; pr.count--; } }
            float lo[3], hi[3]; for (int k = 0; k < 3; k++) { lo[k] = old[j].p[k] - .1f; hi[k] = old[j].p[k] + .1f; } int seen_ = was[j] && sees(lo, hi); double h = q->used && !q->dead ? meshHash(q) : 0;
            if (seen_ && (!q->used || q->dead)) ++*pops; if (seen_ && q->used && !q->dead && (fabs(h - old[j].h) > .01 || fabsf(q->spot.p[0] - old[j].p[0]) + fabsf(q->spot.p[1] - old[j].p[1]) + fabsf(q->spot.p[2] - old[j].p[2]) > .02f)) ++*flips;
            was[j] = q->used && !q->dead; if (was[j]) { old[j] = (It){ q->spot.kind, { q->spot.p[0], q->spot.p[1], q->spot.p[2] }, q->spot.c, q->spot.s, h, q->slot.h, { q->slot.x[0], q->slot.x[1] }, q->slot.top }; } } }
#ifdef NEWCODE
    memcpy(snap[seed-1], prNode, sizeof prNode); snapF[seed-1] = frameNo;
    if (getenv("WHY")) { int st[5] = {0}, view = 0; for (int i = 0; i < PR_NODES; i++) if (prNode[i].key) { st[prNode[i].st]++;  } printf("\n   nodes unknown %d no %d half %d yes %d lost %d viewed %d | blind %d wait late %d settle %d crowd %d none %d high %d | why", st[0], st[1], st[2], st[3], st[4], view, pr.blind, pr.wait[1][0], pr.wait[1][1], pr.wait[1][2], pr.wait[1][3], pr.wait[1][4]); for (int i = 0; i < PR_REASONS; i++) printf(" %d", pr.why[1][i]); printf(" evals %d keep %.1f nf %d cuts %d\n", pr.evals, pr.keep, pr.nf, prCuts); }
#endif
    int n = 0; for (int j = 0; j < PR_ACTIVE; j++) if (was[j]) { float x = old[j].p[0] - c[0], y = old[j].p[1] - c[1]; if (x*x + y*y < 12*12) o[n++] = old[j]; } return n; }
int main(int ac, char **av) {
    FILE *f = fopen(av[1], "rb"); int n, sc = 0, first = ac > 2 ? atoi(av[2]) : 0, cnt = ac > 3 ? atoi(av[3]) : 99, seeds = ac > 4 ? atoi(av[4]) : 4, frames = ac > 5 ? atoi(av[5]) : 6000; int T[6] = {0}, K[PR_ALL] = {0};
    for (; fread(&n, 4, 1, f) == 1; sc++) { float c[3]; fread(c, 4, 3, f); if (sc < first || sc >= first + cnt) { fseek(f, (long)n*44, SEEK_CUR); continue; } float *P = malloc((size_t)n*36); int *F_ = malloc((size_t)n*4), *G = malloc((size_t)n*4); fread(P, 36, n, f); fread(F_, 4, n, f); fread(G, 4, n, f);
        Ms *M = calloc((size_t)n + 1, sizeof *M); int nm = 0; for (int i = 0; i < n; i++) { if (!nm || G[i] != G[i-1] || M[nm-1].n >= 3000) { M[nm].at = i; for (int k = 0; k < 3; k++) { M[nm].lo[k] = 1e9f; M[nm].hi[k] = -1e9f; } nm++; } Ms *m = &M[nm-1]; m->n++; for (int k = 0; k < 9; k++) { if (P[9*i+k] < m->lo[k%3]) m->lo[k%3] = P[9*i+k]; if (P[9*i+k] > m->hi[k%3]) m->hi[k%3] = P[9*i+k]; } }
        static It A[16][PR_ACTIVE]; int na[16], pops, flips; printf("scene %d faces %d meshes %d:", sc, n, nm); for (int s = 0; s < seeds; s++) { na[s] = run(P, F_, M, nm, c, s + 1, frames, A[s], &pops, &flips); printf(" %d(-%d ~%d)", na[s], pops, flips); T[2] += pops; T[3] += flips; for (int i = 0; i < na[s]; i++) K[A[s][i].kind]++; }
        int all = 0, miss = 0, form = 0; for (int s = 0; s < seeds; s++) for (int i = 0; i < na[s]; i++) for (int z = 0; z < seeds; z++) if (z != s) { int hit = 0; for (int j = 0; j < na[z]; j++) { It *a = &A[s][i], *b = &A[z][j]; if (a->kind == b->kind && fabsf(a->p[0] - b->p[0]) + fabsf(a->p[1] - b->p[1]) + fabsf(a->p[2] - b->p[2]) < .03f) hit = fabs(a->h - b->h) < .01 ? 2 : hit ? hit : 1; } all++; miss += !hit; form += hit == 1; if (hit == 1 && ac > 6 && s < z) for (int j = 0; j < na[z]; j++) if (fabsf(A[s][i].p[0] - A[z][j].p[0]) + fabsf(A[s][i].p[1] - A[z][j].p[1]) < .03f) printf("\n   shape seeds %d %d at %.4f %.4f %.4f / %.4f %.4f %.4f: %.4f %.4f id %08x %08x seed %.3f %.3f / %.3f %.3f", s, z, A[s][i].p[0], A[s][i].p[1], A[s][i].p[2], A[z][j].p[0], A[z][j].p[1], A[z][j].p[2], A[s][i].h, A[z][j].h, A[s][i].id, A[z][j].id, A[s][i].x[0], A[s][i].x[1], A[z][j].x[0], A[z][j].x[1]); if (!hit && ac > 6) { printf("\n   seed %d has kind %d at %.2f %.2f %.2f, seed %d does not", s, A[s][i].kind, A[s][i].p[0], A[s][i].p[1], A[s][i].p[2], z); told(z, &A[s][i]); } }
        printf(" | pairs %d, absent %d, other shape %d\n", all, miss, form); fflush(stdout); T[0] += all; T[1] += miss; T[4] += form; free(P); free(F_); free(G); free(M); }
    { long all = 0, c = 0; double sum = 0; for (int i = 0; i < 5000; i++) { all += Us[i]; sum += (double)i*Us[i]; } int p99 = -1, p999 = -1, w = 0; for (int i = 0; i < 5000; i++) { c += Us[i]; if (p99 < 0 && c > .99*all) p99 = i; if (p999 < 0 && c > .999*all) p999 = i; if (Us[i]) w = i; } printf("search us: mean %.0f p99 %d p99.9 %d worst %d over %ld frames\n", sum/all, p99, p999, w, all); }
    printf("TOTAL pairs %d absent %d other_shape %d | vanished in view %d changed in view %d | lantern %d linen %d cloth %d ivy %d | peak items %d, store full %d\n", T[0], T[1], T[4], T[2], T[3], K[PR_LANTERN], K[PR_LINEN], K[PR_DRAPE], K[PR_IVY], peak, fulls); return 0; }
