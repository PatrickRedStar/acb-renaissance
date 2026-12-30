/* ---- city: a real street written by street.py, in the game's buffers, with its materials, maps and shader pairs.
   The sun and its shadow map, sky light and fog are invented. blend: 0 opaque, else every second house from 12 m on fades by this constant factor. ---- */
typedef struct { DWORD first,nv,face,nf,k[4]; IDirect3DTexture9 *t[4]; } CSub;
typedef struct { IDirect3DVertexBuffer9 *v; IDirect3DIndexBuffer9 *i; DWORD st,ns; CSub *s; float c[3],r; } CMesh;
typedef struct { DWORD m; float w[12]; } CInst;
static CMesh *cm; static BYTE *cbase; static DWORD cmeshes; static int csoak; static const CInst *ci; static UINT cn; static DWORD cblend; static int cframe,cwarm; static IDirect3DVertexShader9 *cvs[4]; static IDirect3DPixelShader9 *cps[2];
static IDirect3DVertexDeclaration9 *cdecl_[2]; static IDirect3DVertexBuffer9 *cao; static Mesh cground; static IDirect3DTexture9 *cflat,*cstone; static const float *ccam; static UINT cdraws,cextra; static float ceye[3]; static int clip_,cwalk,cforeign,cresolve; static IDirect3DSurface9 *cpost; static IDirect3DVertexShader9 *cfvs[2]; static IDirect3DSurface9 *cdepth,*cnull; static double cthread0,cthread1;
static double threadUs(void) { FILETIME a,b,k,u; GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u); return ((double)k.dwLowDateTime+u.dwLowDateTime)/10; }
static struct { void *t; DWORD k; } cmap[1024];
static void remember(void *t,DWORD k) { UINT i=((UINT_PTR)t>>4)&1023; while(cmap[i].t) i=(i+1)&1023; cmap[i].t=t; cmap[i].k=k; }
static DWORD WINAPI keyCity(void *t) { if(t) for(UINT i=((UINT_PTR)t>>4)&1023;cmap[i].t;i=(i+1)&1023) if(cmap[i].t==t) return cmap[i].k; return 0; }
static IDirect3DTexture9 *solid(DWORD c,D3DFORMAT f,int n) { IDirect3DTexture9 *t; D3DLOCKED_RECT l; OK(IDirect3DDevice9_CreateTexture(d,n,n,1,0,f,D3DPOOL_MANAGED,&t,NULL)); OK(IDirect3DTexture9_LockRect(t,0,&l,NULL,0));
    for(int y=0;y<n;y++) for(int x=0;x<n;x++) ((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]=c?c:(DWORD)((x*73+y*151+x*y*29)%256*0x010000|(x*199+y*57+x*x*13)%256*0x100); OK(IDirect3DTexture9_UnlockRect(t,0)); return t; }
static const char *cset="";
/* How the maps are held: managed; y: as our d3d9.dll holds the HD maps, default pool filled from a system copy that is freed; e: 4x4 colours instead */
static IDirect3DTexture9 *solid(DWORD c,D3DFORMAT f,int n); static void remember(void *t,DWORD k);
static IDirect3DTexture9 *map_(DWORD k) {
    const char *how=__argv[2]+5; int hd=strchr(how,'y')!=NULL; if(strchr(how,'e')) { IDirect3DTexture9 *s=solid(0xff808080,D3DFMT_A8R8G8B8,4); remember(s,k); return s; }
    char n[40]; DWORD h[5]; snprintf(n,sizeof n,"scene%s\\%08lx.tex",cset,k); FILE *f=fopen(n,"rb"); if(!f) return NULL; REQUIRE(fread(h,4,5,f)==5); IDirect3DTexture9 *t; UINT bs=h[3]==0x31545844?8:16;
    OK(IDirect3DDevice9_CreateTexture(d,h[1],h[2],h[4],0,h[3],hd?D3DPOOL_SYSTEMMEM:D3DPOOL_MANAGED,&t,NULL));
    for(UINT i=0;i<h[4];i++) { D3DLOCKED_RECT l; UINT w=h[1]>>i,q=h[2]>>i; if(!w) w=1; if(!q) q=1; OK(IDirect3DTexture9_LockRect(t,i,&l,NULL,0)); for(UINT y=0;y<(q+3)/4;y++) REQUIRE(fread((BYTE*)l.pBits+y*l.Pitch,bs,(w+3)/4,f)==(w+3)/4); OK(IDirect3DTexture9_UnlockRect(t,i)); }
    if(hd) { IDirect3DTexture9 *g; OK(IDirect3DDevice9_CreateTexture(d,h[1],h[2],h[4],0,h[3],D3DPOOL_DEFAULT,&g,NULL)); OK(IDirect3DDevice9_UpdateTexture(d,(void*)t,(void*)g)); IDirect3DTexture9_Release(t); t=g; }
    fclose(f); remember(t,k); return t;
}
/* The game's shadow chain. S0 = 153.75 m is from the live log; the other widths keep the old test's proportions (guess). */
static float csun[3]={.62f,-.42f,.66f},cshade[3][4]; static const float cwide[4]={153.75f,32.4f,14.3f,6.7f},cmid[4]={52,11,5,2.2f}; static float cs_[4][4],co_[4][4];
#define CS(k) cs_[k][0],cs_[k][1],cs_[k][2],cs_[k][3]
#define CO(k) co_[k][0],co_[k][1],co_[k][2],co_[k][3]
static IDirect3DTexture9 *atlas,*zt,*cgrey; static IDirect3DSurface9 *atlasS,*atlasC,*zs,*zd; static IDirect3DVertexShader9 *zv,*sv; static IDirect3DPixelShader9 *zp,*sp;
static Mesh rig; static float rigAt; static float rigW[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static int seen(const CMesh *m,const float *w,const float *eye,float near_); static IDirect3DTexture9 *solid(DWORD c,D3DFORMAT f,int n);
static Vertex rv[4000]; static WORD rx[6000]; static int rn,rf;
/* box in wall axes: x right, y towards the camera from the wall face, z up */
static void rbox(float x0,float y0,float z0,float x1,float y1,float z1) {
    static const BYTE F[6][4]={{0,1,3,2},{4,6,7,5},{0,4,5,1},{2,3,7,6},{0,2,6,4},{1,5,7,3}}; static const int N[6][3]={{0,0,-1},{0,0,1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}}; float c[8][3]; for(int i=0;i<8;i++) { c[i][0]=i&1?x1:x0; c[i][1]=i&2?y1:y0; c[i][2]=i&4?z1:z0; }
    const float *R=ccam+3,*D=ccam+9; float k=3.81481368e-6f*64,L=sqrtf(D[0]*D[0]+D[1]*D[1]),f[2]={-D[0]/L,-D[1]/L},g[2]={R[0],R[1]};
    for(int q=0;q<6;q++) { static const WORD Q4[6]={0,1,2,0,2,3}; for(int i=0;i<6;i++) rx[3*rf+i]=(WORD)(rn+Q4[i]); rf+=2; for(int i=0;i<4;i++) { const float *p=c[F[q][i]]; float w[3]={g[0]*p[0]+f[0]*p[1],g[1]*p[0]+f[1]*p[1],p[2]}; const int *n=N[q]; Vertex *v=rv+rn++; for(int j=0;j<3;j++) v->p[j]=(SHORT)lrintf(w[j]/k); v->p[3]=64;
            float m[3]={g[0]*n[0]+f[0]*n[1],g[1]*n[0]+f[1]*n[1],(float)n[2]}; for(int j=0;j<3;j++) v->n[j]=(BYTE)lrintf(127+127*m[j]); v->n[3]=127; v->t[0]=(BYTE)lrintf(127+127*g[0]); v->t[1]=(BYTE)lrintf(127+127*g[1]); v->t[2]=127; v->t[3]=127; } } }
static void rigMake(void) {
    rbox(-3.5f,-.4f,-.2f,3.5f,0,5.5f);                                                    /* wall */
    static const float out_[5]={.02f,.03f,.05f,.10f,.20f}; for(int i=0;i<5;i++) rbox(-3,0,4.9f-.55f*i,-.4f,out_[i],4.95f-.55f*i);      /* ledges 5 cm thick, 2..20 cm deep */
    for(int i=0;i<6;i++) rbox(.1f,0,2.7f+.4f*i,.5f+.12f*(i&1),.05f,3.05f+.4f*i);           /* corner stones 5 cm deep */
    for(int i=0;i<7;i++) rbox(1.2f,.9f,2.6f+.35f*i,3.2f,.95f,2.68f+.35f*i);                 /* scaffold planks 8 cm high, 90 cm off the wall */
    for(int i=0;i<3;i++) rbox(1.2f+.95f*i,.95f,0,1.3f+.95f*i,1.05f,5.1f);                   /* its posts */
    rbox(-2.5f,.5f,0,-1.9f,1.1f,.6f);                                                      /* crate */
    rig=mesh(rv,rn,rx,rf); float L=sqrtf(ccam[9]*ccam[9]+ccam[10]*ccam[10]); rigW[3]=ccam[0]+ccam[9]/L*rigAt; rigW[7]=ccam[1]+ccam[10]/L*rigAt; }
static void cellsMake(void) {
    const char *a=__argv[2]; if(strchr(a+4,'j')) csun[2]=.2f;      /* j: a low sun, 15 degrees */
    if(strlen(a)>4 && a[4]=='r') { rigAt=(float)atof(a+7); rigMake(); }
    float l=sqrtf(csun[0]*csun[0]+csun[1]*csun[1]+csun[2]*csun[2]); for(int i=0;i<3;i++) csun[i]/=l;
    float r[3]={csun[1],-csun[0],0},u[3]; l=sqrtf(r[0]*r[0]+r[1]*r[1]); for(int i=0;i<3;i++) r[i]/=l; u[0]=csun[1]*r[2]-csun[2]*r[1]; u[1]=csun[2]*r[0]-csun[0]*r[2]; u[2]=csun[0]*r[1]-csun[1]*r[0];
    for(int i=0;i<3;i++) { cshade[0][i]=r[i]; cshade[1][i]=u[i]; cshade[2][i]=csun[i]; }
    for(int k=0;k<4;k++) { float c[3]={ccam[0]+cmid[k]*ccam[9],ccam[1]+cmid[k]*ccam[10],ccam[2]+cmid[k]*ccam[11]},x[3]; for(int i=0;i<3;i++) x[i]=cshade[i][0]*c[0]+cshade[i][1]*c[1]+cshade[i][2]*c[2];
        cs_[k][0]=1/cwide[k]; cs_[k][1]=-1/cwide[k]; cs_[k][2]=-1/400.f; cs_[k][3]=1; co_[k][0]=.5f-x[0]/cwide[k]; co_[k][1]=.5f+x[1]/cwide[k]; co_[k][2]=.5f+x[2]/400; }
    OK(IDirect3DDevice9_CreateTexture(d,16384,4096,1,D3DUSAGE_DEPTHSTENCIL,D3DFMT_D24X8,D3DPOOL_DEFAULT,&atlas,NULL)); OK(IDirect3DTexture9_GetSurfaceLevel(atlas,0,&atlasS)); OK(IDirect3DDevice9_CreateRenderTarget(d,16384,4096,MAKEFOURCC('N','U','L','L'),0,0,FALSE,&atlasC,NULL));
    OK(IDirect3DDevice9_CreateTexture(d,W,H,1,D3DUSAGE_RENDERTARGET,D3DFMT_R32F,D3DPOOL_DEFAULT,&zt,NULL)); OK(IDirect3DTexture9_GetSurfaceLevel(zt,0,&zs)); OK(IDirect3DDevice9_CreateDepthStencilSurface(d,W,H,D3DFMT_D24S8,0,0,FALSE,&zd,NULL));
    zv=code("z.vs",0); zp=code("z.ps",1); cgrey=solid(0xffb8b0a0,D3DFMT_A8R8G8B8,4); }
static void houseDraw(const CMesh *m) { OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[m->st==24])); OK(IDirect3DDevice9_SetStreamSource(d,0,m->v,0,m->st)); OK(IDirect3DDevice9_SetStreamSource(d,1,cao,0,4)); OK(IDirect3DDevice9_SetIndices(d,m->i)); const CSub *a=m->s,*b=m->s+m->ns-1; UINT nv=0; for(DWORD j=0;j<m->ns;j++) if(m->s[j].first+m->s[j].nv>nv) nv=m->s[j].first+m->s[j].nv; OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,nv,3*a->face,b->face+b->nf-a->face)); }
static void rigDraw(void) { OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[0])); attach(&rig); OK(IDirect3DDevice9_SetStreamSource(d,1,cao,0,4)); OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,rig.nv,0,rig.nt)); }
static void cellRows(int k,const float *w) { float m[16]={0}; for(int i=0;i<3;i++) { float g=(i==2?1:i?-2:2)*cs_[k][i]; for(int j=0;j<4;j++) { float a=j==3?cshade[i][3]:0; for(int q=0;q<3;q++) a+=cshade[i][q]*w[4*q+j]; m[4*i+j]=g*a; } m[4*i+3]+=i==2?co_[k][2]:(i?-1:1)*(2*co_[k][i]-1-1/4096.f); } m[15]=1; OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,m,4)); }
static void cellPass(void) {
    float bias=strchr(__argv[2]+4,'b')?0:1.5f,no=0;      /* b: no slope bias, the worst case for stripes */ OK(IDirect3DDevice9_SetTexture(d,15,NULL)); OK(IDirect3DDevice9_SetRenderTarget(d,0,atlasC)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,atlasS)); OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_ZBUFFER,0,1,0)); RS(CULLMODE,D3DCULL_NONE); RS(SLOPESCALEDEPTHBIAS,*(DWORD*)&bias); OK(IDirect3DDevice9_SetVertexShader(d,zv)); OK(IDirect3DDevice9_SetPixelShader(d,zp));
    for(int k=0;k<4;k++) { D3DVIEWPORT9 vp={4096*k,0,4096,4096,0,1}; OK(IDirect3DDevice9_SetViewport(d,&vp)); if(rigAt) { cellRows(k,rigW); rigDraw(); continue; }
        if(!strchr(__argv[2]+4,'z')) for(UINT i=0;i<cn;i++) { const CMesh *m=cm+ci[i].m; const float *w=ci[i].w; float c[3],s=sqrtf(w[0]*w[0]+w[4]*w[4]+w[8]*w[8])*m->r/cwide[k]; for(int a=0;a<3;a++) { c[a]=w[4*a+3]; for(int j=0;j<3;j++) c[a]+=w[4*a+j]*m->c[j]; } int out_=0; for(int a=0;a<2;a++) { float x=(cshade[a][0]*c[0]+cshade[a][1]*c[1]+cshade[a][2]*c[2])*cs_[k][a]+co_[k][a]; out_|=x+s<0 || x-s>1; } if(out_) continue; cellRows(k,w); houseDraw(m); } }
    RS(SLOPESCALEDEPTHBIAS,*(DWORD*)&no); RS(CULLMODE,D3DCULL_CW); OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds)); OK(IDirect3DDevice9_SetTexture(d,15,(void*)atlas)); OK(IDirect3DDevice9_SetSamplerState(d,15,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR)); OK(IDirect3DDevice9_SetSamplerState(d,15,D3DSAMP_MINFILTER,D3DTEXF_LINEAR)); }
