/* ---- свет на кипарисах. В карту теней игра рисует дерево не кроной, а двумя плоскими заготовками 3x18 м крест-накрест через ствол. Плоскость, повёрнутая к солнцу, закрывала собой ровно половину кроны: по дереву шёл прямой шов, слева светло, справа темно (кадры 27.12 18:43, расчёт ai_textures/crownview.py).
   Место проверки тени сдвигаем к солнцу за край заготовок: свою тень крона больше не ловит, тени домов остаются. Вместо неё крона темнеет плавно, от солнечной стороны к обратной. Широких крон не касается: там пятна света и тени от заготовок к месту ---- */
#ifndef CYA
#define CYA .24f      /* доля солнца у ствола */
#endif
#ifndef CYB
#define CYB .74f      /* разница между сторонами */
#endif
static struct { IDirect3DVertexShader9 *vs, *sh; } Cyv[8]; static int ncyv;
static IDirect3DVertexShader9 *crownMake(Dev *d, IDirect3DVertexShader9 *vs) {   /* 7e5d0e14: свет солнца в вершине (dp3_sat r0.w, r4, c52) умножается на долю по месту r3 вокруг ствола. c250: ствол, потолок, сглаживание; c251: сторона солнца, доля у ствола, пол */
    static DWORD a[2048], o[2100]; UINT z = sizeof a, n, m = 0; IDirect3DVertexShader9 *r = 0;
    static const DWORD F[8] = { 0x03000008, 0x80180000, 0x80E40004, 0xA0E40034, 0x03000005, 0x80070005, 0x80FF0000, 0xA0E40035 };
    static const DWORD Q[] = { 0x03000002, 0x80030005, 0x80E40003, 0xA1E400FA, 0x02000001, 0x80040005, 0xA0FF00FA, 0x03000008, 0x80040005, 0x80E40005, 0x80E40005, 0x02000007, 0x80040005, 0x80AA0005, 0x03000005, 0x80030005, 0x80E40005, 0xA0E400FB, 0x03000002, 0x80010005, 0x80000005, 0x80550005,
        0x04000004, 0x80010005, 0x80000005, 0x80AA0005, 0xA0AA00FB, 0x0300000B, 0x80010005, 0x80000005, 0xA0FF00FB, 0x0300000A, 0x80010005, 0x80000005, 0xA0AA00FA, 0x03000005, 0x80080000, 0x80FF0000, 0x80000005 };
    if (IDirect3DVertexShader9_GetFunction(vs, a, &z) || z != 5604 || a[0] != 0xFFFE0300) return 0;
    /* У других VS с той же парой команд r3 и c250 могут означать другое. */
    DWORD hash = 2166136261u;
    for (UINT i = 0; i < z; i++) hash = (hash ^ ((const unsigned char *)a)[i])*16777619u;
    if (hash != 0x7e5d0e14) return 0;
    n = z/4; for (UINT j = 1; j + 8 < n && !m; j++) { UINT i = 0; while (i < 8 && a[j+i] == F[i]) i++; if (i == 8) m = j + 4; } if (!m || n + sizeof Q/4 > sizeof o/4) return 0;
    memcpy(o, a, m*4); memcpy(o + m, Q, sizeof Q); memcpy(o + m + sizeof Q/4, a + m, (n - m)*4); HRESULT h = IDirect3DDevice9_CreateVertexShader(d, o, &r); Log("кипарисы: шейдер %x -> %x (%x)", vs, r, h); return h ? 0 : r;
}
typedef struct { IDirect3DVertexShader9 *vs; float v[8], p[4]; } Cyp;      /* что вернуть после рисования */
static int cypOn(Dev *d, Cyp *k) {  /* 1 — включено, 0 — пропуск, <0 — ошибка отката */
    if (LB(58)) return 0; IDirect3DVertexShader9 *vs = 0, *sh = 0; if (IDirect3DDevice9_GetVertexShader(d, &vs) || !vs) return 0; int i = 0; while (i < ncyv && Cyv[i].vs != vs) i++;
    if (i == ncyv) { if (ncyv == 8) SWEEP(Cyv, ncyv, vs) if (ncyv < 8) { i = ncyv++; KEEP(vs); Cyv[i].vs = vs; Cyv[i].sh = crownMake(d, vs); } else i = -1; } if (i >= 0) sh = Cyv[i].sh; k->vs = vs; if (!sh) { IDirect3DVertexShader9_Release(vs); return 0; }
    float W[12], C[4], L[4];
    if (IDirect3DDevice9_GetVertexShaderConstantF(d, 8, W, 3) ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 212, C, 1) ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 52, L, 1) ||
        IDirect3DDevice9_GetVertexShaderConstantF(d, 250, k->v, 2) ||
        IDirect3DDevice9_GetPixelShaderConstantF(d, 68, k->p, 1)) goto skip;
    float q = L[0]*L[0] + L[1]*L[1] + L[2]*L[2], z = L[0]*k->p[0] + L[1]*k->p[1] + L[2]*k->p[2], h = sq(L[0]*L[0] + L[1]*L[1]); if (!(q > .98f && q < 1.02f && z < 0)) goto skip;      /* c68.xyz смотрит от солнца: сдвиг к нему уменьшает глубину */
    float v[8] = { W[0]*C[0] + W[1]*C[1] + W[3], W[4]*C[0] + W[5]*C[1] + W[7], .86f, .16f, CYB*L[0], CYB*L[1], CYA + .26f*L[2], .03f }, p[4] = { k->p[0], k->p[1], k->p[2], k->p[3] + z*3.1f/(h > .44f ? h : .44f) };
    HRESULT restore = 0;
    if (IDirect3DDevice9_SetVertexShaderConstantF(d, 250, v, 2)) goto skip;
    if (!IDirect3DDevice9_SetPixelShaderConstantF(d, 68, p, 1)) {
        if (!IDirect3DDevice9_SetVertexShader(d, sh)) return 1;
        restore = IDirect3DDevice9_SetPixelShaderConstantF(d, 68, k->p, 1);
    }
    restore |= IDirect3DDevice9_SetVertexShaderConstantF(d, 250, k->v, 2);
    if (restore) { IDirect3DVertexShader9_Release(vs); return restore; }
skip:
    IDirect3DVertexShader9_Release(vs); return 0;
}
static HRESULT cypOff(Dev *d, Cyp *k) {
    HRESULT h = IDirect3DDevice9_SetVertexShader(d, k->vs);
    h |= IDirect3DDevice9_SetVertexShaderConstantF(d, 250, k->v, 2);
    h |= IDirect3DDevice9_SetPixelShaderConstantF(d, 68, k->p, 1);
    IDirect3DVertexShader9_Release(k->vs); return h;
}
