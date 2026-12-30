/* Two-layer relief, window details and street props on a real D3D9 device, 4x MSAA as in the game.
   Synthetic geometry in WRITEONLY managed buffers, the game's own shader pairs. Every layer draw marks the
   stencil (ALWAYS/REPLACE), so the count of marked pixels proves it reached the target. argv: 0 or 1, stencil. */
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#ifdef ATTACH
#define NAME "attach"
#else
#define NAME "layers"
#endif
#ifndef FRAME
#define FRAME 1280, H=720
#endif
enum { W=FRAME };
typedef struct { SHORT p[4]; BYTE n[4],t[4]; SHORT uv[2]; } Vertex;
typedef struct { IDirect3DVertexBuffer9 *v,*ao; IDirect3DIndexBuffer9 *i; UINT nv,nt; } Mesh;
typedef int (*Layer)(IDirect3DDevice9*,int,int,UINT,UINT,void*,void(*)(const char*,...));
static IDirect3DDevice9 *d; static FILE *out; static int line_,useStencil; static Layer layer;
static IDirect3DSurface9 *rt,*ds; static IDirect3DTexture9 *tex[4]; static DWORD keys[4];
#define OK(c) do { HRESULT h_=(c); if(FAILED(h_)) { fprintf(out,"FAIL line=%d hr=%08lx %s\n",__LINE__,(DWORD)h_,#c); exit(3); } } while(0)
#define REQUIRE(c) do { if(!(c)) { fprintf(out,"FAIL line=%d %s\n",__LINE__,#c); exit(2); } } while(0)
#define RS(s,v) OK(IDirect3DDevice9_SetRenderState(d,D3DRS_##s,v))
static DWORD WINAPI key(void *t) { for(int i=0;i<4;i++) if(t && t==(void*)tex[i]) return keys[i]; return 0; }
static void logger(const char *f,...) { va_list a; va_start(a,f); vprintf(f,a); va_end(a); puts(""); fflush(stdout); }

/* Everything a layer could disturb. Objects are compared by pointer. */
typedef struct {
    float vc[256][4],pc[224][4]; int vi[16][4],pi[16][4]; BOOL vb[16],pb[16];
    DWORD rs[210],ss[16][14]; void *t[16],*s[4],*ib,*decl,*vs,*ps,*rt,*ds; UINT so[4],st[4],fq[4]; D3DVIEWPORT9 vp; RECT sc;
} State;
#define KEEP(field,call) do { IUnknown *o_=NULL; call; field=o_; if(o_) IUnknown_Release(o_); } while(0)
static void state(State *s) {
    memset(s,0,sizeof *s);
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,0,s->vc[0],256)); OK(IDirect3DDevice9_GetPixelShaderConstantF(d,0,s->pc[0],224));
    OK(IDirect3DDevice9_GetVertexShaderConstantI(d,0,s->vi[0],16)); OK(IDirect3DDevice9_GetPixelShaderConstantI(d,0,s->pi[0],16));
    OK(IDirect3DDevice9_GetVertexShaderConstantB(d,0,s->vb,16)); OK(IDirect3DDevice9_GetPixelShaderConstantB(d,0,s->pb,16));
    for(int i=7;i<210;i++) if(FAILED(IDirect3DDevice9_GetRenderState(d,i,&s->rs[i]))) s->rs[i]=0;
    for(int i=0;i<16;i++) {
        for(int j=1;j<14;j++) OK(IDirect3DDevice9_GetSamplerState(d,i,j,&s->ss[i][j]));
        KEEP(s->t[i],OK(IDirect3DDevice9_GetTexture(d,i,(void*)&o_)));
    }
    for(int i=0;i<4;i++) { KEEP(s->s[i],OK(IDirect3DDevice9_GetStreamSource(d,i,(void*)&o_,&s->so[i],&s->st[i]))); OK(IDirect3DDevice9_GetStreamSourceFreq(d,i,&s->fq[i])); }
    KEEP(s->ib,OK(IDirect3DDevice9_GetIndices(d,(void*)&o_))); KEEP(s->decl,OK(IDirect3DDevice9_GetVertexDeclaration(d,(void*)&o_)));
    KEEP(s->vs,OK(IDirect3DDevice9_GetVertexShader(d,(void*)&o_))); KEEP(s->ps,OK(IDirect3DDevice9_GetPixelShader(d,(void*)&o_)));
    KEEP(s->rt,OK(IDirect3DDevice9_GetRenderTarget(d,0,(void*)&o_))); KEEP(s->ds,if(FAILED(IDirect3DDevice9_GetDepthStencilSurface(d,(void*)&o_))) o_=NULL);
    OK(IDirect3DDevice9_GetViewport(d,&s->vp)); OK(IDirect3DDevice9_GetScissorRect(d,&s->sc));
}
static State before,after; static int compared; static int marked(DWORD);
#define SAME(f) if(memcmp(&before.f,&after.f,sizeof before.f)) { fprintf(out,"FAIL what=%d state not restored: %s\n",what,#f); exit(4); }
static int call(int what,int fr,const Mesh *m) {
    state(&before);
    int r=layer(d,what,fr,m->nv,m->nt,key,logger);
    state(&after);
    SAME(vc) SAME(pc) SAME(vi) SAME(pi) SAME(vb) SAME(pb) SAME(rs) SAME(ss) SAME(t) SAME(s) SAME(so) SAME(st) SAME(fq)
    SAME(ib) SAME(decl) SAME(vs) SAME(ps) SAME(rt) SAME(ds) SAME(vp) SAME(sc)
    compared++;
    if(r<0) { fprintf(out,"FAIL what=%d frame=%d layer error\n",what,fr); exit(5); }
    return r;
}
/* Pixels whose stencil equals ref, resolved from 4x. State is saved by a block. */
#ifdef ATTACH
static void begin(void); static void attach(const Mesh*); static void textures(DWORD,DWORD,DWORD,DWORD);
/* The shipped DLL: every draw and Present goes through its hooks. Its counters are in the log.
   Changed state is reported per field, not fatal: some hooks replace state on purpose. */