static void depthPass(void) {
    const float *eye=ceye; OK(IDirect3DDevice9_SetRenderTarget(d,0,zs)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,zd)); OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,~0u,1,0)); OK(IDirect3DDevice9_SetVertexShader(d,zv)); OK(IDirect3DDevice9_SetPixelShader(d,zp));
    for(int i=0;i<9;i++) { camera(I,eye,ccam+3,ccam+6,ccam+9); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[0])); attach(&cground); OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,cground.nv,0,cground.nt)); }      /* the module samples every eighth draw */
    if(rigAt) { camera(rigW,eye,ccam+3,ccam+6,ccam+9); rigDraw(); } else for(UINT i=0;i<cn;i++) { const CMesh *m=cm+ci[i].m; if(!seen(m,ci[i].w,eye,0)) continue; camera(ci[i].w,eye,ccam+3,ccam+6,ccam+9); houseDraw(m); }
    OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds)); }
static void memory(const char *when) {
    MEMORY_BASIC_INFORMATION b; SIZE_T com=0,res=0,big=0,own_=0,fr=0; for(BYTE *p=0;VirtualQuery(p,&b,sizeof b)==sizeof b;p=(BYTE*)b.BaseAddress+b.RegionSize) { if(b.State==MEM_FREE) fr+=b.RegionSize; if(b.State==MEM_COMMIT && b.Type==MEM_PRIVATE) own_+=b.RegionSize; if(b.State==MEM_COMMIT) com+=b.RegionSize; else if(b.State==MEM_RESERVE) res+=b.RegionSize; else if(b.RegionSize>big) big=b.RegionSize; if((BYTE*)b.BaseAddress+b.RegionSize<p) break; }
    fprintf(out,"MEM %s committed_kb=%lu reserved_kb=%lu largest_free_kb=%lu texture_free_mb=%u private_kb=%lu free_kb=%lu\n",when,(DWORD)(com>>10),(DWORD)(res>>10),(DWORD)(big>>10),IDirect3DDevice9_GetAvailableTextureMem(d)>>20,(DWORD)(own_>>10),(DWORD)(fr>>10));
}
static double ccpu[4096]; static int ccn;
static void material(const CSub *s,int colour,int *two) {
    *two=s->k[2]!=0; for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,i,(void*)NULL));
    if(*two) for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,(i&1)*2+i/2,(void*)s->t[i])); else for(int i=0;i<2;i++) OK(IDirect3DDevice9_SetTexture(d,i,(void*)s->t[i]));
    OK(IDirect3DDevice9_SetVertexShader(d,cvs[2**two+colour])); OK(IDirect3DDevice9_SetPixelShader(d,cps[*two]));
}
/* As the game: only houses in view (90 x 59 degrees). near_: the depth pass takes everything within that distance instead. */
static int seen(const CMesh *m,const float *w,const float *eye,float near_) {
    float v[3],a[3]={0},s=sqrtf(w[0]*w[0]+w[4]*w[4]+w[8]*w[8]),r=m->r*s; for(int i=0;i<3;i++) { v[i]=w[4*i+3]-eye[i]; for(int j=0;j<3;j++) v[i]+=w[4*i+j]*m->c[j]; }
    if(near_>0) return v[0]*v[0]+v[1]*v[1]<(near_+r)*(near_+r);
    for(int k=0;k<3;k++) for(int i=0;i<3;i++) a[k]+=v[i]*ccam[3+3*k+i];
    return a[2]>-r && fabsf(a[0])<a[2]+1.42f*r && fabsf(a[1])<a[2]*.5625f+1.15f*r;
}
static void drawCity(int warm) {
    LARGE_INTEGER a,b,hz; int two; cframe++; float *eye=ceye; memcpy(eye,ccam,12); if(!warm && !ccn) cthread0=threadUs(); if(!warm) cthread1=threadUs();
    if(cwalk) { int g=(cframe/4)%600; float s=.12f*(g<300?g:600-g); for(int i=0;i<2;i++) eye[i]+=s*ccam[9+i]; } int check=warm && (cframe>=cwarm-1 || cframe==3 || cframe==60); cdraws=cextra=0;
    QueryPerformanceCounter(&a); depthPass(); cellPass();
    if(cwalk) {     /* the game draws every house again into shadow and depth maps: colour writes off */
        OK(IDirect3DDevice9_SetRenderTarget(d,0,cnull)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,cdepth)); OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_ZBUFFER,0,1,0)); RS(COLORWRITEENABLE,0); OK(IDirect3DDevice9_SetPixelShader(d,cps[0]));
        for(UINT i=0;i<cn;i++) { const CMesh *m=cm+ci[i].m; if(!seen(m,ci[i].w,eye,45)) continue; camera(ci[i].w,eye,ccam+3,ccam+6,ccam+9); OK(IDirect3DDevice9_SetVertexShader(d,cvs[m->st==24])); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[m->st==24])); OK(IDirect3DDevice9_SetStreamSource(d,0,m->v,0,m->st)); OK(IDirect3DDevice9_SetStreamSource(d,1,cao,0,4)); OK(IDirect3DDevice9_SetIndices(d,m->i));
            for(DWORD j=0;j<m->ns;j++) { const CSub *s=m->s+j; hit(0,0,s->first,s->nv,3*s->face,s->nf,0); cextra++; } }
        RS(COLORWRITEENABLE,15); OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds)); }
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0xff9fb4cc,1,0));
    camera(I,eye,ccam+3,ccam+6,ccam+9); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[0])); attach(&cground); OK(IDirect3DDevice9_SetStreamSource(d,1,cao,0,4)); { CSub g={0,0,0,0,{0x11111111,0x55b92664,0,0},{cflat,cstone}}; material(&g,0,&two); hit(0,0,0,cground.nv,0,cground.nt,check); }
    if(rigAt) { camera(rigW,eye,ccam+3,ccam+6,ccam+9); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[0])); attach(&rig); OK(IDirect3DDevice9_SetStreamSource(d,1,cao,0,4)); CSub g={0,0,0,0,{0x11111111,0x22222222,0,0},{cflat,cgrey}}; material(&g,0,&two); hit(0,0,0,rig.nv,0,rig.nt,check); }
    for(UINT i=0;i<cn;i++) { const CMesh *m=cm+ci[i].m; const float *w=ci[i].w; if(rigAt || !seen(m,w,eye,0)) continue; float x=w[3]-eye[0],y=w[7]-eye[1]; int fade=cblend && (i&1) && x*x+y*y>144;
        camera(w,eye,ccam+3,ccam+6,ccam+9); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[m->st==24])); OK(IDirect3DDevice9_SetStreamSource(d,0,m->v,0,m->st)); OK(IDirect3DDevice9_SetIndices(d,m->i));
        if(fade) { RS(ALPHABLENDENABLE,TRUE); RS(SRCBLEND,D3DBLEND_BLENDFACTOR); RS(DESTBLEND,D3DBLEND_INVBLENDFACTOR); RS(BLENDFACTOR,cblend); }
        for(DWORD j=0;j<m->ns;j++) { const CSub *s=m->s+j; material(s,m->st==24,&two); if(cforeign && !two && cdraws%cforeign==0) OK(IDirect3DDevice9_SetVertexShader(d,cfvs[m->st==24])); hit(0,0,s->first,s->nv,3*s->face,s->nf,check); cdraws++; }
        if(fade) RS(ALPHABLENDENABLE,FALSE); }
    RS(ZWRITEENABLE,FALSE); attach(&cground); OK(IDirect3DDevice9_SetVertexDeclaration(d,cdecl_[0])); OK(IDirect3DDevice9_SetPixelShader(d,tail)); hit(0,0,0,3,3*cground.nt-3,1,check); RS(ZWRITEENABLE,TRUE);
    if(cresolve) { if(timed_>=0) IDirect3DQuery9_Issue(postQ[0][timed_],D3DISSUE_END); OK(IDirect3DDevice9_StretchRect(d,rt,NULL,cpost,NULL,D3DTEXF_NONE)); if(timed_>=0) IDirect3DQuery9_Issue(postQ[1][timed_],D3DISSUE_END); }     /* here the module adds corner shadows, light and sharpness */
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&hz); if(!warm && ccn<4096) ccpu[ccn++]=1e6*(double)(b.QuadPart-a.QuadPart)/(double)hz.QuadPart;
}
static int ordered(const void *a,const void *b) { double x=*(const double*)a,y=*(const double*)b; return (x>y)-(x<y); }
static void city(DWORD blend,int warm) {
    FILE *f=fopen(clip_?"street-lip.bin":"street.bin","rb"); REQUIRE(f); fseek(f,0,SEEK_END); long n=ftell(f); rewind(f); BYTE *q=malloc(n),*q0=q; REQUIRE(q && fread(q,1,n,f)==(size_t)n); fclose(f);
    const DWORD *h=(DWORD*)q; REQUIRE(h[0]==0x31545453); DWORD nm=h[1],nk=h[3]; cbase=q0; cmeshes=nm; cn=h[2]; ccam=(float*)(h+4); if(strchr(__argv[2]+4,'t')) {      /* t: the corner with the street props instead */
        float *c=(float*)(h+4),at[3]={-495.22f,-543.24f,.45f},l=0; c[0]=-496.97f; c[1]=-546.27f; c[2]=1.8f; for(int i=0;i<3;i++) { c[9+i]=at[i]-c[i]; l+=c[9+i]*c[9+i]; } l=sqrtf(l); for(int i=0;i<3;i++) c[9+i]/=l;
        l=sqrtf(c[9]*c[9]+c[10]*c[10]); c[3]=c[10]/l; c[4]=-c[9]/l; c[5]=0; c[6]=c[4]*c[11]-c[5]*c[10]; c[7]=c[5]*c[9]-c[3]*c[11]; c[8]=c[3]*c[10]-c[4]*c[9]; }
    q+=64; const DWORD *k=(DWORD*)q; q+=4*nk; ci=(CInst*)q; q+=sizeof(CInst)*cn;
    IDirect3DTexture9 **t=calloc(nk,sizeof *t); cm=calloc(nm,sizeof *cm); REQUIRE(t && cm); for(DWORD i=0;i<nk;i++) { t[i]=map_(k[i]); REQUIRE(t[i]); if(k[i]==0x55b92664) cstone=t[i]; } cflat=solid(0xff8080ff,D3DFMT_A8R8G8B8,4); remember(cflat,0x11111111);
    static D3DVERTEXELEMENT9 el[2][8]={{{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},{0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},{1,0,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()},
        {{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},{0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,16,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},{0,20,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},{1,0,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()}};
    for(int i=0;i<2;i++) OK(IDirect3DDevice9_CreateVertexDeclaration(d,el[i],&cdecl_[i])); void *p; UINT verts=0,tris=0,most=0;
    for(DWORD i=0;i<nm;i++) { const DWORD *e=(DWORD*)q; CMesh *m=cm+i; UINT vb=e[0]*e[1],ib=6*e[2]; m->st=e[0]; m->ns=e[3]; if(e[1]>most) most=e[1]; q+=16; verts+=e[1]; tris+=e[2];
        OK(IDirect3DDevice9_CreateVertexBuffer(d,vb,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&m->v,NULL)); OK(IDirect3DVertexBuffer9_Lock(m->v,0,0,&p,0)); memcpy(p,q,vb); { float lo[3]={9e9f,9e9f,9e9f},hi[3]={-9e9f,-9e9f,-9e9f}; for(DWORD a=0;a<e[1];a++) { const SHORT *g=(SHORT*)(q+a*e[0]); for(int c=0;c<3;c++) { float x=g[c]*abs(g[3])*3.81481368e-6f; if(x<lo[c]) lo[c]=x; if(x>hi[c]) hi[c]=x; } } m->r=0; for(int c=0;c<3;c++) { m->c[c]=(lo[c]+hi[c])/2; m->r+=(hi[c]-lo[c])*(hi[c]-lo[c])/4; } m->r=sqrtf(m->r); }
        OK(IDirect3DVertexBuffer9_Unlock(m->v)); q+=vb;
        OK(IDirect3DDevice9_CreateIndexBuffer(d,ib,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_MANAGED,&m->i,NULL)); OK(IDirect3DIndexBuffer9_Lock(m->i,0,0,&p,0)); memcpy(p,q,ib); OK(IDirect3DIndexBuffer9_Unlock(m->i)); q+=ib+(-(vb+ib)&3);
        m->s=calloc(m->ns+1,sizeof(CSub)); REQUIRE(m->s); for(DWORD j=0;j<m->ns;j++,q+=32) { memcpy(m->s+j,q,32); for(int c=0;c<4;c++) for(DWORD x=0;x<nk;x++) if(m->s[j].k[c]==k[x]) m->s[j].t[c]=t[x]; } }
    REQUIRE(q==q0+n); OK(IDirect3DDevice9_CreateVertexBuffer(d,4*(most>4096?most:4096),D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&cao,NULL)); OK(IDirect3DVertexBuffer9_Lock(cao,0,0,&p,0)); memset(p,255,4*(most>4096?most:4096)); OK(IDirect3DVertexBuffer9_Unlock(cao));
    { enum { G=11 }; static Vertex v[4*G*G]; static WORD x[6*G*G+3]; int c=0; float o[3]={ccam[0],ccam[1],0};      /* paving: tiles of 20 m, a repeat every 2.5 m */
      static const WORD Q4[6]={0,1,2,0,2,3}; for(int a=0;a<G;a++) for(int b=0;b<G;b++,c++) for(int j=0;j<6;j++) { x[6*c+j]=(WORD)(4*c+Q4[j]); if(j<4) { int s=j==1||j==2,u=j>1; v[4*c+j]=(Vertex){{(SHORT)lrintf((o[0]+20*(a+s-5.5f))/(3.81481368e-6f*9000)),(SHORT)lrintf((o[1]+20*(b+u-5.5f))/(3.81481368e-6f*9000)),0,9000},{127,127,254,127},{254,127,127,127},{(SHORT)(16383*s),(SHORT)(16383*u)}}; } }
      cground=mesh(v,4*G*G,x,2*G*G+1); }
    cvs[0]=code("3ca97557.vs",0); cvs[1]=code("4d76bef0.vs",0); cvs[2]=code("f46bd9c9.vs",0); cvs[3]=code("eccbb5a1.vs",0); cps[0]=code("90aab900.ps",1); cps[1]=code("546f0258.ps",1); tail=code("c1463849.ps",1);
    for(int k=0;k<2;k++) {      /* the same picture from a program the module does not know: a number of the unused wind branch differs */
        static DWORD c[1024]; UINT n=sizeof c; int i=0; OK(cvs[k]->lpVtbl->GetFunction(cvs[k],NULL,&n)); REQUIRE(n<=sizeof c); OK(cvs[k]->lpVtbl->GetFunction(cvs[k],c,&n)); while(i<200 && c[i]!=0x40400000) i++; REQUIRE(i<200); c[i]=0x40600000; OK(IDirect3DDevice9_CreateVertexShader(d,c,&cfvs[k])); }
    cellsMake(); IDirect3DTexture9 *shadow=atlas,*white=solid(~0u,D3DFMT_A8R8G8B8,4),*noise=solid(0,D3DFMT_A8R8G8B8,64); OK(IDirect3DDevice9_SetTexture(d,6,(void*)noise)); OK(IDirect3DDevice9_SetTexture(d,12,(void*)white)); OK(IDirect3DDevice9_SetTexture(d,14,(void*)white)); OK(IDirect3DDevice9_SetTexture(d,15,(void*)shadow));
    for(int s=0;s<16;s++) { int plain=s>3; for(int j=0;j<2;j++) OK(IDirect3DDevice9_SetSamplerState(d,s,D3DSAMP_ADDRESSU+j,s==15?D3DTADDRESS_CLAMP:D3DTADDRESS_WRAP)); OK(IDirect3DDevice9_SetSamplerState(d,s,D3DSAMP_MAGFILTER,plain?D3DTEXF_POINT:D3DTEXF_LINEAR)); OK(IDirect3DDevice9_SetSamplerState(d,s,D3DSAMP_MINFILTER,plain?D3DTEXF_POINT:D3DTEXF_ANISOTROPIC)); OK(IDirect3DDevice9_SetSamplerState(d,s,D3DSAMP_MIPFILTER,plain?D3DTEXF_NONE:D3DTEXF_LINEAR)); OK(IDirect3DDevice9_SetSamplerState(d,s,D3DSAMP_MAXANISOTROPY,8)); }
    const struct { int r; float c[4]; } V[]={{18,{0,0,0,0}},{81,{0,1,0,0}},{100,{1,1,1,1}}},P[]={{16,{.62f,.70f,.80f,1}},{17,{15,1/260.f,.45f,0}},{24,{.34f,.37f,.43f,1}},{25,{.34f,.37f,.43f,1}},{26,{.34f,.37f,.43f,1}},{27,{.34f,.37f,.43f,1}},{28,{.46f,.52f,.62f,1}},{29,{.26f,.24f,.21f,1}},
        {52,{csun[0],csun[1],csun[2],0}},{53,{1.05f,.92f,.74f,0}},{64,{.0022f,.0022f,.0022f,.0022f}},{65,{.9978f,.9978f,.9978f,.9978f}},{74,{0,0,0,0}},{77,{1.3f,1.3f,1.3f,1.3f}},{78,{CS(3)}},{79,{CO(3)}},{80,{CS(2)}},{81,{CO(2)}},{82,{CS(0)}},{84,{CO(0)}},{83,{CS(1)}},{85,{CO(1)}},{86,{16384,4096,0,0}},{87,{0}},{88,{0}},{89,{0,1,0,0}},{115,{0,0,.5f,.5f}},{128,{1,1,1,1}},{129,{5,0,0,0}},{130,{0}},{131,{1,1,1,1}},{132,{1,1,1,1}},{133,{0}}};
    for(UINT i=0;i<sizeof V/sizeof *V;i++) OK(IDirect3DDevice9_SetVertexShaderConstantF(d,V[i].r,V[i].c,1)); for(UINT i=0;i<sizeof P/sizeof *P;i++) OK(IDirect3DDevice9_SetPixelShaderConstantF(d,P[i].r,P[i].c,1)); OK(IDirect3DDevice9_SetVertexShaderConstantF(d,84,cshade[0],3)); { BOOL yes=TRUE; OK(IDirect3DDevice9_SetPixelShaderConstantB(d,15,&yes,1)); for(int i=5;i<7;i++) OK(IDirect3DDevice9_SetSamplerState(d,15,i,D3DTEXF_LINEAR)); }
    RS(CULLMODE,D3DCULL_CW); cblend=blend; cwarm=warm; if(cwalk) { OK(IDirect3DDevice9_CreateRenderTarget(d,1024,1024,D3DFMT_A8R8G8B8,0,0,FALSE,&cnull,NULL)); OK(IDirect3DDevice9_CreateDepthStencilSurface(d,1024,1024,D3DFMT_D24S8,0,0,FALSE,&cdepth,NULL)); } if(cresolve) { OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,0,0,FALSE,&cpost,NULL)); if(!csoak) for(int k=0;k<2;k++) for(int i=0;i<600;i++) OK(IDirect3DDevice9_CreateQuery(d,D3DQUERYTYPE_TIMESTAMP,&postQ[k][i])); } if(csoak) { free(t); return; } memory("before"); loop(warm,drawCity,cresolve?cpost:rt); memory("after");
    qsort(ccpu,ccn,sizeof *ccpu,ordered); fprintf(out,"CITY objects=%u draws=%u extra=%u vertices=%u triangles=%u\nCPU us median=%d low=%d p99=%d worst=%d thread=%d\n",cn,cdraws,cextra,verts,tris,(int)ccpu[ccn/2],(int)ccpu[ccn/10],(int)ccpu[99*ccn/100],(int)ccpu[ccn-1],(int)((cthread1-cthread0)/(ccn-1)));
}
