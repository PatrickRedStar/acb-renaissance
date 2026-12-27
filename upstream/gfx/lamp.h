/* Короткие тени от точечных источников. В c32..39 пары (место, радиус²) и (цвет, спад).
   Прожекторы в c44..51 имеют ещё маску и карту теней s9..11. Одного конуса для них мало. */
#ifndef LAMPS
#define LAMPS .65f     /* сколько света фонаря гасит тень. 0 — выключено */
#endif
#define LMAX 3         /* сколько фонарей за кадр получают тень */
/* Поля a,b оставлены для совместимости с lt_l.raw. */
typedef struct { float p[4], c[4], a[4], b[2], amb, w; } Lmp; static Lmp Ls[32]; static int nls, lsF = -9;
static int lampMask(const DWORD *a, UINT n) {
    if (n < 2 || a[0] != 0xffff0300) return 0;
    int m = 0, pairs = 0, sky = 0;
    for (UINT i = 1; i < n;) {
        DWORD op = a[i] & 0xFFFF;
        if (op == 0xFFFF) {
            /* В REP радиус берётся из rN.w после MOV/CMP обеих половин пары. */
            for (int j = 0; j < 4; j++) if (((pairs >> (2*j)) & 3) == 3) m |= 1 << j;
            return sky ? m : 0;
        }
        UINT len = op == 0xFFFE ? (a[i] >> 16 & 0x7FFF) : (a[i] >> 24 & 15);
        if (len >= n - i) return 0;
        if (op == 1 || op == 88 || op == 2 || op == 5) for (UINT q = 2; q <= len; q++) {
            DWORD v = a[i+q]; if ((v & 0x70001800) != 0x20000000) continue;
            UINT r = v & 2047;
            if (op == 5 && r == 28) sky = 1;
            if (r < 32 || r >= 40) continue;
            if (op == 1 || op == 88) pairs |= 1 << (r - 32);
            if (op == 2 && !(r & 1) && (v >> 16 & 255) == 255) m |= 1 << ((r - 32)/2);
        }
        i += 1 + len;
    }
    return 0;
}
static float lum3(const float *c) { return .3f*c[0] + .59f*c[1] + .11f*c[2]; }
static float lampWeight(const Lmp *h) {
    float v[3], R = sq(h->p[3]);
    for (int j = 0; j < 3; j++) v[j] = (cmW[4*j]*h->p[0] + cmW[4*j+1]*h->p[1] + cmW[4*j+2]*h->p[2] + cmW[4*j+3])*(j < 2 ? aoT[j] : 1);
    /* Отсечь заведомо невидимые до выбора трёх, в том числе за спиной. */
    if (!(v[2] + R > .05f && ab(v[0]) < R + (v[2] + R)*aoT[0] && ab(v[1]) < R + (v[2] + R)*aoT[1])) return 0;
    float z = v[2] - 5, e = v[0]*v[0] + v[1]*v[1] + z*z;
    if (!(e < 1600 && h->amb > 0)) return 0;
    return lum3(h->c)/(h->amb*(e + 9));
}
static void lampNote(Dev *d, int m) {
    IDirect3DSurface9 *rt = 0;
    if (IDirect3DDevice9_GetRenderTarget(d, 0, &rt) || !rt) return;
    int mainView = rt == aoRT; IDirect3DSurface9_Release(rt);
    DWORD rgb = 0; float c[12*4];
    if (!mainView || IDirect3DDevice9_GetRenderState(d, D3DRS_COLORWRITEENABLE, &rgb) || !(rgb & 7) ||
        IDirect3DDevice9_GetPixelShaderConstantF(d, 28, c, 12)) return;
    /* Только оценка фона для горизонтальной поверхности. В игре ещё участвуют цвет вершины и s12. */
    float up = lum3(c)*c[3]; if (!(up >= 0 && up < 100)) return;
    float amb = .04f + .8f*up;
    if (lsF != frameNo) { lsF = frameNo; nls = 0; }
    for (int i = 0; i < 4; i++) if (m >> i & 1) {
        const float *p = c + 16 + 8*i, *q = p + 4;
        if (!(p[3] > .5f && p[3] <= 16*16 && q[3] > 0 && q[3] < 100 &&
              q[0] >= 0 && q[1] >= 0 && q[2] >= 0 && lum3(q) > .02f && lum3(q) < 100 &&
              ab(p[0]) < 1e5f && ab(p[1]) < 1e5f && ab(p[2]) < 1e5f)) continue;
        Lmp h = {0}; memcpy(h.p, p, 16); memcpy(h.c, q, 16); h.b[0] = h.b[1] = 1; h.amb = amb;
        h.w = lampWeight(&h); if (!(h.w > 0)) continue;
        int k = 0, low = 0;
        for (; k < nls; k++) {
            float x = Ls[k].p[0] - p[0], y = Ls[k].p[1] - p[1], z = Ls[k].p[2] - p[2];
            if (x*x + y*y + z*z <= .01f) break;
            if (Ls[k].w < Ls[low].w) low = k;
        }
        if (k < nls) {
            /* Несколько материалов под одним светом: берём более светлый фон. */
            if (amb > Ls[k].amb) { Ls[k].amb = amb; Ls[k].w = lampWeight(&Ls[k]); }
            continue;
        }
        if (nls < 32) Ls[nls++] = h;
        else if (h.w > Ls[low].w) Ls[low] = h;
        else continue;
        static float seen[40][3]; static int ns;
        if (ns < 40) {
            int j = 0;
            for (; j < ns; j++) {
                float x = seen[j][0] - p[0], y = seen[j][1] - p[1], z = seen[j][2] - p[2];
                if (x*x + y*y + z*z <= .01f) break;
            }
            if (j == ns) {
                memcpy(seen[ns++], p, 12);
                Log("фонарь: точка, место %d %d %d см, радиус %d см, цвет %d %d %d, спад %d, ровный %d",
                    (int)(p[0]*100), (int)(p[1]*100), (int)(p[2]*100), (int)(sq(p[3])*100),
                    (int)(q[0]*1000), (int)(q[1]*1000), (int)(q[2]*1000), (int)(q[3]*1e5f), (int)(amb*1000));
            }
        }
    }
}
static void lamps(Dev *d, IDirect3DSurface9 *dst, float k) {   /* из light(): состояние сохраняет ao(), в c0..c3 глубина и обзор. k — ночь и помещения 1, день 0: на солнце света фонаря не видно */
    if (lsF != frameNo || cmF != frameNo || nls <= 0 || nls > 32 || !(k >= .05f) || LAMPS <= 0 || LB(59)) return;
    int o[LMAX + 1], any = 0; for (int j = 0; j <= LMAX; j++) o[j] = -1;
    for (int i = 0; i < nls; i++) {
        Lmp *h = &Ls[i]; h->w = lampWeight(h); if (!(h->w > 0)) continue;
        for (int j = 0; j <= LMAX; j++) if (o[j] < 0 || Ls[o[j]].w < h->w) {
            for (int q = LMAX; q > j; q--) o[q] = o[q-1];
            o[j] = i; break;
        }
    }
    static const DWORD Q[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_BLENDOP, 1 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 }, { D3DRS_SRCBLEND, D3DBLEND_ZERO }, { D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR }, { D3DRS_COLORWRITEENABLE, 7 } };
    float pos[LMAX][4] = {0}, strength[LMAX] = {0};
    for (int i = 0; i < LMAX && o[i] >= 0; i++) {
        const Lmp *h = &Ls[o[i]];
        for (int j = 0; j < 3; j++) pos[i][j] = (cmW[4*j]*h->p[0] + cmW[4*j+1]*h->p[1] + cmW[4*j+2]*h->p[2] + cmW[4*j+3])*(j < 2 ? aoT[j] : 1);
        pos[i][3] = h->p[3]; strength[i] = lum3(h->c);
    }
    for (int i = 0; i < LMAX && o[i] >= 0; i++) {
        Lmp *h = &Ls[o[i]];
        float t = o[LMAX] < 0 ? 1 : (h->w/Ls[o[LMAX]].w - 1)*3;
        if (t > 1) t = 1;
        if (t*k < .03f) continue;
        float R = sq(h->p[3]), x0 = -1, x1 = 1, y0 = -1, y1 = 1, hx = 1.f/aoW, hy = 1.f/aoH, c[6][4], n = 0;
        memcpy(c[0], pos[i], 16);
        for (int j = 0; j < 3; j++) { c[1][j] = cmW[4*j+2]*(j < 2 ? aoT[j] : 1); n += c[1][j]*c[1][j]; }
        n = 1/sq(n + 1e-9f); for (int j = 0; j < 3; j++) c[1][j] *= n;
        c[1][3] = LV(59, LAMPS)*t*k;
        c[2][0] = (frameNo & 63)*.618034f; c[2][0] -= (int)c[2][0]; c[2][3] = h->c[3];
        /* Остальные два фонаря освещают ту же землю, даже если собственная тень слабая. */
        int a = (i + 1)%LMAX, b = (i + 2)%LMAX;
        c[2][1] = o[a] < 0 ? 0 : Ls[o[a]].c[3]; c[2][2] = o[b] < 0 ? 0 : Ls[o[b]].c[3];
        memcpy(c[3], pos[a], 16); memcpy(c[5], pos[b], 16);
        c[4][0] = strength[a]; c[4][1] = strength[i]; c[4][2] = h->amb; c[4][3] = strength[b];
        if (c[0][2] - R > .5f) { float a = c[0][2] - R, b = c[0][2] + R; for (int j = 0; j < 2; j++) { float lo = c[0][j] - R, hi = c[0][j] + R; lo /= (lo < 0 ? a : b)*aoT[j]; hi /= (hi > 0 ? a : b)*aoT[j]; if (j) { if (lo > y0) y0 = lo; if (hi < y1) y1 = hi; } else { if (lo > x0) x0 = lo; if (hi < x1) x1 = hi; } } if (x0 >= x1 || y0 >= y1) continue; }
        if (!any) {
            any = 1;
            HRESULT hr = 0;
            for (int j = 0; j < 6; j++) hr |= IDirect3DDevice9_SetRenderState(d, Q[j][0], Q[j][1]);
            for (int j = 0; j < 4; j++) hr |= IDirect3DDevice9_SetTexture(d, j, 0);
            hr |= IDirect3DDevice9_SetRenderTarget(d, 0, dst);
            hr |= IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)aoR->r[aZ]);
            hr |= IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MINFILTER, 1);
            hr |= IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAGFILTER, 1);
            hr |= IDirect3DDevice9_SetPixelShader(d, (void *)ltR->r[lLs]);
            if (hr) break;
        }
        float v[4][6] = { { x0 - hx, y1 + hy, 0, 1, .5f + .5f*x0, .5f - .5f*y1 }, { x1 - hx, y1 + hy, 0, 1, .5f + .5f*x1, .5f - .5f*y1 }, { x0 - hx, y0 + hy, 0, 1, .5f + .5f*x0, .5f - .5f*y0 }, { x1 - hx, y0 + hy, 0, 1, .5f + .5f*x1, .5f - .5f*y0 } };
        if (IDirect3DDevice9_SetPixelShaderConstantF(d, 4, c[0], 6) || baseU(d, D3DPT_TRIANGLESTRIP, 2, v, 24)) break;
    }
    if (any) { IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHABLENDENABLE, 0); IDirect3DDevice9_SetRenderState(d, D3DRS_COLORWRITEENABLE, 15); IDirect3DDevice9_SetTexture(d, 0, 0); } }