static void run(const char *name,const Mesh *m,int n,int street,int frames) {
    int bad[8]={0},px=0;
    for(int f=1;f<=frames;f++) {
        MSG g; while(PeekMessageA(&g,NULL,0,0,PM_REMOVE)) DispatchMessageA(&g);
        begin();
        for(int i=0;i<n;i++) {
            if(street) textures(0x11111111,i?0x22222222:0x55b92664,0,0);
            if(useStencil) RS(STENCILREF,1);
            attach(m+i); state(&before);
            OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,m[i].nv,0,m[i].nt));
            state(&after); compared++;
            #define DIFF(k,f) bad[k]+=memcmp(&before.f,&after.f,sizeof before.f)!=0
            DIFF(0,vc); DIFF(1,pc); DIFF(2,rs); DIFF(3,ss); DIFF(4,t); DIFF(5,vs); DIFF(6,ps);
            bad[7]+=before.ib!=after.ib || before.decl!=after.decl || before.rt!=after.rt || before.ds!=after.ds || memcmp(before.s,after.s,sizeof before.s);
        }
        OK(IDirect3DDevice9_EndScene(d));
        if(f==frames && useStencil) px=marked(1);
        OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL));
        OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds));
    }
    fprintf(out,"MODULE %s frames=%d pixels=%d changed vc=%d pc=%d rs=%d ss=%d tex=%d vs=%d ps=%d bindings=%d\n",name,frames,px,bad[0],bad[1],bad[2],bad[3],bad[4],bad[5],bad[6],bad[7]);
}
#endif
static int marked(DWORD ref) {
    static const struct { float p[4]; DWORD c; } q[4]={{{0,0,0,1},~0u},{{W,0,0,1},~0u},{{0,H,0,1},~0u},{{W,H,0,1},~0u}};
    IDirect3DStateBlock9 *keep; IDirect3DSurface9 *ms,*one,*sys; D3DLOCKED_RECT l; int n=0;
    OK(IDirect3DDevice9_CreateStateBlock(d,D3DSBT_ALL,&keep));
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_4_SAMPLES,0,FALSE,&ms,NULL));
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,0,0,FALSE,&one,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&sys,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,ms)); OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,0,1,0));
    RS(ZENABLE,FALSE); RS(ZWRITEENABLE,FALSE); RS(CULLMODE,D3DCULL_NONE); RS(STENCILENABLE,TRUE); RS(STENCILFUNC,D3DCMP_EQUAL); RS(STENCILREF,ref);
    RS(STENCILPASS,D3DSTENCILOP_KEEP); RS(LIGHTING,FALSE);
    for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,i,NULL));
    OK(IDirect3DDevice9_SetVertexShader(d,NULL)); OK(IDirect3DDevice9_SetPixelShader(d,NULL)); OK(IDirect3DDevice9_SetFVF(d,D3DFVF_XYZRHW|D3DFVF_DIFFUSE));
    OK(IDirect3DDevice9_BeginScene(d)); OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,q,sizeof *q)); OK(IDirect3DDevice9_EndScene(d));
    OK(IDirect3DDevice9_StretchRect(d,ms,NULL,one,NULL,D3DTEXF_NONE)); OK(IDirect3DDevice9_GetRenderTargetData(d,one,sys));
    OK(IDirect3DSurface9_LockRect(sys,&l,NULL,D3DLOCK_READONLY));
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) n+=(((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]&255)>127;
    OK(IDirect3DSurface9_UnlockRect(sys));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DStateBlock9_Apply(keep)); IDirect3DStateBlock9_Release(keep);
    IDirect3DSurface9_Release(ms); IDirect3DSurface9_Release(one); IDirect3DSurface9_Release(sys);
    return n;
}
static void ref(DWORD v) { if(useStencil) RS(STENCILREF,v); }
static Mesh mesh(const Vertex *v,UINT nv,const WORD *ix,UINT nt) {
    Mesh m={0}; void *p; m.nv=nv; m.nt=nt;
    OK(IDirect3DDevice9_CreateVertexBuffer(d,nv*20,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&m.v,NULL));
    OK(IDirect3DVertexBuffer9_Lock(m.v,0,0,&p,0)); memcpy(p,v,nv*20); OK(IDirect3DVertexBuffer9_Unlock(m.v));
    OK(IDirect3DDevice9_CreateVertexBuffer(d,nv*8,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&m.ao,NULL));
    OK(IDirect3DVertexBuffer9_Lock(m.ao,0,0,&p,0)); memset(p,255,nv*8); OK(IDirect3DVertexBuffer9_Unlock(m.ao));
    OK(IDirect3DDevice9_CreateIndexBuffer(d,nt*6,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_MANAGED,&m.i,NULL));
    OK(IDirect3DIndexBuffer9_Lock(m.i,0,0,&p,0)); memcpy(p,ix,nt*6); OK(IDirect3DIndexBuffer9_Unlock(m.i));
    return m;
}
static void drop(Mesh *m) { IDirect3DVertexBuffer9_Release(m->v); IDirect3DVertexBuffer9_Release(m->ao); IDirect3DIndexBuffer9_Release(m->i); }
static void attach(const Mesh *m) {
    OK(IDirect3DDevice9_SetStreamSource(d,0,m->v,0,20)); OK(IDirect3DDevice9_SetStreamSource(d,1,m->ao,0,8)); OK(IDirect3DDevice9_SetIndices(d,m->i));
}
static void draw(const Mesh *m) { attach(m); OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,m->nv,0,m->nt)); }
static void *code(const char *name,int pixel) {
    static DWORD c[4096]; FILE *f=fopen(name,"rb"); REQUIRE(f); size_t n=fread(c,4,4096,f); fclose(f); REQUIRE(n>9 && n<4096);
    void *s=NULL; if(pixel) OK(IDirect3DDevice9_CreatePixelShader(d,c,(void*)&s)); else OK(IDirect3DDevice9_CreateVertexShader(d,c,(void*)&s));
    return s;
}
/* View rows for local positions, camera at world eye. right, up, forward are world axes. */
static void camera(const float *w,const float *eye,const float *right,const float *up,const float *fwd) {
    const float f[3]={1,16.f/9,1},*axis[3]={right,up,fwd}; float c[16]={0},le[4]={0,0,0,1},pe[4]={eye[0],eye[1],eye[2],1},len=0;
    for(int k=0;k<3;k++) len+=w[k]*w[k];
    for(int r=0;r<3;r++) for(int k=0;k<3;k++) { c[4*r+3]+=f[r]*axis[r][k]*(w[4*k+3]-eye[k]); for(int j=0;j<3;j++) c[4*r+j]+=f[r]*axis[r][k]*w[4*k+j]; }
    memcpy(c+12,c+8,16); c[11]-=.125f;
    for(int j=0;j<3;j++) for(int k=0;k<3;k++) le[j]+=w[4*k+j]*(eye[k]-w[4*k+3])/len;
    float last[16]; memcpy(last,w,48); last[12]=last[13]=last[14]=0; last[15]=1;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,c,4)); OK(IDirect3DDevice9_SetVertexShaderConstantF(d,8,last,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,12,le,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,12,pe,1));
}
static void begin(void) { OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff122338,1,0)); OK(IDirect3DDevice9_BeginScene(d)); }
static const WORD Q[6]={0,1,2,0,2,3},Qr[6]={0,2,1,0,3,2};
static const float X[3]={1,0,0},Y[3]={0,1,0},Z[3]={0,0,1},I[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static void textures(DWORD a,DWORD b,DWORD c,DWORD e) { DWORD k[4]={a,b,c,e}; memcpy(keys,k,16); for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,i,k[i]?(void*)tex[i]:NULL)); }

