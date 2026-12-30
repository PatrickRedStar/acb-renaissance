/* Appended with tests/bridge.c to a disposable copy of blades.c. Calls the layers' own entry points.
   what: 0 set up, 1 two-layer wall, 2 window details, 3 props read, 4 props draw, 5 release. */
#define BL_COUNT(p,n) Log("LAYERS why %s=%d",#p,(int)(n))
#define HWN(e) (hw.n[0][e]+hw.n[1][e])
int TestLayer(Dev *d,int what,int fr,UINT nv,UINT n,void *key,void (*logger)(const char*,...)) {
    frameNo=1000+fr;
    if(what==0) {
        static const D3DVERTEXELEMENT9 el[]={{0,0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0},{0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
            {0,16,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
            {0,24,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},{0,28,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()};
        Log=(void*)logger; HdKey=key; base=base0=d->lpVtbl->DrawIndexedPrimitive; baseSP=(void*)d->lpVtbl->SetPixelShader; baseU=(void*)d->lpVtbl->DrawPrimitiveUP;
        InitializeCriticalSection(&hlL); InitializeCriticalSection(&suL);
        wallInit(d); hwInit(d); swTimeInit(1);
        return IDirect3DDevice9_CreateVertexDeclaration(d,el,&bd) ? -1 : 0;
    }
    if(what==1) {
        static const DWORD pair[4]={0xf56101c5,0x022b08f8,0x8cf6cf8c,0x41d2a220};
        unsigned before=sw.drawn; HRESULT r=E_FAIL;
        int did=wall(d,pair,D3DPT_TRIANGLELIST,0,0,nv,0,n,&r);
        return (did && FAILED(r)) || sw.error ? -1 : sw.drawn!=before ? 2 : did;
    }
    if(what==2) { unsigned before=HWN(HW_DRAWN); hwDraw(d,0,0,nv,0,n); return hw.error ? -1 : HWN(HW_DRAWN)!=before; }
    if(what==3) { prNote(d,0,0,nv,0,n); return pr.error ? -1 : pr.nf; }
    if(what==4) { prDraw(d,D3DPT_TRIANGLELIST); return pr.error || busy ? -1 : pr.count ? pr.drawn : 0; }
    BL_COUNT(house_calls,HWN(HW_SEEN)); BL_COUNT(house_drawn,HWN(HW_DRAWN)); BL_COUNT(house_state,HWN(HW_STATE)); BL_COUNT(house_shader,HWN(HW_SHADER));
    BL_COUNT(props_active,pr.count); BL_COUNT(props_evals,pr.evals); BL_COUNT(props_tris,pr.tris);
    hwRelease(); prRelease(); swRelease(); IDirect3DVertexDeclaration9_Release(bd); bd=0;
    return 0;
}
