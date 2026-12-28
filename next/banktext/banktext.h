/* Bank menu, Russian text: the label "ВМЕСТИМОСТЬ СОКРОВИЩНИЦЫ" is wider than the room left by its value.
   The label is recognised by its glyph rectangles in the font map and narrowed about its left edge. ACB_BANKTEXT=0 turns it off. */
#ifndef BT_K
#define BT_K .86f     /* also leaves room for two six digit numbers */
#endif
enum { BT_N = 24, BT_GAP = 11 };
static const short btG[14][4] = {   /* left, top, right, bottom in the 512x1024 font map */
    { 477, 597, 502, 633 }, { 199, 559, 237, 595 }, { 134, 610, 157, 646 }, { 322, 962, 350, 998 }, { 482, 719, 511, 755 },
    { 230, 717, 260, 753 }, { 385, 670, 416, 706 }, { 423, 635, 459, 661 }, { 292, 720, 320, 756 }, { 461, 635, 497, 661 },
    { 1, 39, 47, 81 }, { 230, 907, 259, 943 }, { 382, 768, 413, 810 }, { 469, 911, 504, 947 } };
static const signed char btS[BT_N] = { 0, 1, 2, 3, 4, 5, 1, 6, 3, 4, 7, -1, 3, 6, 8, 9, 6, 0, 5, 10, 11, 5, 12, 13 };
/* 1 on a match, otherwise minus the number of glyphs that did match. p: position of the first vertex; uv: its map coordinates; six vertices per glyph, the space may have no quad. */
static int btMatch(const BYTE *v, UINT st, UINT p, UINT uv, UINT n, float *left) {
    *left = 1e9f;
    for (UINT i = 0, g = 0; i < BT_N; i++) {
        if (btS[i] < 0 && n < 2*BT_N) continue;
        float a[2] = { 1e9f, 1e9f }, z[2] = { -1e9f, -1e9f };
        for (UINT j = 0; j < 6; j++) {
            const BYTE *q = v + (6*g + j)*st; const float *t = (const float *)(q + uv); float x = *(const float *)(q + p);
            for (int k = 0; k < 2; k++) { if (t[k] < a[k]) a[k] = t[k]; if (t[k] > z[k]) z[k] = t[k]; }
            if (!(x > -1e6f && x < 1e6f)) return -(int)i;
            if (x < *left) *left = x;
        }
        g++;
        if (btS[i] < 0) continue;
        const short *r = btG[(int)btS[i]]; float e[4] = { a[0]*512 - r[0], a[1]*1024 - r[1], z[0]*512 - r[2], z[1]*1024 - r[3] };
        for (int k = 0; k < 4; k++) if (!(e[k] > -1 && e[k] < 1)) return -(int)i;
    }
    return 1;
}
static HRESULT btDraw(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) {
    static int on = -1, told, odd, miss;
    if (t != D3DPT_TRIANGLELIST || (n != 2*BT_N && n != 2*(BT_N - 1)) || !on) return baseDP(d, t, s, n);
    if (on < 0) { char v[4]; DWORD z = GetEnvironmentVariableA("ACB_BANKTEXT", v, sizeof v); on = !(z == 1 && v[0] == '0'); Log("BANKTEXT on=%d", on); if (!on) return baseDP(d, t, s, n); }
    IDirect3DVertexDeclaration9 *c = 0; D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT m = MAXD3DDECLLENGTH + 1; int p = -1, uv = -1, pt = -1, ut = -1;
    if (IDirect3DDevice9_GetVertexDeclaration(d, &c) || !c) return baseDP(d, t, s, n);
    HRESULT r = IDirect3DVertexDeclaration9_GetDeclaration(c, e, &m); IDirect3DVertexDeclaration9_Release(c); if (r) return baseDP(d, t, s, n);
    for (UINT i = 0; i < m && e[i].Stream != 0xFF; i++) if (!e[i].Stream && !e[i].UsageIndex) {
        if (e[i].Usage == D3DDECLUSAGE_POSITION) p = e[i].Offset, pt = e[i].Type;
        if (e[i].Usage == D3DDECLUSAGE_TEXCOORD) uv = e[i].Offset, ut = e[i].Type; }
    if (p < 0 || uv < 0 || pt < D3DDECLTYPE_FLOAT2 || pt > D3DDECLTYPE_FLOAT4 || ut < D3DDECLTYPE_FLOAT2 || ut > D3DDECLTYPE_FLOAT4) {
        if (odd < 8) { odd++; Log("BANKTEXT layout pos=%d/%d uv=%d/%d n=%d", p, pt, uv, ut, n); }
        return baseDP(d, t, s, n); }
    IDirect3DVertexBuffer9 *b = 0; UINT o = 0, st = 0; BYTE *v; float x = 0; int hit = 0;
    if (IDirect3DDevice9_GetStreamSource(d, 0, &b, &o, &st) || !b) return baseDP(d, t, s, n);
    if (st >= (UINT)p + 8 && st >= (UINT)uv + 8 && st <= 256 && s < 1u << 20 && vbFits(b, o + s*st, 3*n*st) &&
        !IDirect3DVertexBuffer9_Lock(b, o + s*st, 3*n*st, (void **)&v, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) {
        hit = btMatch(v, st, p, uv, n, &x); IDirect3DVertexBuffer9_Unlock(b); }
    IDirect3DVertexBuffer9_Release(b);
    if (hit < -1 && miss < 8) { miss++; Log("BANKTEXT near=%d n=%d", -hit, n); }   /* same beginning, another text */
    float a[16], w[16];
    if (hit <= 0 || IDirect3DDevice9_GetVertexShaderConstantF(d, 0, a, 4)) return baseDP(d, t, s, n);
    for (int i = 0; i < 16; i++) w[i] = a[i];
    for (int i = 0; i < 16; i += 4) { w[i] = a[i]*BT_K; w[i+3] = a[i+3] + a[i]*x*(1 - BT_K); }   /* x -> left + (x - left)*BT_K */
    IDirect3DDevice9_SetVertexShaderConstantF(d, 0, w, 4);
    r = baseDP(d, t, s, n);
    IDirect3DDevice9_SetVertexShaderConstantF(d, 0, a, 4);
    if (!told) { told = 1; Log("BANKTEXT draw=1 frame=%d n=%d", frameNo, n); }
    return r;
}
