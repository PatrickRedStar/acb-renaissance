/* DXVK returns a pointer without checking the range, so a read past a short game buffer would leave its memory.
   Every sized lock of this module goes through here. Each caller already handles a refused lock. */
static unsigned vtShort;      /* refused since the last line of the log */
static int vtIn(UINT size,UINT at,UINT n) { if(!n || (at<=size && n<=size-at)) return 1; vtShort++; return 0; }
static HRESULT vtLockV(IDirect3DVertexBuffer9 *b,UINT at,UINT n,void **p,DWORD f) {
    D3DVERTEXBUFFER_DESC e; *p=0;
    return n && (IDirect3DVertexBuffer9_GetDesc(b,&e) || !vtIn(e.Size,at,n)) ? D3DERR_INVALIDCALL : b->lpVtbl->Lock(b,at,n,p,f);
}
static HRESULT vtLockI(IDirect3DIndexBuffer9 *b,UINT at,UINT n,void **p,DWORD f) {
    D3DINDEXBUFFER_DESC e; *p=0;
    return n && (IDirect3DIndexBuffer9_GetDesc(b,&e) || !vtIn(e.Size,at,n)) ? D3DERR_INVALIDCALL : b->lpVtbl->Lock(b,at,n,p,f);
}
#undef IDirect3DVertexBuffer9_Lock
#undef IDirect3DIndexBuffer9_Lock
#define IDirect3DVertexBuffer9_Lock(b,at,n,p,f) vtLockV(b,at,n,p,f)
#define IDirect3DIndexBuffer9_Lock(b,at,n,p,f) vtLockI(b,at,n,p,f)
