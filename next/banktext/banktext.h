/* Bank menu, Russian text: the label "ВМЕСТИМОСТЬ СОКРОВИЩНИЦЫ" is wider than the room left by its value.
   The label is recognised by its glyph rectangles in the font map and narrowed about its left edge. ACB_BANKTEXT=0 turns it off,
   2 narrows every line with known letters, to check the font and matrix path in any menu. */
#ifndef BT_K
#define BT_K .86f     /* also leaves room for two six digit numbers */
#endif
enum { BT_N = 24, BT_GAP = 11 };
static const short btG[14][4] = {   /* left, top, right, bottom in the 512x1024 font map */
    { 477, 597, 502, 633 }, { 199, 559, 237, 595 }, { 134, 610, 157, 646 }, { 322, 962, 350, 998 }, { 482, 719, 511, 755 },
    { 230, 717, 260, 753 }, { 385, 670, 416, 706 }, { 423, 635, 459, 661 }, { 292, 720, 320, 756 }, { 461, 635, 497, 661 },
    { 1, 39, 47, 81 }, { 230, 907, 259, 943 }, { 382, 768, 413, 810 }, { 469, 911, 504, 947 } };
static const signed char btS[BT_N] = { 0, 1, 2, 3, 4, 5, 1, 6, 3, 4, 7, -1, 3, 6, 8, 9, 6, 0, 5, 10, 11, 5, 12, 13 };
/* Map coordinates of a vertex; bytes read are btSize. */
static UINT btSize(int type) { return type >= D3DDECLTYPE_FLOAT2 && type <= D3DDECLTYPE_FLOAT4 ? 8 : type == D3DDECLTYPE_SHORT2N || type == D3DDECLTYPE_SHORT4N || type == D3DDECLTYPE_FLOAT16_2 || type == D3DDECLTYPE_FLOAT16_4 ? 4 : 0; }
static void btUv(const BYTE *q, int type, float *o) {
    if (btSize(type) == 8) { o[0] = ((const float *)q)[0]; o[1] = ((const float *)q)[1]; return; }
    for (int k = 0; k < 2; k++) {
        if (type == D3DDECLTYPE_SHORT2N || type == D3DDECLTYPE_SHORT4N) { o[k] = ((const short *)q)[k]/32767.f; continue; }
        WORD h = ((const WORD *)q)[k]; union { DWORD i; float f; } c; c.i = (h & 0x7c00) ? (h & 0x7fffu) + 0x1c000 : 0; c.i <<= 13; o[k] = h & 0x8000 ? -c.f : c.f; }
}
typedef struct { UINT st, p, uv; int type; float left, right; } BtLine;
/* Map rectangle of one glyph of six vertices; widens the line. */
static int btRect(const BYTE *v, BtLine *l, UINT g, float *a) {
    a[0] = a[1] = 1e9f; a[2] = a[3] = -1e9f;
    for (UINT j = 0; j < 6; j++) {
        const BYTE *q = v + (6*g + j)*l->st; float t[2], x = *(const float *)(q + l->p); btUv(q + l->uv, l->type, t);
        for (int k = 0; k < 2; k++) { if (t[k] < a[k]) a[k] = t[k]; if (t[k] > a[2+k]) a[2+k] = t[k]; }
        if (!(x > -1e6f && x < 1e6f)) return 0;
        if (x < l->left) l->left = x;
        if (x > l->right) l->right = x;
    }
    return 1;
}
static int btSame(const float *a, int i) { const short *r = btG[i]; for (int k = 0; k < 4; k++) { float e = a[k]*(k & 1 ? 1024 : 512) - r[k]; if (!(e > -1 && e < 1)) return 0; } return 1; }
/* 1 on a match, otherwise minus the number of glyphs that did match. The space may have no quad. */
static int btMatch(const BYTE *v, BtLine *l, UINT n) {
    float a[4]; l->left = 1e9f; l->right = -1e9f;
    for (UINT i = 0, g = 0; i < BT_N; i++) {
        if (btS[i] < 0 && n < 2*BT_N) continue;
        if (!btRect(v, l, g++, a) || (btS[i] >= 0 && !btSame(a, btS[i]))) return -(int)i;
    }
    return 1;
}
/* How many glyphs of any line are in the table. */
static int btKnown(const BYTE *v, BtLine *l, UINT n) {
    float a[4]; int c = 0; l->left = 1e9f; l->right = -1e9f;
    for (UINT g = 0; g < n/2; g++) { if (!btRect(v, l, g, a)) return 0; for (int i = 0; i < 14; i++) if (btSame(a, i)) { c++; break; } }
    return c;
}
static int btPx(const float *a, float l, float r, UINT w) {   /* width on the screen in pixels, for the log */
    float p = a[12]*l + a[15], q = a[12]*r + a[15]; if (!(p > 1e-6f && q > 1e-6f)) return -1;
    p = ((a[0]*r + a[3])/q - (a[0]*l + a[3])/p)*.5f*w; return p > -1e6f && p < 1e6f ? (int)(p + .5f) : -1; }
