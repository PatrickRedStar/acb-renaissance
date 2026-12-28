/* The relief mesh is submitted with the engine's own stencil state, so an
   enabled stencil is not a reason to refuse. It is safe when the final value
   of a pixel does not depend on how many faces of the mesh cover it. */
#ifndef STONE_STENCIL_H
#define STONE_STENCIL_H
/* f: func, fail, zfail, pass. FAIL cannot happen with ALWAYS. */
static int swStencilFace(const DWORD f[4]) {
    return f[0]==D3DCMP_ALWAYS && f[2]==D3DSTENCILOP_KEEP &&
        (f[3]==D3DSTENCILOP_KEEP || f[3]==D3DSTENCILOP_REPLACE || f[3]==D3DSTENCILOP_ZERO);
}
/* s: two-sided flag, then front and back faces. */
static int swStencilSafe(const DWORD s[9]) {
    return swStencilFace(s+1) && (!s[0] || swStencilFace(s+5));
}
static DWORD swStencilPack(const DWORD s[9]) {
    DWORD v=s[0]&1;
    for(int i=1;i<9;i++) v|=(s[i]&7)<<(3*i);  /* 1..8 share 3 bits, 8 reads as 0 */
    return v;
}
/* A mix of the drawn pixel with the picture behind it, weights adding up to one:
   copy, by alpha, by the constant factor. Numbers are D3DBLEND and D3DBLENDOP. */
static inline int swBlendSafe(unsigned src,unsigned dst,unsigned op) {
    return op==1 && ((src==2 && dst==1) || (src==5 && dst==6) || (src==14 && dst==15));
}
#endif
