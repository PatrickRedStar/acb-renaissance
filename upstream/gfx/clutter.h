/* ---- кустики и цветы игры на дороге: картинка c9c6c572, до 21 кустика за рисование, место каждого в c120 + 4i. Игра сажает их по крупной карте, и часть стоит стенкой на щебне (снимок 184547).
   Клетка травы помнит, где под ней дорога (Cell.road, 8x8); кустик оттуда за секунду уходит в землю ---- */
#define KCLUT 0xc9c6c572
static int cellRoad(float x, float y, float z) {   /* 1 дорога, 0 трава, -1 клетка ещё не выросла */
    int r = -1; float best = .8f; const float v[3] = { x, y, z };
    for (int i = 0; i < NP; i++) {
        const Patch *p = &Pt[i]; if (!p->v) continue;
        const float *W = p->W; float e[3];
        for (int j = 0; j < 3; j++) e[j] = W[j]*(v[0] - W[3]) + W[4+j]*(v[1] - W[7]) + W[8+j]*(v[2] - W[11]);
        if (e[0] < p->lo[0] || e[0] > p->hi[0] || e[1] < p->lo[1] || e[1] > p->hi[1] || e[2] < p->lo[2] - 2 || e[2] > p->hi[2] + 2) continue;
        for (int L = 0; L < 2; L++) {   /* дальние клетки слишком крупные: полоса травы посреди дороги в них теряется */
            float a = e[0]/CS[L], b = e[1]/CS[L]; int cx = fl(a), cy = fl(b); const Cell *c = 0; UINT h = cellH(i + 1, cx, cy, L);
            for (int k = 0; k < 24 && !c; k++) { const Cell *q = &Ce[(h + k) % NC]; if (q->p == i + 1 && q->l == L && q->x == cx && q->y == cy) c = q; }
            if (!c || !c->at) continue;
            int k = roadPart(a, b); if (!c->rz[k]) continue;
            float dz = ab(e[2] - p->lo[2] - (c->rz[k] - 1)*roadStep(p));
            int road = (c->road[k >> 5] >> (k & 31)) & 1;
            if (dz < best || (dz == best && !road)) best = dz, r = road;
            break;      /* у этого участка есть ближняя проба, крупной её не заменяем */
        }
    }
    return r;
}
static struct { int x, y, z, fr; float k; signed char on; BYTE valid; } Clu[1024];
static float sunk(float x, float y, float z) {   /* 0 стоит, 1 под землёй */
    int X = fl(x*8), Y = fl(y*8), Z = fl(z*8), hit = 0; UINT h = ((DWORD)X*73856093u ^ (DWORD)Y*19349663u ^ (DWORD)Z*83492791u)*2654435761u >> 22, at = h;
    for (int i = 0; i < 8; i++) { UINT j = (h + i) & 1023; if (Clu[j].valid && Clu[j].x == X && Clu[j].y == Y && Clu[j].z == Z) { at = j; hit = 1; break; } if (!Clu[j].valid || Clu[j].fr < Clu[at].fr) at = j; }
    if (!hit) { Clu[at].valid = 1; Clu[at].x = X; Clu[at].y = Y; Clu[at].z = Z; Clu[at].on = (signed char)cellRoad(x, y, z); Clu[at].k = Clu[at].on > 0; Clu[at].fr = frameNo; return Clu[at].k; }
    int dt = frameNo - Clu[at].fr; if (!dt) return Clu[at].k;
    if (((frameNo + at) & 15) < (UINT)dt) { int q = cellRoad(x, y, z); if (q >= 0) Clu[at].on = (signed char)q; }
    if (dt > 6) dt = 6; Clu[at].fr = frameNo;
    float k = Clu[at].k + (Clu[at].on > 0 ? dt : -dt)/60.f;
    return Clu[at].k = k < 0 ? 0 : k > 1 ? 1 : k;
}
static int clutter(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n, HRESULT *r) {
    static float o[21*16], c[21*16], h[21*4]; int m = n/8, any = 0;
    if (n & 7 || m < 1 || m > 21 || !matchVS(d, 2212, 0xd3ec2426) ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 120, o, 4*m) || IDirect3DDevice9_GetVertexShaderConstantF(d, 204, h, m)) return 0;
    memcpy(c, o, 64*m);
    for (int i = 0; i < m; i++) {
        float *q = c + 16*i, k; if (!(ab(q[3]) < 1e5f && ab(q[7]) < 1e5f && ab(q[11]) < 1e5f && h[4*i] > 0 && h[4*i] <= 1)) return 0;      /* c204: полоса атласа и высота */
        if ((k = sunk(q[3], q[7], q[11])) <= 0) continue;
        q[11] -= k < 1 ? k*(h[4*i+2] > .2f && h[4*i+2] < 3 ? h[4*i+2] : 1) : 60; any = 1;
    }
    if (!any) return 0;
    HRESULT set = IDirect3DDevice9_SetVertexShaderConstantF(d, 120, c, 4*m);
    if (!set) *r = Draw0(d, D3DPT_TRIANGLELIST, b, mi, nv, s, n);
    HRESULT e = IDirect3DDevice9_SetVertexShaderConstantF(d, 120, o, 4*m);
    if (e) e = IDirect3DDevice9_SetVertexShaderConstantF(d, 120, o, 4*m);
    if (set && !e) return 0;      /* родное рисование только после возврата констант */
    if (set || !*r) *r = e;
    return 1;
}
