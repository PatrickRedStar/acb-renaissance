/* The new layers of Rome 03 in the shipped module, through Attach: one scene, one module, chosen switches off.
   rome.exe TAG SCENE MODULE [ACB_X-ACB_Y]. Writes rome-TAG.txt and the last frame as rome-TAG.ppm. */
#define ATTACH
#ifndef FRAME
#define FRAME 1920, H=1080
#endif
#define main layers_main
#include "layers_gpu.c"
#undef main
#include "rome_vs.h"        /* clip-space quad with a texture coordinate */
#include "banktext_map.h"   /* btG and btS of the layer under test */
static const char *tag; static int bad[9]; static IDirect3DTexture9 *extra[4]; static DWORD extraKey[4];
static IDirect3DSurface9 *one; static void (*sky)(float);
static DWORD WINAPI key2(void *t) { for(int i=0;i<4;i++) if(t && t==(void*)extra[i]) return extraKey[i]; return key(t); }
static int timed_=-1;
static void hit(const Mesh *m,UINT base_,UINT mi,UINT nv,UINT s,UINT n,int check) {
    if(check) state(&before);
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,base_,mi,nv,s,n)); (void)m;
    if(!check) return;
    state(&after); compared++;
    if(memcmp(before.pc,after.pc,sizeof before.pc)) for(int i=0,k=0;i<224 && k<6;i++) if(memcmp(before.pc[i],after.pc[i],16)) { k++; fprintf(out,"LEAK frame=%d first=%u ps c%d %g %g %g %g -> %g %g %g %g\n",timed_,s,i,before.pc[i][0],before.pc[i][1],before.pc[i][2],before.pc[i][3],after.pc[i][0],after.pc[i][1],after.pc[i][2],after.pc[i][3]); }
    DIFF(0,vc); DIFF(1,pc); DIFF(2,rs); DIFF(3,ss); DIFF(4,t); DIFF(5,vs); DIFF(6,ps); DIFF(8,vb);
    bad[7]+=before.ib!=after.ib || before.decl!=after.decl || before.rt!=after.rt || before.ds!=after.ds || memcmp(before.s,after.s,sizeof before.s) || memcmp(&before.vp,&after.vp,sizeof before.vp) || memcmp(&before.sc,&after.sc,sizeof before.sc);
}
static void after_(void) { state(&after); compared++; DIFF(0,vc); DIFF(1,pc); DIFF(2,rs); DIFF(3,ss); DIFF(4,t); DIFF(5,vs); DIFF(6,ps); DIFF(8,vb); bad[7]+=before.ib!=after.ib || before.decl!=after.decl || before.rt!=after.rt || before.ds!=after.ds || memcmp(before.s,after.s,sizeof before.s); }
static void save(IDirect3DSurface9 *src) {
    IDirect3DSurface9 *sys; D3DLOCKED_RECT l; char name[80]; unsigned h=2166136261u; static BYTE row[W*3];
    OK(IDirect3DDevice9_StretchRect(d,src,NULL,one,NULL,D3DTEXF_NONE));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&sys,NULL)); OK(IDirect3DDevice9_GetRenderTargetData(d,one,sys));
    snprintf(name,sizeof name,"rome-%s.ppm",tag); FILE *f=fopen(name,"wb"); REQUIRE(f); fprintf(f,"P6\n%d %d\n255\n",W,H);
    OK(IDirect3DSurface9_LockRect(sys,&l,NULL,D3DLOCK_READONLY));
    for(int y=0;y<H;y++) { const DWORD *p=(void*)((BYTE*)l.pBits+y*l.Pitch); for(int x=0;x<W;x++) { for(int k=0;k<3;k++) row[3*x+k]=(BYTE)(p[x]>>(16-8*k)); h=(h^(p[x]&0xffffff))*16777619u; } fwrite(row,1,sizeof row,f); }
    fclose(f); IDirect3DSurface9_UnlockRect(sys); IDirect3DSurface9_Release(sys); fprintf(out,"IMAGE %08x\n",h);
}
/* f in the city scene: read every frame back and report brightness jumps between neighbours (flicker, black frames). Times are worthless then. */
static void watch(IDirect3DSurface9 *src,int f) {
    static IDirect3DSurface9 *one,*sys; static BYTE *old; static int seen; D3DLOCKED_RECT l; UINT64 sum=0; UINT big=0;
    if(!one) { OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&one,NULL)); OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,W,H,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&sys,NULL)); old=calloc(W,H); REQUIRE(old); }
    OK(IDirect3DDevice9_StretchRect(d,src,NULL,one,NULL,D3DTEXF_NONE)); OK(IDirect3DDevice9_GetRenderTargetData(d,one,sys)); OK(IDirect3DSurface9_LockRect(sys,&l,NULL,D3DLOCK_READONLY));
    for(int y=0;y<H;y++) { const BYTE *p=(BYTE*)l.pBits+y*l.Pitch; BYTE *o=old+y*W; for(int x=0;x<W;x++,p+=4) { int g=(p[0]+2*p[1]+p[2])>>2,e=g-o[x]; sum+=g; big+=e>16||e<-16; o[x]=(BYTE)g; } }
    IDirect3DSurface9_UnlockRect(sys); float mean=(float)((double)sum/(W*H)); static float last; int bad=f>1 && (fabsf(mean-last)>.5f || big>W*H/2000);
    if(f<4 || f%100==0 || (bad && seen++<40)) fprintf(out,"WATCH frame=%d mean=%.2f changed=%u%s\n",f,mean,big,bad?" JUMP":""); last=mean;
}
static int order(const void *a,const void *b) { float x=*(const float*)a,y=*(const float*)b; return (x>y)-(x<y); }
static IDirect3DSurface9 *fill[2]; static IDirect3DQuery9 *postQ[2][600];     /* fill: work queued before a timed frame, so that the GPU never waits for this process */
/* warm frames with state checks, one frame counted by an occlusion query and saved, then timed frames. */
static void loop(int warm,void (*scene)(int),IDirect3DSurface9 *target) {
    enum { N=600 }; static IDirect3DQuery9 *q[N][2]; IDirect3DQuery9 *oc,*dj,*fq; DWORD samples=0; UINT64 t[2],hz=0; BOOL dis=TRUE; static float ms[N]; int n=0;
    OK(IDirect3DDevice9_CreateQuery(d,D3DQUERYTYPE_OCCLUSION,&oc)); OK(IDirect3DDevice9_CreateQuery(d,D3DQUERYTYPE_TIMESTAMPDISJOINT,&dj)); OK(IDirect3DDevice9_CreateQuery(d,D3DQUERYTYPE_TIMESTAMPFREQ,&fq));
    for(int i=0;i<N;i++) for(int k=0;k<2;k++) OK(IDirect3DDevice9_CreateQuery(d,D3DQUERYTYPE_TIMESTAMP,&q[i][k]));
    for(int f=1;f<=warm+N;f++) {
        MSG g; while(PeekMessageA(&g,NULL,0,0,PM_REMOVE)) DispatchMessageA(&g);
        int i=f-warm-1; if(sky) sky(0);
        if(!i) { IDirect3DQuery9_Issue(dj,D3DISSUE_BEGIN); IDirect3DQuery9_Issue(fq,D3DISSUE_END); }
        if(i>=0 && fill[0]) for(int k=0;k<48;k++) OK(IDirect3DDevice9_StretchRect(d,fill[k&1],NULL,fill[!(k&1)],NULL,D3DTEXF_LINEAR));
        timed_=i; begin(); if(i>=0) IDirect3DQuery9_Issue(q[i][0],D3DISSUE_END);
        if(f==warm) IDirect3DQuery9_Issue(oc,D3DISSUE_BEGIN);
        scene(i<0);
        if(f==warm) IDirect3DQuery9_Issue(oc,D3DISSUE_END);
        if(i>=0) IDirect3DQuery9_Issue(q[i][1],D3DISSUE_END);
        OK(IDirect3DDevice9_EndScene(d)); if(strstr(__argv[2],"rf")) watch(target,f); if(f==warm) save(target);
        OK(IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL)); OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds));
    }
    IDirect3DQuery9_Issue(dj,D3DISSUE_END);