/* 17 x 7 wall two metres away. First weight 0: the first layer covers all of it. */
static void layered(const char *vsName,int colored) {
    enum { NX=17,NY=7 }; static Vertex v[(NX+1)*(NY+1)]; static WORD ix[NX*NY*6]; WORD *p=ix; int hits=0,parallax=0,px=0,first=0;
    for(int y=0;y<=NY;y++) for(int x=0;x<=NX;x++) v[y*(NX+1)+x]=(Vertex){{(SHORT)(28672*x/NX-14336),(SHORT)(6144-12288*y/NY),16384,32},{127,127,0,0},{254,127,127,255},{(SHORT)(2048*x/NX),(SHORT)(896*y/NY)}};
    for(int y=0;y<NY;y++) for(int x=0;x<NX;x++) { WORD a=y*(NX+1)+x,b=a+NX+1; *p++=a; *p++=a+1; *p++=b; *p++=b; *p++=a+1; *p++=b+1; }
    Mesh m=mesh(v,(NX+1)*(NY+1),ix,NX*NY*2);
    IDirect3DVertexShader9 *vs=code(vsName,0); IDirect3DPixelShader9 *ps=code("546f0258.ps",1);
    const float eye[3]={0},scale[4]={1,1,1,1},gain[4]={5,0,0,0},bias[4]={0};
    camera(I,eye,X,Y,Z);
    OK(IDirect3DDevice9_SetVertexShader(d,vs)); OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,scale,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,scale,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,129,gain,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,130,bias,1));
    textures(0xf56101c5,0x022b08f8,0x8cf6cf8c,0x41d2a220);
