/* ---- soak: the module lives, streets come and go. scene citysoak<seconds>[m]: load a street, draw, fill its buffers with 0xdd, release all of it,
   load the other one; Reset every fifth time; 96 new shader programs a time. m: a second thread creates and releases resources meanwhile.
   Everything this program creates is tracked by wrappers under the module's own hooks; what the module creates is only counted. ---- */
enum { TEX,VB,IB,RTS,DSS,VSH,PSH,DECL,OTHER,KINDS }; static const char *const kn[KINDS]={"tex","vb","ib","rt","ds","vs","ps","decl","other"};
static struct { IUnknown *p; int k; } own[8192]; static int nown,theirs[KINDS],held[KINDS]; static BYTE *exe0,*exe1; static DWORD mainT; static UINT serial;
static void track(void *p,int k,void *ra) { if(GetCurrentThreadId()!=mainT || !p) return; if((BYTE*)ra>=exe0 && (BYTE*)ra<exe1) { REQUIRE(nown<8192); own[nown].p=p; own[nown++].k=k; } else theirs[k]++; }
#define WRAP(n,kind,params,args,o) static HRESULT (WINAPI *w##n) params; static HRESULT WINAPI my##n params { void *ra=__builtin_return_address(0); HRESULT r=w##n args; if(!r) track(*o,kind,ra); return r; }
#define DV IDirect3DDevice9 *t
WRAP(CreateTexture,TEX,(DV,UINT a,UINT b,UINT c,DWORD e,D3DFORMAT f,D3DPOOL g,IDirect3DTexture9 **o,HANDLE *h),(t,a,b,c,e,f,g,o,h),o)
WRAP(CreateVertexBuffer,VB,(DV,UINT a,DWORD b,DWORD c,D3DPOOL e,IDirect3DVertexBuffer9 **o,HANDLE *h),(t,a,b,c,e,o,h),o)
WRAP(CreateIndexBuffer,IB,(DV,UINT a,DWORD b,D3DFORMAT c,D3DPOOL e,IDirect3DIndexBuffer9 **o,HANDLE *h),(t,a,b,c,e,o,h),o)
WRAP(CreateRenderTarget,RTS,(DV,UINT a,UINT b,D3DFORMAT c,D3DMULTISAMPLE_TYPE e,DWORD f,BOOL g,IDirect3DSurface9 **o,HANDLE *h),(t,a,b,c,e,f,g,o,h),o)
WRAP(CreateDepthStencilSurface,DSS,(DV,UINT a,UINT b,D3DFORMAT c,D3DMULTISAMPLE_TYPE e,DWORD f,BOOL g,IDirect3DSurface9 **o,HANDLE *h),(t,a,b,c,e,f,g,o,h),o)
WRAP(CreateVertexShader,VSH,(DV,const DWORD *a,IDirect3DVertexShader9 **o),(t,a,o),o)
WRAP(CreatePixelShader,PSH,(DV,const DWORD *a,IDirect3DPixelShader9 **o),(t,a,o),o)
WRAP(CreateVertexDeclaration,DECL,(DV,const D3DVERTEXELEMENT9 *a,IDirect3DVertexDeclaration9 **o),(t,a,o),o)
static void wrapAll(void) {      /* before Attach, so that the module's hooks sit on top */
    exe0=(BYTE*)GetModuleHandleA(NULL); exe1=exe0+((IMAGE_NT_HEADERS*)(exe0+((IMAGE_DOS_HEADER*)exe0)->e_lfanew))->OptionalHeader.SizeOfImage; mainT=GetCurrentThreadId(); DWORD o;
#define PUT(n) { void **s=(void**)&d->lpVtbl->n; w##n=(void*)*s; REQUIRE(VirtualProtect(s,4,PAGE_EXECUTE_READWRITE,&o)); *s=(void*)my##n; VirtualProtect(s,4,o,&o); }
    PUT(CreateTexture) PUT(CreateVertexBuffer) PUT(CreateIndexBuffer) PUT(CreateRenderTarget) PUT(CreateDepthStencilSurface) PUT(CreateVertexShader) PUT(CreatePixelShader) PUT(CreateVertexDeclaration)
}
static void where(const char *w,void *p) { HMODULE m=NULL; char n[MAX_PATH]="?"; if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,p,&m)) { GetModuleFileNameA(m,n,sizeof n); char *b=strrchr(n,'\\'); fprintf(out,"  %s %p %s+%lx\n",w,p,b?b+1:n,(DWORD)((BYTE*)p-(BYTE*)m)); } else if(w[0]!='s') fprintf(out,"  %s %p\n",w,p); }
static LONG WINAPI crashed(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *r=e->ExceptionRecord; CONTEXT *c=e->ContextRecord; fprintf(out,"CRASH code=%08lx access=%lu at=%08lx\n",r->ExceptionCode,r->NumberParameters>1?(DWORD)r->ExceptionInformation[0]:9,r->NumberParameters>1?(DWORD)r->ExceptionInformation[1]:0);
    where("eip",r->ExceptionAddress); fprintf(out,"  eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx\n",c->Eax,c->Ebx,c->Ecx,c->Edx,c->Esi,c->Edi);
    for(DWORD *s=(DWORD*)c->Esp,i=0,k=0;i<1500 && k<24 && !IsBadReadPtr(s+i,4);i++) { HMODULE m; if(GetModuleHandleExA(6,(void*)s[i],&m)) { where("stack",(void*)s[i]); k++; } }
    ExitProcess(9);
}
static void *variant(const char *name,int pixel) {      /* the same program with one constant changed in its last bits: a new object with a new hash */
    static DWORD c[4096]; FILE *f=fopen(name,"rb"); REQUIRE(f); size_t n=fread(c,4,4096,f),i=1; fclose(f); while(i+5<n && c[i]!=0x05000051) i++; REQUIRE(i+5<n); c[i+2]^=1+serial++%0x3fff;
    void *s=NULL; if(pixel) OK(IDirect3DDevice9_CreatePixelShader(d,c,(void*)&s)); else OK(IDirect3DDevice9_CreateVertexShader(d,c,(void*)&s)); return s;
}
static void streetFree(int unbind) {
    IDirect3DSurface9 *bb; OK(IDirect3DDevice9_GetBackBuffer(d,0,0,D3DBACKBUFFER_TYPE_MONO,&bb)); OK(IDirect3DDevice9_SetRenderTarget(d,0,bb)); IDirect3DSurface9_Release(bb); OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    if(unbind) { for(int i=0;i<16;i++) IDirect3DDevice9_SetTexture(d,i,NULL); for(int i=0;i<3;i++) IDirect3DDevice9_SetStreamSource(d,i,NULL,0,0); IDirect3DDevice9_SetIndices(d,NULL); IDirect3DDevice9_SetVertexShader(d,NULL); IDirect3DDevice9_SetPixelShader(d,NULL); }
    IDirect3DSurface9_Release(atlasS); IDirect3DSurface9_Release(zs); memset(held,0,sizeof held);
    for(int i=nown;i-->0;) { void *p; IUnknown *u=own[i].p; int k=own[i].k;
        if(k==VB) { IDirect3DVertexBuffer9 *U=(void*)u; D3DVERTEXBUFFER_DESC e; OK(IDirect3DVertexBuffer9_GetDesc(U,&e)); OK(IDirect3DVertexBuffer9_Lock(U,0,0,&p,0)); memset(p,0xdd,e.Size); IDirect3DVertexBuffer9_Unlock(U); }
        if(k==IB) { IDirect3DIndexBuffer9 *U=(void*)u; D3DINDEXBUFFER_DESC e; OK(IDirect3DIndexBuffer9_GetDesc(U,&e)); OK(IDirect3DIndexBuffer9_Lock(U,0,0,&p,0)); memset(p,0xdd,e.Size); IDirect3DIndexBuffer9_Unlock(U); }
        if(IUnknown_Release(u)) held[k]++; }
    nown=0; memset(cmap,0,sizeof cmap); for(DWORD i=0;i<cmeshes;i++) free(cm[i].s); free(cm); free(cbase); cm=NULL; cbase=NULL;
}
static DWORD WINAPI loader(void *x) {      /* m */
    (void)x; for(UINT n=0;;n++) { IDirect3DTexture9 *t[6]={0}; IDirect3DVertexBuffer9 *v[6]={0}; void *p; D3DLOCKED_RECT l;
        for(int i=0;i<6;i++) { if(!IDirect3DDevice9_CreateTexture(d,64<<(n+i)%3,64,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t[i],NULL) && !IDirect3DTexture9_LockRect(t[i],0,&l,NULL,0)) { memset(l.pBits,n,l.Pitch*64); IDirect3DTexture9_UnlockRect(t[i],0); }
            if(!IDirect3DDevice9_CreateVertexBuffer(d,2000<<(n+i)%4,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&v[i],NULL) && !IDirect3DVertexBuffer9_Lock(v[i],0,0,&p,0)) { memset(p,n,2000); IDirect3DVertexBuffer9_Unlock(v[i]); } }
        Sleep(2); for(int i=0;i<6;i++) { if(t[i]) IDirect3DTexture9_Release(t[i]); if(v[i]) IDirect3DVertexBuffer9_Release(v[i]); } }
    return 0;
}
static void soak(int seconds,D3DPRESENT_PARAMETERS *pp,int threads) {
    int quick=strchr(__argv[2]+8,'q')!=NULL,same=strchr(__argv[2]+8,'w')!=NULL;      /* q: short first streets, w: no new shader programs */
    void *b=malloc(256); memset(b,0x41,256); volatile UINT_PTR at=(UINT_PTR)b; free(b); fprintf(out,"FREED memory is %s\n",*(BYTE*)(at+100)==0x41?"left as it was":"overwritten: a read of a freed object shows");
    DWORD t0=GetTickCount(); if(threads) CreateThread(NULL,0,loader,NULL,0,NULL); cwalk=cresolve=1; cforeign=10;
    for(int n=1;GetTickCount()-t0<1000u*seconds;n++) {
        int frames=n<3?quick?200:900:30+(n*37)%90,reset=n%5==0; DWORD t1=GetTickCount(); if(n>1) base_(); clip_=!(n&1); memset(theirs,0,sizeof theirs); city(0,0); DWORD t2=GetTickCount();
        for(int f=0;f<frames;f++) { MSG g; while(PeekMessageA(&g,NULL,0,0,PM_REMOVE)) DispatchMessageA(&g); begin(); drawCity(0);
            if(!same && f>=4 && f<28) for(int k=0;k<2;k++) { const CMesh *m=cm+(f*7+k)%cmeshes; const CSub *s=m->s; int two; camera(ci[0].w,ceye,ccam+3,ccam+6,ccam+9); material(s,m->st==24,&two); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[m->st==24])); OK(IDirect3DDevice9_SetStreamSource(d,0,m->v,0,m->st)); OK(IDirect3DDevice9_SetIndices(d,m->i));
                static const char *const V[]={"3ca97557.vs","4d76bef0.vs","f46bd9c9.vs","eccbb5a1.vs"}; OK(IDirect3DDevice9_SetVertexShader(d,variant(V[2*two+(m->st==24)],0))); hit(0,0,s->first,s->nv,3*s->face,s->nf,0); OK(IDirect3DDevice9_SetPixelShader(d,variant(two?"546f0258.ps":"90aab900.ps",1))); hit(0,0,s->first,s->nv,3*s->face,s->nf,0); }
            OK(IDirect3DDevice9_EndScene(d)); OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL)); OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds)); }
        streetFree(n%3!=0); fprintf(out,"CYCLE %d s=%lu frames=%d load_ms=%lu held",n,(GetTickCount()-t0)/1000,frames,t2-t1); for(int k=0;k<KINDS;k++) if(held[k]) fprintf(out," %s=%d",kn[k],held[k]); fprintf(out," module_made"); for(int k=0;k<KINDS;k++) if(theirs[k]) fprintf(out," %s=%d",kn[k],theirs[k]);
        if(reset) { HRESULT h=IDirect3DDevice9_Reset(d,pp); fprintf(out," reset=%08lx",h); if(h) { fprintf(out,"\nFAIL reset: something in the default pool is still alive\n"); exit(6); } } fputc(' ',out); memory("cycle"); }
    fprintf(out,"SOAK finished\n");
}