#define GET(q_,v) do { HRESULT h_; while((h_=IDirect3DQuery9_GetData(q_,&v,sizeof v,D3DGETDATA_FLUSH))==S_FALSE) Sleep(1); OK(h_); } while(0)
    GET(oc,samples); GET(fq,hz); GET(dj,dis); for(int i=0;i<N;i++) { GET(q[i][0],t[0]); GET(q[i][1],t[1]); ms[n++]=(float)(1000.*(double)(t[1]-t[0])/(double)hz); }
    qsort(ms,n,4,order);
    if(postQ[0][0]) { static float p[N]; for(int i=0;i<N;i++) { GET(postQ[0][i],t[0]); GET(postQ[1][i],t[1]); p[i]=(float)(1000.*(double)(t[1]-t[0])/(double)hz); } qsort(p,N,4,order); fprintf(out,"POST us median=%d low=%d high=%d\n",(int)(1000*p[N/2]),(int)(1000*p[N/10]),(int)(1000*p[9*N/10])); }
    fprintf(out,"SAMPLES %lu\nGPU us median=%d low=%d high=%d disjoint=%d\n",samples,(int)(1000*ms[n/2]),(int)(1000*ms[n/10]),(int)(1000*ms[9*n/10]),dis);
}
/* ---- walls: 7 x 3 m, four metres away, z up. First layer on the left, second on the right. ---- */
static Mesh M[3]; static UINT part[4][5]; static int parts; static DWORD pairs[4][4]; static IDirect3DPixelShader9 *tail; static int single;
static void drawParts(int check) { for(int i=0;i<parts;i++) { textures(pairs[i][0],pairs[i][1],pairs[i][2],pairs[i][3]); hit(0,part[i][0],part[i][1],part[i][2],part[i][3],part[i][4],check); } }
static void colours(void) {     /* so that brick and plaster differ: a texture of its own for each of the four stages */
    static const DWORD c[4]={0xff8080ff,0xff8080ff,0xffb09878,0xffe8d8b0}; int m=single;
    for(int i=0;i<4;i++) { D3DLOCKED_RECT l; OK(IDirect3DTexture9_LockRect(tex[i],0,&l,NULL,0)); for(int y=0;y<4;y++) for(int x=0;x<4;x++) ((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]=m && i==1 ? c[3] : c[i]; OK(IDirect3DTexture9_UnlockRect(tex[i],0)); } }
static void wallScene(int one_) {
    enum { NX=17,NY=7 }; static Vertex v[(NX+1)*(NY+1)]; static WORD ix[NX*NY*6]; WORD *p=ix; single=one_;
    for(int y=0;y<=NY;y++) for(int x=0;x<=NX;x++) { float s=(float)x/NX; v[y*(NX+1)+x]=(Vertex){{(SHORT)(28672*x/NX-14336),0,(SHORT)(12288*y/NY),64},{127,0,127,(BYTE)(s<.5f?80:s>.65f?160:106+290*(s-.5f)) /* the share is 6*W-2.5 */},{254,127,127,255},{(SHORT)(4096*x/NX),(SHORT)(-1792*y/NY)}}; }
    for(int y=0;y<NY;y++) for(int x=0;x<NX;x++) { WORD a=y*(NX+1)+x,b=a+NX+1; *p++=a; *p++=b+1; *p++=a+1; *p++=a; *p++=b; *p++=b+1; }
    M[0]=mesh(v,(NX+1)*(NY+1),ix,NX*NY*2); attach(M); colours();
    const float w[12]={1,0,0,37.3f,0,1,0,12.1f,0,0,1,3},eye[3]={37.3f,8.1f,4.5f},scale[4]={1,1,1,1},gain[4]={5,0,0,0},bias[4]={0};
    camera(w,eye,X,Z,Y);
    OK(IDirect3DDevice9_SetVertexShader(d,code(one_?"4d76bef0.vs":"eccbb5a1.vs",0))); OK(IDirect3DDevice9_SetPixelShader(d,code(one_?"90aab900.ps":"546f0258.ps",1)));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,scale,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,scale,1));
    if(!one_) { OK(IDirect3DDevice9_SetPixelShaderConstantF(d,129,gain,1)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,130,bias,1)); }
    static const DWORD k[2][4]={{0xf56101c5,0x022b08f8,0x8cf6cf8c,0x570fea68},{0x022b08f8,0x570fea68,0,0}};
    parts=1; memcpy(pairs[0],k[one_],16); UINT q[5]={0,0,M[0].nv,0,M[0].nt}; memcpy(part[0],q,20); loop(500,drawParts,rt);
}
/* ---- a house of glass, arch and wall; copies: the same one in the middle of shared buffers ---- */
static Vertex hv[600]; static WORD hx[900]; static int nv_,nf_;
static void quad(float x0,float x1,float z0,float z1,float y,float u0,float v0,float u1,float v1) {
    static const WORD Qh[6]={0,1,2,0,2,3}; const float k=1.f/4096;   /* the game's houses start with the face 0 1 2 */
    for(int i=0;i<6;i++) hx[3*nf_+i]=(WORD)(nv_+Qh[i]);
    for(int i=0;i<4;i++) { int s=i>1,t=i==1||i==2; float u=s?u1:u0,w=t?v1:v0; hv[nv_++]=(Vertex){{(SHORT)lrintf((s?x1:x0)/k),(SHORT)lrintf(y/k),(SHORT)lrintf((t?z1:z0)/k),64},{127,0,127,127},{254,127,127,127},{(SHORT)lrintf(u*32767/(2576*16)),(SHORT)lrintf(w*32767/(1288*16))}}; }
    nf_+=2;
}
static void housing(int plain,int shared) {
    const float m=2576.f/2048; UINT glass;
    if(plain) for(int i=0;i<2;i++) quad(-.6f+.75f*i,-.15f+.75f*i,2,3.2f,0,m*1405,m*180,m*1545,m*370);
    else { quad(-.5f,.5f,2,3.4f,0,1590,500,1960,1040); for(int i=0;i<5;i++) { float x=.5f*sqrtf(1-(i+1)*(i+1)/36.f); quad(-x,x,3.4f+.08f*i,3.48f+.08f*i,0,1400,1240,1500,1280); } }
    glass=nf_; quad(-3,3,0,5,.02f,1400,1240,1500,1280); if(plain) quad(-.15f,.15f,1.9f,3.3f,-.1f,1400,1240,1500,1280);
    int n=nv_,f=nf_,at=shared?1:0;
    for(int c=1;c<(shared?3:1);c++) { memcpy(hv+c*n,hv,n*sizeof *hv); memcpy(hx+3*c*f,hx,6*f); nv_+=n; nf_+=f; }
    M[0]=mesh(hv,nv_,hx,nf_); attach(M); colours();
    const float eye[3]={0,-3,2.8f}; camera(I,eye,X,Z,Y);
    OK(IDirect3DDevice9_SetVertexShader(d,code("4d76bef0.vs",0))); OK(IDirect3DDevice9_SetPixelShader(d,code("90aab900.ps",1)));
    UINT gv=0; for(UINT i=0;i<3*glass;i++) if(hx[i]+1u>gv) gv=hx[i]+1u;
    parts=2; UINT q[2][5]={{at*n,0,gv,3*at*f,glass},{at*n,gv,n-gv,3*(at*f+glass),f-glass}}; memcpy(part,q,sizeof q);
    DWORD k[2][4]={{0x11111111,plain?0xb662d5f2:0x469065ea,0,0},{0x11111111,0x22222222,0,0}}; memcpy(pairs,k,sizeof k); loop(400,drawParts,rt);
}
/* ---- street: ground, wall of seven metres, roof; the pass ends with the game's last program ---- */
static IDirect3DPixelShader9 *stonePS;
static void drawStreet(int check) {
    for(int i=0;i<3;i++) { textures(0x11111111,i?0x22222222:0x55b92664,0,0); attach(M+i); hit(M+i,0,0,4,0,2,check); }
    RS(ZWRITEENABLE,FALSE); OK(IDirect3DDevice9_SetPixelShader(d,tail)); hit(0,0,0,3,6,1,check); OK(IDirect3DDevice9_SetPixelShader(d,stonePS)); RS(ZWRITEENABLE,TRUE);
}
static void street(void) {
    const float w[12]={0,-2,0,643, 2,0,0,-140, 0,0,2,6},eye[3]={652,-140,8.5f},back[3]={-1,0,0};
    const float p[3][4][3]={{{639,-160,5},{660,-160,5},{660,-120,5},{639,-120,5}},{{640.5f,-160,4.8f},{640.5f,-120,4.8f},{640.5f,-120,12},{640.5f,-160,12}},{{632,-160,12},{640.5f,-160,12},{640.5f,-120,12},{632,-120,12}}};
    static const WORD x[9]={0,1,2,0,2,3,0,0,0};
    for(int i=0;i<3;i++) { Vertex v[4]; for(int k=0;k<4;k++) { v[k]=(Vertex){{0,0,0,600},{127,i==1?0:127,i==1?127:255,127},{254,127,127,127},{(SHORT)(k==1||k==2?8192:0),(SHORT)(k>1?2048:0)}};
            for(int c=0;c<3;c++) { float q=0; for(int r=0;r<3;r++) q+=w[4*r+c]*(p[i][k][r]-w[4*r+3])/4; v[k].p[c]=(SHORT)lrintf(q/(3.81481e-6f*600)); } } M[i]=mesh(v,4,x,3); }
    colours(); camera(w,eye,Y,Z,back); RS(CULLMODE,D3DCULL_NONE); stonePS=code("90aab900.ps",1); tail=code("c1463849.ps",1);
    OK(IDirect3DDevice9_SetVertexShader(d,code("4d76bef0.vs",0))); OK(IDirect3DDevice9_SetPixelShader(d,stonePS)); loop(1800,drawStreet,rt);
}
/* ---- bank menu text: rows of different vertex layouts, programs from the game's own text draws ---- */
static struct { IDirect3DVertexBuffer9 *b; IDirect3DVertexDeclaration9 *dc; UINT st,n,s; int c; } R[6]; static IDirect3DVertexShader9 *tv[2]; static IDirect3DPixelShader9 *tp[2];
static void drawText_(int check) {
    static const float ortho[16]={2.f/W,0,0,-1, 0,-2.f/H,0,1, 0,0,1,0, 0,0,0,1},c[2][4]={{1,1,1,1},{0}};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,ortho,4)); OK(IDirect3DDevice9_SetPixelShaderConstantF(d,128,c[0],2)); OK(IDirect3DDevice9_SetTexture(d,0,(void*)extra[0]));
    for(int i=0;i<6;i++) { OK(IDirect3DDevice9_SetVertexDeclaration(d,R[i].dc)); OK(IDirect3DDevice9_SetStreamSource(d,0,R[i].b,0,R[i].st)); OK(IDirect3DDevice9_SetVertexShader(d,tv[R[i].c])); OK(IDirect3DDevice9_SetPixelShader(d,tp[R[i].c]));
        if(check) state(&before); OK(IDirect3DDevice9_DrawPrimitive(d,D3DPT_TRIANGLELIST,R[i].s,R[i].n)); if(check) after_(); }
}
static void bank(void) {
    /* layout: offsets of colour (-1 none) and texture, stride, space quad, dynamic pool, one wrong letter */
    static const int L[6][6]={{-1,12,20,1,0,0},{12,16,24,1,1,0},{20,12,24,0,1,0},{-1,12,20,0,1,0},{-1,16,24,1,1,0},{-1,12,20,1,1,1}}; D3DLOCKED_RECT l;
    OK(IDirect3DDevice9_CreateTexture(d,512,1024,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&extra[0],NULL)); OK(IDirect3DTexture9_LockRect(extra[0],0,&l,NULL,0));
    for(int y=0;y<1024;y++) for(int x=0;x<512;x++) ((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]=0xff000000|((x/3+y/5)&1?0xffffff:0x406080); OK(IDirect3DTexture9_UnlockRect(extra[0],0));
    tv[0]=code("b20d3b36.vs",0); tv[1]=code("1b99ebae.vs",0); tp[0]=code("3175fa22.ps",1); tp[1]=code("0d278b31.ps",1); RS(ZENABLE,FALSE); RS(CULLMODE,D3DCULL_NONE);
    for(int i=0;i<6;i++) { const int *o=L[i]; BYTE *p; UINT g=0,skip=i*6; float pen=100; int e=0; D3DVERTEXELEMENT9 el[4]; const D3DVERTEXELEMENT9 end=D3DDECL_END();
        el[e++]=(D3DVERTEXELEMENT9){0,0,o[1]==16&&o[0]<0?D3DDECLTYPE_FLOAT4:D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0}; el[e++]=(D3DVERTEXELEMENT9){0,(WORD)o[1],D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0};
        if(o[0]>=0) el[e++]=(D3DVERTEXELEMENT9){0,(WORD)o[0],D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0}; el[e]=end;
        OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&R[i].dc)); R[i].st=o[2]; R[i].c=o[0]>=0; R[i].s=skip;
        OK(IDirect3DDevice9_CreateVertexBuffer(d,16384,D3DUSAGE_WRITEONLY|(o[4]?D3DUSAGE_DYNAMIC:0),0,o[4]?D3DPOOL_DEFAULT:D3DPOOL_MANAGED,&R[i].b,NULL)); OK(IDirect3DVertexBuffer9_Lock(R[i].b,0,0,(void**)&p,o[4]?D3DLOCK_DISCARD:0)); memset(p,0,16384);
        for(int k=0;k<BT_N;k++) { static const short z[4]={508,993,511,996}; if(btS[k]<0 && !o[3]) { pen+=15; continue; } const short *r=btS[k]<0?z:btG[(int)btS[o[5]&&k==7?1:k]]; float w=(float)(r[2]-r[0]);
            static const int qx[6]={0,1,0,0,1,1},qy[6]={0,0,1,1,0,1};
            for(int j=0;j<6;j++) { BYTE *q=p+(skip+6*g+j)*o[2]; ((float*)q)[0]=pen+w*qx[j]; ((float*)q)[1]=100.f+100*i+36*qy[j]; if(el[0].Type==D3DDECLTYPE_FLOAT4) ((float*)q)[3]=1; ((float*)(q+o[1]))[0]=r[2*qx[j]]/512.f; ((float*)(q+o[1]))[1]=r[1+2*qy[j]]/1024.f; if(o[0]>=0) *(DWORD*)(q+o[0])=~0u; }
            g++; pen+=w; }
        OK(IDirect3DVertexBuffer9_Unlock(R[i].b)); R[i].n=2*g; fprintf(out,"ROW %d y=%d stride=%d colour=%d uv=%d dynamic=%d prims=%u wrong=%d\n",i,100+100*i,o[2],o[0],o[1],o[4],R[i].n,o[5]); }
    loop(60,drawText_,rt);
}
/* ---- the game's colour table pass over a daylight picture; the sky layer's clock comes from the test export ---- */
static IDirect3DVolumeTexture9 *lut; static IDirect3DSurface9 *final; static float hour; static void (*setSky)(float);
static void tick(float x) { (void)x; setSky(hour); }
static void drawGrade(int check) {
    static const float q[4][5]={{-1,1,0,0,0},{1,1,0,1,0},{-1,-1,0,0,1},{1,-1,0,1,1}},c[2][4]={{15/16.f,15/16.f,15/16.f,0},{1/32.f,1/32.f,1/32.f,0}};
    OK(IDirect3DDevice9_SetRenderTarget(d,0,final)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL)); OK(IDirect3DDevice9_SetTexture(d,0,(void*)extra[0])); OK(IDirect3DDevice9_SetTexture(d,1,(void*)lut));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,0,c[0],2)); if(check) state(&before);
    OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,q,20));
    if(check) { before.s[0]=NULL; before.so[0]=before.st[0]=0; after_(); }
}
static void grade_(void) {
    D3DLOCKED_RECT l; D3DLOCKED_BOX b; IDirect3DVertexShader9 *vs; IDirect3DVertexDeclaration9 *dc; static const D3DVERTEXELEMENT9 el[]={{0,0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0},{0,12,D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0},D3DDECL_END()};
    OK(IDirect3DDevice9_CreateTexture(d,W,H,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&extra[0],NULL)); OK(IDirect3DTexture9_LockRect(extra[0],0,&l,NULL,0));
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) { int v=255*x/W,t=((x/60+y/60)&1)*24-12+60*(H-y)/H-30,r=v+t+8,g=v+t,e=v+t-14; r=r<0?0:r>255?255:r; g=g<0?0:g>255?255:g; e=e<0?0:e>255?255:e; ((DWORD*)((BYTE*)l.pBits+y*l.Pitch))[x]=0xff000000|r<<16|g<<8|e; }
    OK(IDirect3DTexture9_UnlockRect(extra[0],0)); OK(IDirect3DDevice9_CreateVolumeTexture(d,16,16,16,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&lut,NULL)); OK(IDirect3DVolumeTexture9_LockBox(lut,0,&b,NULL,0));
    for(int z=0;z<16;z++) for(int y=0;y<16;y++) for(int x=0;x<16;x++) ((DWORD*)((BYTE*)b.pBits+z*b.SlicePitch+y*b.RowPitch))[x]=0xff000000|x*17<<16|y*17<<8|z*17; OK(IDirect3DVolumeTexture9_UnlockBox(lut,0));
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,0,0,FALSE,&final,NULL)); OK(IDirect3DDevice9_CreateVertexShader(d,RomeVS,&vs)); OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&dc));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,dc)); OK(IDirect3DDevice9_SetVertexShader(d,vs)); OK(IDirect3DDevice9_SetPixelShader(d,code("c16c765e.ps",1))); RS(CULLMODE,D3DCULL_NONE); RS(ZENABLE,FALSE);
    for(int i=0;i<2;i++) for(int k=0;k<3;k++) { OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_ADDRESSU+k,D3DTADDRESS_CLAMP)); if(k<2) OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MAGFILTER+k,D3DTEXF_LINEAR)); }
    loop(400,drawGrade,final);
}
#include "city.h"
static void base_(void) {      /* targets and state of the main pass */
    OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_4_SAMPLES,0,FALSE,&rt,NULL)); OK(IDirect3DDevice9_CreateDepthStencilSurface(d,W,H,D3DFMT_D24S8,D3DMULTISAMPLE_4_SAMPLES,0,FALSE,&ds,NULL)); OK(IDirect3DDevice9_CreateRenderTarget(d,W,H,D3DFMT_A8R8G8B8,0,0,FALSE,&one,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,rt)); OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds));
    static const D3DVERTEXELEMENT9 el[]={{0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},{0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},{0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},{0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},{1,0,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},{1,4,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    IDirect3DVertexDeclaration9 *decl; OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&decl)); OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    for(int i=0;i<4;i++) OK(IDirect3DDevice9_CreateTexture(d,4,4,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex[i],NULL));
    for(int i=0;i<256;i++) { float c[4]={.01f*i,.001f*i,.5f,1}; if(i>12) OK(IDirect3DDevice9_SetVertexShaderConstantF(d,i,c,1)); if(i<224) OK(IDirect3DDevice9_SetPixelShaderConstantF(d,i,c,1)); }
    BOOL off=FALSE; OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1)); RS(ZENABLE,D3DZB_TRUE); RS(ZWRITEENABLE,TRUE); RS(ZFUNC,D3DCMP_LESSEQUAL); RS(ALPHATESTENABLE,FALSE); RS(ALPHABLENDENABLE,FALSE); RS(CULLMODE,D3DCULL_CCW);
}
#include "soak.h"
int main(int argc,char **argv) {
    if(argc<4) return 1; tag=argv[1]; const char *scene=argv[2]; char name[80]; snprintf(name,sizeof name,"rome-%s.txt",tag); out=fopen(name,"wb"); if(!out) return 1; setbuf(out,NULL); (void)line_;
    if(argc>4) for(char *p=strtok(argv[4],"-");p;p=strtok(NULL,"-")) { char *v=strchr(p,'.'); if(v) *v++=0; REQUIRE(SetEnvironmentVariableA(p,v?v:"0")); }      /* ACB_X means 0, ACB_X.1 means 1 */
    HWND h=CreateWindowExA(0,"STATIC","Rome D3D9",WS_POPUP|WS_VISIBLE,0,0,W,H,NULL,NULL,GetModuleHandleA(NULL),NULL); IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION); REQUIRE(h && api);
    D3DPRESENT_PARAMETERS pp={0}; pp.BackBufferWidth=W; pp.BackBufferHeight=H; pp.BackBufferFormat=D3DFMT_A8R8G8B8; pp.BackBufferCount=1; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h; pp.Windowed=TRUE; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING|(strncmp(scene,"citysoak",8)?0:D3DCREATE_MULTITHREADED),&pp,&d));
    csoak=!strncmp(scene,"citysoak",8); if(csoak) { SetUnhandledExceptionFilter(crashed); wrapAll(); } base_();
    char path[64]; snprintf(path,sizeof path,".\\%s",argv[3]); int real=!strncmp(scene,"city",4);
    if(real) {      /* every module with the maps, heights and holds list it was built with: folders r10 and r11 */
        static const char *const nw="new.dll fix.dll b11.dll b12.dll b13.dll b14.dll b15.dll b16.dll"; const char *set=strstr("i14.dll sbase.dll sfix.dll ssun.dll",argv[3])?"4c":strstr("g14.dll h14.dll",argv[3])?"14":strstr("c12.dll d12.dll e12.dll f12.dll g13.dll g14.dll h14.dll",argv[3])?"12":strstr(nw,argv[3])?"11":"10"; char q[MAX_PATH],a[MAX_PATH],b[MAX_PATH]; WIN32_FIND_DATAA e; cset=set; snprintf(q,sizeof q,"r%s\\*.*",set); HANDLE f=FindFirstFileA(q,&e); REQUIRE(f!=INVALID_HANDLE_VALUE);
        do if(!(e.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)) { snprintf(a,sizeof a,"r%s\\%s",set,e.cFileName); snprintf(b,sizeof b,"gfx_r01\\%s",e.cFileName); REQUIRE(CopyFileA(a,b,FALSE)); } while(FindNextFileA(f,&e)); FindClose(f); } HMODULE mod=NULL;
    union { FARPROC p; void (WINAPI *f)(IDirect3DDevice9*,void*,void*); void (*s)(float); } u;
    if(strcmp(argv[3],"none")) { mod=LoadLibraryA(path); REQUIRE(mod); u.p=GetProcAddress(mod,"Attach"); REQUIRE(u.p); u.f(d,real?keyCity:key2,logger); }
    if(!strncmp(scene,"grade",5)) { u.p=GetProcAddress(mod,"TestSky"); REQUIRE(u.p); setSky=u.s; hour=(float)atoi(scene+5); sky=tick; grade_(); }
    else if(!strcmp(scene,"plaster2")) wallScene(0); else if(!strcmp(scene,"plaster1")) wallScene(1);
    else if(!strcmp(scene,"arch")) housing(0,0); else if(!strcmp(scene,"archshared")) housing(0,1); else if(!strcmp(scene,"plain")) housing(1,0);
    else if(csoak) { soak(atoi(scene+8),&pp,strchr(scene,'m')!=NULL); fprintf(out,"DONE\n"); ExitProcess(0); }
    else if(real) { if(strchr(scene,'g')) for(int k=0;k<2;k++) OK(IDirect3DDevice9_CreateRenderTarget(d,4096,4096,D3DFMT_A8R8G8B8,0,0,FALSE,&fill[k],NULL)); clip_=strstr(scene,"lip")!=NULL; cforeign=strchr(scene,'x')?10:0; cresolve=strchr(scene,'r')!=NULL; cwalk=!strncmp(scene,"citywalk",8); city(!strncmp(scene,"cityfull",8)?0xffffffff:!strncmp(scene,"cityhalf",8)?0xffa0a0a0:0,cwalk?atoi(scene+8)?atoi(scene+8):4500:scene[4]=='n'?atoi(scene+5):3500); }
    else if(!strcmp(scene,"street")) street(); else if(!strcmp(scene,"bank")) bank(); else REQUIRE(!"scene");
    fprintf(out,"STATE calls=%d changed vc=%d pc=%d rs=%d ss=%d tex=%d vs=%d ps=%d bindings=%d vbool=%d\nDONE\n",compared,bad[0],bad[1],bad[2],bad[3],bad[4],bad[5],bad[6],bad[7],bad[8]);
    return 0;
}
