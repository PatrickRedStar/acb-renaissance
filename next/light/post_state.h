/* Keep the original depth and colour transfer order. Do not feed stale
   inputs to downstream passes if any of the device calls rejects a bind. */
static int wfBeginPost(Dev *d, IDirect3DSurface9 *source) {
    aoZf=-99;
    if (!aoRT || FAILED(IDirect3DDevice9_SetRenderTarget(d,0,aoRT))) return 1;
    if (!aoDS || FAILED(IDirect3DDevice9_SetDepthStencilSurface(d,aoDS))) return 2;
    if (!aoR->r[aZ] || FAILED(IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)aoR->r[aZ]))) return 3;
    HRESULT depth=IDirect3DDevice9_SetRenderState(d,D3DRS_POINTSIZE,0x7FA05000);
    HRESULT reset=IDirect3DDevice9_SetRenderState(d,D3DRS_POINTSIZE,0x3F800000);
    if (FAILED(depth)) return 4;
    if (FAILED(reset)) return 5;
    if (!aoR->r[aAs] || FAILED(IDirect3DDevice9_SetRenderTarget(d,0,(IDirect3DSurface9*)aoR->r[aAs]))) return 6;
    if (FAILED(IDirect3DDevice9_SetDepthStencilSurface(d,0))) return 7;
    if (!source || !aoR->r[aCs] ||
        FAILED(baseSR(d,source,0,(IDirect3DSurface9*)aoR->r[aCs],0,D3DTEXF_NONE))) return 8;
    aoZf=frameNo;
    return 0;
}
static void wfPostFault(int step) {
    /* Never reuse a transfer from a pass that could not be completed. */
    aoZf=-99;
    static unsigned seen;
    if (!(seen & (1u<<step))) {
        seen|=1u<<step;
        Log("POST failed=%d frame=%d",step,frameNo);
    }
}
static void wfRestorePost(Dev *d,IDirect3DSurface9 *rt,IDirect3DSurface9 *depth,IDirect3DStateBlock9 *sb) {
    /* Always attempt every restoration, even if an earlier one failed. */
    HRESULT hr=IDirect3DDevice9_SetTexture(d,0,0);
    hr |= IDirect3DDevice9_SetTexture(d,1,0);
    if (rt) hr |= IDirect3DDevice9_SetRenderTarget(d,0,rt);
    hr |= IDirect3DDevice9_SetDepthStencilSurface(d,depth);
    hr |= IDirect3DStateBlock9_Apply(sb);
    if (FAILED(hr)) wfPostFault(13);
}