static HRESULT btDraw(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) {
    static int on = -1, told, odd, miss, font, tries; static DWORD odds[8]; int label = n == 2*BT_N || n == 2*(BT_N - 1), look;
    if (t != D3DPT_TRIANGLELIST || !on || n < 6 || n > 160 || n & 1) return baseDP(d, t, s, n);
    if (on < 0) { char v[4]; DWORD z = GetEnvironmentVariableA("ACB_BANKTEXT", v, sizeof v); on = z != 1 || v[0] != '0' ? 1 + (z == 1 && v[0] == '2') : 0; Log("BANKTEXT on=%d", on); if (!on) return baseDP(d, t, s, n); }
    look = on == 2 || (!font && tries < 4000);   /* the first line of text shows whether the font is read correctly */
    if (!label && !look) return baseDP(d, t, s, n);
    if (!font) tries++;
    IDirect3DVertexDeclaration9 *c = 0; D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT m = MAXD3DDECLLENGTH + 1; int p = -1, uv = -1, pt = -1, ut = -1;
    if (IDirect3DDevice9_GetVertexDeclaration(d, &c) || !c) return baseDP(d, t, s, n);
    HRESULT r = IDirect3DVertexDeclaration9_GetDeclaration(c, e, &m); IDirect3DVertexDeclaration9_Release(c); if (r) return baseDP(d, t, s, n);
    for (UINT i = 0; i < m && e[i].Stream != 0xFF; i++) if (!e[i].Stream && !e[i].UsageIndex) {
        if (e[i].Usage == D3DDECLUSAGE_POSITION) p = e[i].Offset, pt = e[i].Type;
        if (e[i].Usage == D3DDECLUSAGE_TEXCOORD) uv = e[i].Offset, ut = e[i].Type; }
    if (p < 0 || uv < 0 || pt < D3DDECLTYPE_FLOAT2 || pt > D3DDECLTYPE_FLOAT4 || !btSize(ut)) {   /* each layout once: street meshes have as many triangles */
        DWORD h = (DWORD)(p & 255) | (DWORD)(pt & 255) << 8 | (DWORD)(uv & 255) << 16 | (DWORD)(ut & 255) << 24; int i = 0; while (i < odd && odds[i] != h) i++;
        if (i == odd && odd < 8) { odds[odd++] = h; Log("BANKTEXT layout pos=%d/%d uv=%d/%d n=%d", p, pt, uv, ut, n); }
        return baseDP(d, t, s, n); }
    IDirect3DVertexBuffer9 *b = 0; UINT o = 0, st = 0; BYTE *v; BtLine l = { 0, (UINT)p, (UINT)uv, ut, 0, 0 }; int hit = 0, known = 0;
    if (IDirect3DDevice9_GetStreamSource(d, 0, &b, &o, &st) || !b) return baseDP(d, t, s, n);
    l.st = st;
    if (st >= (UINT)p + 8 && st >= (UINT)uv + btSize(ut) && st <= 256 && s < 1u << 20 && vbFits(b, o + s*st, 3*n*st) &&
        !IDirect3DVertexBuffer9_Lock(b, o + s*st, 3*n*st, (void **)&v, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) {
        if (label) hit = btMatch(v, &l, n);
        if (hit <= 0 && look) known = btKnown(v, &l, n);
        IDirect3DVertexBuffer9_Unlock(b); }
    IDirect3DVertexBuffer9_Release(b);
    if (!font && (hit > 0 || known > 2)) { font = 1; Log("BANKTEXT font=1 pos=%d/%d uv=%d/%d stride=%d n=%d known=%d", p, pt, uv, ut, st, n, known); }
    if (hit < -1 && miss < 8) { miss++; Log("BANKTEXT near=%d n=%d", -hit, n); }   /* same beginning, another text */
    float a[16], w[16];
    if ((hit <= 0 && !(on == 2 && known > 2)) || IDirect3DDevice9_GetVertexShaderConstantF(d, 0, a, 4)) return baseDP(d, t, s, n);
    for (int i = 0; i < 16; i++) w[i] = a[i];
    for (int i = 0; i < 16; i += 4) { w[i] = a[i]*BT_K; w[i+3] = a[i+3] + a[i]*l.left*(1 - BT_K); }   /* x -> left + (x - left)*BT_K */
    IDirect3DDevice9_SetVertexShaderConstantF(d, 0, w, 4);
    r = baseDP(d, t, s, n);
    IDirect3DDevice9_SetVertexShaderConstantF(d, 0, a, 4);
    if (hit > 0 && !told) { D3DVIEWPORT9 q = { 0 }; told = 1; IDirect3DDevice9_GetViewport(d, &q);
        Log("BANKTEXT draw=1 frame=%d n=%d uv=%d/%d stride=%d width=%d now=%d px", frameNo, n, uv, ut, st, btPx(a, l.left, l.right, q.Width), btPx(w, l.left, l.right, q.Width)); }
    return r;
}
