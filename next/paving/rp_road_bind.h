/* Caller checks pass, buffers, stream frequencies and vertex layout.
   The callback submits one draw and must not change unrelated state.
   A failed HRESULT can also mean restoration failed. Do not retry a draw
   when submitted is set, even if the callback itself returned an error. */
#ifndef ROME_RP_ROAD_BIND_H
#define ROME_RP_ROAD_BIND_H
#ifndef RP_ROAD_BIND_FAULT
#define RP_ROAD_BIND_FAULT(step) 0
#define RP_ROAD_BIND_LOCAL_FAULT
#endif

typedef HRESULT (*RpRoadEmit)(Dev *,UINT vertices,UINT faces);

static HRESULT rpRoadBind(Dev *d,IDirect3DVertexBuffer9 *vb,IDirect3DIndexBuffer9 *ib,
                      IDirect3DVertexDeclaration9 *decl,UINT vertices,UINT faces,
                      RpRoadEmit emit,int *submitted) {
    IDirect3DVertexBuffer9 *streams[2]={NULL,NULL};
    IDirect3DIndexBuffer9 *indices=NULL;
    IDirect3DVertexDeclaration9 *layout=NULL;
    UINT offset[2]={0,0},stride[2]={0,0};
    DWORD bias=0;
    const DWORD roadBias=0x3e000000u; /* D3DSAMP_MIPMAPLODBIAS as float +0.125 */
    HRESULT hr,back,rc;
    if(!submitted) return E_FAIL;
    *submitted=0;
    if(!d || !vb || !ib || !decl || !vertices || !faces || !emit) return E_FAIL;

    /* Each successful COM getter can own a reference, even if the two
       streams share one buffer. No device writes until the snapshot is whole. */
    for(UINT i=0;i<2;i++) {
        hr=IDirect3DDevice9_GetStreamSource(d,i,&streams[i],&offset[i],&stride[i]);
        if(FAILED(hr)) goto release;
    }
    hr=IDirect3DDevice9_GetIndices(d,&indices);
    if(FAILED(hr)) goto release;
    hr=IDirect3DDevice9_GetVertexDeclaration(d,&layout);
    if(FAILED(hr)) goto release;
    hr=IDirect3DDevice9_GetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,&bias);
    if(FAILED(hr)) goto release;
    if(bias!=0) { hr=E_FAIL; goto release; }

    hr=RP_ROAD_BIND_FAULT(1) ? E_FAIL :
       IDirect3DDevice9_SetStreamSource(d,0,vb,0,sizeof(RpRoadVertex));
    if(FAILED(hr)) goto restore;
    hr=RP_ROAD_BIND_FAULT(2) ? E_FAIL : IDirect3DDevice9_SetStreamSource(d,1,NULL,0,0);
    if(FAILED(hr)) goto restore;
    hr=RP_ROAD_BIND_FAULT(3) ? E_FAIL : IDirect3DDevice9_SetIndices(d,ib);
    if(FAILED(hr)) goto restore;
    hr=RP_ROAD_BIND_FAULT(4) ? E_FAIL : IDirect3DDevice9_SetVertexDeclaration(d,decl);
    if(FAILED(hr)) goto restore;
    hr=RP_ROAD_BIND_FAULT(5) ? E_FAIL :
       IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,roadBias);
    if(FAILED(hr)) goto restore;
    *submitted=1;
    hr=emit(d,vertices,faces);

restore:
    /* Always attempt every restore. Prefer the first restoration failure
       because the next draw can no longer assume the original bindings. */
    back=IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,bias);
    rc=IDirect3DDevice9_SetVertexDeclaration(d,layout);
    if(FAILED(rc) && !FAILED(back)) back=rc;
    rc=IDirect3DDevice9_SetIndices(d,indices);
    if(FAILED(rc) && !FAILED(back)) back=rc;
    for(int i=1;i>=0;i--) {
        rc=IDirect3DDevice9_SetStreamSource(d,i,streams[i],offset[i],stride[i]);
        if(FAILED(rc) && !FAILED(back)) back=rc;
    }
    if(FAILED(back)) hr=back;
release:
    if(layout) IDirect3DVertexDeclaration9_Release(layout);
    if(indices) IDirect3DIndexBuffer9_Release(indices);
    for(UINT i=0;i<2;i++) if(streams[i]) IDirect3DVertexBuffer9_Release(streams[i]);
    return hr;
}

#ifdef RP_ROAD_BIND_LOCAL_FAULT
#undef RP_ROAD_BIND_LOCAL_FAULT
#undef RP_ROAD_BIND_FAULT
#endif
#endif