#ifdef ATTACH
    (void)hits; (void)parallax; (void)px; (void)first; (void)colored; run(vsName,&m,1,0,700);
#else
    layer(d,0,0,0,0,key,logger);
    for(int f=1;f<=100;f++) {
        begin(); ref(2); attach(&m);
        int r=call(1,f,&m); if(r==2 && !hits++) first=f; parallax+=r==1;
        OK(IDirect3DDevice9_EndScene(d));
        if(f==100) { REQUIRE(r==2); if(useStencil) px=marked(2); }
    }
    fprintf(out,"LAYERED vs=%s color=%d frames=100 mesh=%d parallax=%d first=%d pixels=%d\n",vsName,colored,hits,parallax,first,px);
    REQUIRE(hits>0 && (!useStencil || px>10000));
#endif
    if(layer) layer(d,5,101,0,0,key,logger);
    drop(&m); IDirect3DVertexShader9_Release(vs); IDirect3DPixelShader9_Release(ps);
}
/* One lattice window with its stone surround, seen from three metres. */
static void house(const char *vsName) {
    const float c[4][4]={{-.98f,1.7f,1579,423},{.98f,1.7f,1971,423},{.98f,3.8f,1971,3},{-.98f,3.8f,1579,3}},eye[3]={0,-3,3};
    Vertex v[4]; int hits=0,px=0,first=0;
    for(int i=0;i<4;i++) v[i]=(Vertex){{(SHORT)lrintf(c[i][0]*8192),0,(SHORT)lrintf(c[i][1]*8192),32},{127,0,127,127},{254,127,127,127},{(SHORT)lrintf(c[i][2]*32767/(2576*16)),(SHORT)lrintf(c[i][3]*32767/(1288*16))}};
    Mesh m=mesh(v,4,Qr,2);
    IDirect3DVertexShader9 *vs=code(vsName,0); IDirect3DPixelShader9 *ps=code("90aab900.ps",1);
    camera(I,eye,X,Z,Y);
    OK(IDirect3DDevice9_SetVertexShader(d,vs)); OK(IDirect3DDevice9_SetPixelShader(d,ps));
    textures(0x11111111,0x469065ea,0,0);
#ifdef ATTACH
    (void)hits; (void)px; (void)first; run(vsName,&m,1,0,700);
#else
    layer(d,0,0,0,0,key,logger);
    for(int f=1;f<=80;f++) {
        begin(); ref(1); draw(&m); ref(2);
        int r=call(2,f,&m); if(r && !hits++) first=f;
        OK(IDirect3DDevice9_EndScene(d));
        if(f==80) { REQUIRE(r==1); if(useStencil) px=marked(2); }
    }
    fprintf(out,"HOUSE vs=%s frames=80 drawn=%d first=%d pixels=%d\n",vsName,hits,first,px);
    REQUIRE(hits>0 && (!useStencil || px>500));
#endif
    if(layer) layer(d,5,81,0,0,key,logger);
    drop(&m); IDirect3DVertexShader9_Release(vs); IDirect3DPixelShader9_Release(ps);
}
/* Street from next/props/test_draw.c: host rotated by 90 degrees and scaled by two. */
static void props(void) {
    const float w[12]={0,-2,0,643, 2,0,0,-300, 0,0,2,6},eye[3]={646,-300,6.7f},back[3]={-1,0,0};
    const float p[2][4][3]={{{639,-320,5},{654,-320,5},{654,-280,5},{639,-280,5}},{{640.5f,-320,4.8f},{640.5f,-280,4.8f},{640.5f,-280,11},{640.5f,-320,11}}};
    Mesh m[2]; int most=0,first=0,px=0,frames=0,last=0;
    for(int i=0;i<2;i++) {
        Vertex v[4];
        for(int k=0;k<4;k++) {
            v[k]=(Vertex){{0,0,0,600},{127,i?0:127,i?127:255,127},{254,127,127,127},{(SHORT)(k==1||k==2?2048:0),(SHORT)(k>1?2048:0)}};
            for(int c=0;c<3;c++) { float q=0; for(int r=0;r<3;r++) q+=w[4*r+c]*(p[i][k][r]-w[4*r+3])/4; v[k].p[c]=(SHORT)lrintf(q/(3.81481e-6f*600)); }
        }
        m[i]=mesh(v,4,Q,2);
    }
    IDirect3DVertexShader9 *vs=code("4d76bef0.vs",0); IDirect3DPixelShader9 *ps=code("90aab900.ps",1);
    camera(w,eye,Y,Z,back);
    OK(IDirect3DDevice9_SetVertexShader(d,vs)); OK(IDirect3DDevice9_SetPixelShader(d,ps));
    RS(CULLMODE,D3DCULL_NONE);
#ifdef ATTACH
    (void)most; (void)first; (void)px; (void)frames; (void)last; run("street",m,2,1,1900);
#else
    layer(d,0,0,0,0,key,logger);
    for(int f=1;f<=1500;f++) {
        begin(); int r=0;
        for(int i=0;i<2;i++) {
            textures(0x11111111,i?0x22222222:0x55b92664,0,0);
            ref(1); draw(&m[i]); call(3,f,&m[i]);
            if(i) { ref(2); r=call(4,f,&m[i]); }
        }
        if(r>most) most=r;
        if(r && !first) first=f;
        frames+=r>0; last=r;
        OK(IDirect3DDevice9_EndScene(d));
        if(f==1500 && useStencil) px=marked(2);
    }
    RS(CULLMODE,D3DCULL_CCW);
    fprintf(out,"PROPS frames=1500 with_props=%d first=%d most=%d last=%d pixels=%d\n",frames,first,most,last,px);
    REQUIRE(last>0 && (!useStencil || px>500));
#endif
    if(layer) layer(d,5,1501,0,0,key,logger);
    for(int i=0;i<2;i++) drop(&m[i]);
    IDirect3DVertexShader9_Release(vs); IDirect3DPixelShader9_Release(ps);
}
int main(int argc,char **argv) {
    if(argc!=2) return 1;
    useStencil=atoi(argv[1]);
    char name[32]; snprintf(name,sizeof name,NAME "-%d.txt",useStencil);
    out=fopen(name,"wb"); if(!out) return 1; setbuf(out,NULL); (void)line_;
    HWND h=CreateWindowExA(0,"STATIC","Layers D3D9",WS_POPUP|WS_VISIBLE,0,0,W,H,NULL,NULL,GetModuleHandleA(NULL),NULL);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION); REQUIRE(h && api);
    D3DPRESENT_PARAMETERS pp={0}; pp.BackBufferWidth=W; pp.BackBufferHeight=H; pp.BackBufferFormat=D3DFMT_A8R8G8B8; pp.BackBufferCount=1;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h; pp.Windowed=TRUE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d));
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_4_SAMPLES,0,FALSE,&rt,NULL));
    OK(IDirect3DDevice9_CreateDepthStencilSurface(d,W,H,D3DFMT_D24S8,D3DMULTISAMPLE_4_SAMPLES,0,FALSE,&ds,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds));
    static const D3DVERTEXELEMENT9 el[]={{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
        {1,0,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},{1,4,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    IDirect3DVertexDeclaration9 *decl; OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&decl)); OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    for(int i=0;i<4;i++) {
        D3DLOCKED_RECT l; OK(IDirect3DDevice9_CreateTexture(d,4,4,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex[i],NULL));
        OK(IDirect3DTexture9_LockRect(tex[i],0,&l,NULL,0)); for(int y=0;y<4;y++) memset((BYTE*)l.pBits+y*l.Pitch,128,16); OK(IDirect3DTexture9_UnlockRect(tex[i],0));
    }
    /* Distinct values in every constant, so a lost register cannot pass unnoticed. */
    for(int i=0;i<256;i++) { float c[4]={.01f*i,.001f*i,.5f,1}; if(i>12) OK(IDirect3DDevice9_SetVertexShaderConstantF(d,i,c,1)); if(i<224) OK(IDirect3DDevice9_SetPixelShaderConstantF(d,i,c,1)); }
    BOOL off=FALSE; OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    RS(ZENABLE,D3DZB_TRUE); RS(ZWRITEENABLE,TRUE); RS(ZFUNC,D3DCMP_LESSEQUAL); RS(ALPHATESTENABLE,FALSE); RS(ALPHABLENDENABLE,FALSE); RS(CULLMODE,D3DCULL_CCW);
    if(useStencil) { RS(STENCILENABLE,TRUE); RS(STENCILFUNC,D3DCMP_ALWAYS); RS(STENCILFAIL,D3DSTENCILOP_KEEP); RS(STENCILZFAIL,D3DSTENCILOP_KEEP); RS(STENCILPASS,D3DSTENCILOP_REPLACE); }
#ifdef ATTACH
    HMODULE mod=LoadLibraryA(".\\gfx_roma01.dll"); REQUIRE(mod);
    union { FARPROC p; void (WINAPI *f)(IDirect3DDevice9*,void*,void*); } u; u.p=GetProcAddress(mod,"Attach"); REQUIRE(u.p);
    void *hook=d->lpVtbl->DrawIndexedPrimitive; u.f(d,key,logger); REQUIRE(hook!=(void*)d->lpVtbl->DrawIndexedPrimitive);
    fprintf(out,"ATTACHED\n"); (void)call; (void)draw;
#else
    HMODULE mod=LoadLibraryA(".\\gfx_lab.dll"); REQUIRE(mod);
    union { FARPROC p; Layer f; } u; u.p=GetProcAddress(mod,"TestLayer"); REQUIRE(u.p); layer=u.f;
#endif
    layered("eccbb5a1.vs",1); layered("f46bd9c9.vs",0);
    if(0) house("");     /* a bare pane is refused since Rome 03: rome.exe draws whole houses */
    props();
    fprintf(out,"RESTORED calls=%d\nPASS\n",compared);
    return 0;
}
