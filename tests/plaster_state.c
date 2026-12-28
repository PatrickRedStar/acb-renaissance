/* Fallen plaster on a mock D3D9 device: which walls take part, warm-up, and exact
   state restore when any single call fails. No real D3D, no pixels. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define CHECK(v) do { if(!(v)) { fprintf(stderr,"line %d: %s\n",__LINE__,#v); exit(1); } } while(0)
typedef uint32_t DWORD,UINT; typedef int32_t INT,HRESULT; typedef uint8_t BYTE; typedef uint16_t WORD;
typedef struct { int refs,size; BYTE *data; } Obj;
typedef Obj IDirect3DVertexBuffer9,IDirect3DIndexBuffer9,IDirect3DVertexDeclaration9,IDirect3DPixelShader9,IDirect3DBaseTexture9,IDirect3DTexture9;
typedef struct { WORD Stream,Offset; BYTE Type,Method,Usage,UsageIndex; } D3DVERTEXELEMENT9;
typedef struct { int Pitch; void *pBits; } D3DLOCKED_RECT;
typedef int D3DSAMPLERSTATETYPE; typedef struct { int Pool; UINT Size; } D3DVERTEXBUFFER_DESC; typedef struct { int Format,Pool; UINT Size; } D3DINDEXBUFFER_DESC;
enum { D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE,D3DSAMP_MIPMAPLODBIAS,NS,
       D3DTADDRESS_WRAP=1,D3DTADDRESS_CLAMP=3,D3DTEXF_NONE=0,D3DFMT_R5G6B5=23,D3DFMT_INDEX16=101,D3DTEXF_LINEAR=2,D3DFMT_A8R8G8B8=21,D3DPOOL_MANAGED=1,MAXD3DDECLLENGTH=64,D3DDECLUSAGE_POSITION=0,D3DDECLTYPE_FLOAT3=2,D3DDECLTYPE_FLOAT4=3,D3DDECLTYPE_SHORT4=7,
       D3DLOCK_READONLY=16,D3DLOCK_NOOVERWRITE=4096,MAX_PATH=260,E_FAIL=-1 };
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
typedef struct { float vc[16][4],pc[224][4]; Obj *tx[16]; DWORD sm[16][NS]; } State;
typedef struct { State s; Obj *vb,*ib,*dc; int calls,fail; } Dev;
static int hit(Dev *d) { return ++d->calls==d->fail ? -1 : 0; }
static Obj *ref(Obj *o) { if(o) o->refs++; return o; }
#define DROP(x) do { if(x) (x)->refs--; } while(0)
static void IDirect3DBaseTexture9_Release(Obj *o) { o->refs--; }
static void IDirect3DVertexBuffer9_Release(Obj *o) { o->refs--; }
static void IDirect3DIndexBuffer9_Release(Obj *o) { o->refs--; }
static void IDirect3DVertexDeclaration9_Release(Obj *o) { o->refs--; }
static int IDirect3DDevice9_GetTexture(Dev *d,int i,Obj **v) { if(hit(d)) return -1; *v=ref(d->s.tx[i]); return 0; }
static int IDirect3DDevice9_SetTexture(Dev *d,int i,Obj *v) { if(hit(d)) return -1; d->s.tx[i]=v; return 0; }
static int IDirect3DDevice9_GetSamplerState(Dev *d,int i,int r,DWORD *v) { if(hit(d)) return -1; *v=d->s.sm[i][r]; return 0; }
static int IDirect3DDevice9_SetSamplerState(Dev *d,int i,int r,DWORD v) { if(hit(d)) return -1; d->s.sm[i][r]=v; return 0; }
static int IDirect3DDevice9_GetPixelShaderConstantF(Dev *d,int r,float *v,int n) { if(hit(d)) return -1; memcpy(v,d->s.pc[r],16*n); return 0; }
static int IDirect3DDevice9_SetPixelShaderConstantF(Dev *d,int r,const float *v,int n) { if(hit(d)) return -1; memcpy(d->s.pc[r],v,16*n); return 0; }
static int IDirect3DDevice9_GetVertexShaderConstantF(Dev *d,int r,float *v,int n) { memcpy(v,d->s.vc[r],16*n); return 0; }
static int IDirect3DDevice9_GetVertexDeclaration(Dev *d,Obj **v) { *v=ref(d->dc); return 0; }
static int IDirect3DDevice9_GetStreamSource(Dev *d,int i,Obj **v,UINT *o,UINT *s) { (void)i; *v=ref(d->vb); *o=0; *s=12; return 0; }
static BYTE posType=7; static int IDirect3DVertexDeclaration9_GetDeclaration(Obj *o,D3DVERTEXELEMENT9 *e,UINT *n) { (void)o; const D3DVERTEXELEMENT9 k[2]={{0,0,posType,0,0,0},{0xFF,0,17,0,0,0}}; memcpy(e,k,sizeof k); *n=2; return 0; }
static int locks; static int lockV(Obj *o,UINT at,UINT n,void **p) { CHECK(at+n<=(UINT)o->size); locks++; *p=o->data+at; return 0; }
#define IDirect3DVertexBuffer9_Lock(o,a,n,p,f) lockV(o,a,n,p)
static void IDirect3DVertexBuffer9_Unlock(Obj *o) { (void)o; locks--; }
static int pool=1; static int IDirect3DDevice9_GetIndices(Dev *d,Obj **v) { *v=ref(d->ib); return 0; }
static int IDirect3DVertexBuffer9_GetDesc(Obj *o,D3DVERTEXBUFFER_DESC *e) { e->Pool=pool; e->Size=o->size; return 0; }
static int IDirect3DIndexBuffer9_GetDesc(Obj *o,D3DINDEXBUFFER_DESC *e) { e->Format=101; e->Pool=1; e->Size=o->size; return 0; }
#define IDirect3DIndexBuffer9_Lock(o,a,n,p,f) lockV(o,a,n,p)
static void IDirect3DIndexBuffer9_Unlock(Obj *o) { (void)o; locks--; }
static int skinned; static int skinDecl(Dev *d) { (void)d; return skinned; }
static Obj *mk(int z) { Obj *o=calloc(1,sizeof *o); o->refs=1; o->size=z; o->data=calloc(1,z); return o; }
static int IDirect3DDevice9_CreateTexture(Dev *d,int w,int h,int l,int u,int f,int p,Obj **t,void *x) { (void)d;(void)u;(void)f;(void)p;(void)x; CHECK(w==256 && h==256 && (f==21 ? l==9 : f==23 && l==1)); *t=mk(256*256*4); return 0; }
static int IDirect3DTexture9_LockRect(Obj *t,int l,D3DLOCKED_RECT *r,void *a,int f) { (void)a;(void)f; r->Pitch=(256>>l)*4; r->pBits=t->data; return 0; }
static int IDirect3DTexture9_UnlockRect(Obj *t,int l) { (void)t;(void)l; return 0; }
static int program; static int IDirect3DPixelShader9_GetFunction(Obj *p,DWORD *a,UINT *z) { (void)p; const DWORD c[]={0xFFFF0300,0x0200001F,0x90000000,0xA00F0802,0xFFFF}; memcpy(a,c,sizeof c); *z=sizeof c; return program; }
static const char *env; static DWORD GetEnvironmentVariableA(const char *n,char *o,DWORD z) { if(!strcmp(n,"ACB_STREAKS")) return 0; CHECK(!strcmp(n,"ACB_PLASTER")); if(!env || strlen(env)>=z) return 0; strcpy(o,env); return (DWORD)strlen(o); }
static const char dir[]="C:\\"; static int files; static DWORD GetFileAttributesA(const char *p) { return files==2 || (files==1 && strstr(p,"gfx_hd")) ? 0 : INVALID_FILE_ATTRIBUTES; }
#define GetProcessHeap() 0
#define HeapAlloc(h,f,n) malloc(n)
#define HeapFree(h,f,p) free(p)
static int frameNo=100; static char lastLog[300]; static void Log(const char *f,...) { va_list a; va_start(a,f); vsnprintf(lastLog,sizeof lastLog,f,a); va_end(a); }
static float sq(float x) { return sqrtf(x); } static float ab(float x) { return fabsf(x); }
static int vbFits(Obj *v,UINT o,UINT n) { return o<=(UINT)v->size && n<=v->size-o; }
static DWORD psHash(Obj *p) { (void)p; return 1; }
static char asked[64]; static Obj *load(Dev *d,const char *q) { (void)d; strcpy(asked,q); return mk(4); }
typedef struct { Obj *ps,*sh; int have,fr,lay,sun,pt,sl[3]; } Wsh;
static Wsh plain,holes; static int wanted; static Wsh *wallOf(Dev *d,Obj *ps,int have) { (void)d;(void)ps; if(have>>3) { wanted=have; return &holes; } return &plain; }
#define SW(r,s) 0
#define WSV -1.f
#define OP2(...) o[m++]=0;
#define OP3(...) o[m++]=0;
#define OP4(...) o[m++]=0;
#include "../next/plaster/plaster_d9.h"
/* The parts of the holds layer which the cards read, laid out as in holds_d9.h. */
#define HOLDS_D9_H
enum { HO_SLOTS=4 };
typedef struct { DWORD hash,faces,first,quads,edges; float lo[3],hi[3]; } HoEntry;
typedef struct { short p[4],uv[2]; } HoPoint;
typedef struct { void *vb; UINT start,faces; int state; const HoEntry *e; } HoSlot;
static struct { int on; const HoEntry *entry; const HoPoint *point; DWORD entries; HoSlot slot[HO_SLOTS]; } ho;
#include "../next/plaster/plaster_cards.h"

static Dev D; static Obj ps,a,b;
static const DWORD key[4]={0xf24cd70cu,0xf7b6c587u,0x0b0e13b5u,0x570fea68u};
static Wsh *ask(const DWORD *k,int lay,int *on) { return plWall(&D,&ps,3,k,lay,0,0,4,0,2,on); }
static const DWORD ledge[4]={1,2,0xb1ac1478u,0};
static Obj *wallV,*ledgeV;
static void neighbour(void) { D.vb=ledgeV; plNeighbour(&D,ledge,0,0,4,0,2); D.vb=wallV; }
static void ready(void) { int on; for(int i=0;i<30;i++) { frameNo++; neighbour(); ask(key,4,&on); } }

/* The margin (red) by the plain rule: the best of every hold in reach, first along the row, then up and down. */
static float ramp(float d) { return d<=PLH_KEEP ? 255.f : d>=PLH_KEEP+PLH_SLOPE ? 0.f : 255*(1-(d-PLH_KEEP)/PLH_SLOPE); }
static void holdMap(void) {
    static PlBits bits,wall; static unsigned short out[4*PLH_N*PLH_N]; static BYTE row[PLH_N][PLH_N];
    const float size[3][3]={{20,6,9},{3,3,4},{.3f,.3f,1}}; double ms[3]; const float house[3]={.2f,3,5}; int more[4];
    for(int c=0;c<3;c++) {
        PlFrame f={{0,0,0},{size[c][0],size[c][1],size[c][2]}}; DWORD z=977*c+5; memset(bits,0,sizeof bits);
        for(int i=0;i<PLH_N;i++) bits[0][40][i>>3]|=(BYTE)(1<<(i&7));
        for(int k=0;k<40;k++) { z=z*1664525u+1013904223u; int i=z>>20&127; bits[z>>8&3][z>>12&127][i>>3]|=(BYTE)(1<<(i&7)); }
        ms[c]=1e9; for(int k=0;k<5;k++) { clock_t a=clock(); plHoldMap(bits,wall,&f,house,out,more); double t=(double)(clock()-a)*1e3/CLOCKS_PER_SEC; if(t<ms[c]) ms[c]=t; }
        for(int t=0;t<4;t++) {
            float cx=(f.hi[t>>1]-f.lo[t>>1])/PLH_N,cz=(f.hi[2]-f.lo[2])/PLH_N;
            for(int j=0;j<PLH_N;j++) for(int i=0;i<PLH_N;i++) {
                float v=0; for(int k=0;k<PLH_N;k++) if(bits[t][j][k>>3]>>(k&7)&1) v=fmaxf(v,ramp((abs(k-i)-1)*cx));
                row[j][i]=(BYTE)v;
            }
            for(int j=0;j<PLH_N;j++) for(int i=0;i<PLH_N;i++) {
                float v=0; for(int k=0;k<PLH_N;k++) v=fmaxf(v,fminf(ramp((abs(k-j)-1)*cz),row[k][i]));
                if(v>0 && v<255) { float q=v*(1.f/255),r=1-q,k=plValue(2*i,2*j,23,40+t); k=k*k*(3-2*k); v=255*(q*q*q*(1-k)+(1-r*r*r)*k); }
                CHECK(out[((t>>1)*PLH_N+j)*2*PLH_N+(t&1)*PLH_N+i]>>11==((BYTE)v+4)*31/259);
            }
        }
    }
    printf("hold map: %.2f ms for 20 m, %.2f for 3 m, %.2f for 0.3 m\n",ms[0],ms[1],ms[2]);
    CHECK(ms[2]<4*ms[0]);      /* a small mesh has 60 times the cells in reach, it took 7.5 times as long */
}

int main(void) {
    int on; PlOld o; holdMap();
    for(int i=0;i<16;i++) { D.s.tx[i]=i&1?&a:0; for(int j=0;j<NS;j++) D.s.sm[i][j]=100*i+j; }
    for(int i=0;i<224;i++) for(int j=0;j<4;j++) D.s.pc[i][j]=1+i*.01f+j;
    const float W[12]={0,-1,0,50, 1,0,0,60, 0,0,1,7}; memcpy(D.s.vc[8],W,sizeof W);
    short v[4][6]={{-4,0,3,1},{8,0,3,1},{8,2,9,1},{-4,2,9,1}}; for(int i=0;i<4;i++) v[i][3]=(short)26214;      /* scale .1 */
    wallV=mk(sizeof v); memcpy(wallV->data,v,sizeof v); for(int i=0;i<4;i++) v[i][2]=(short)(i<2?5:6); ledgeV=mk(sizeof v); memcpy(ledgeV->data,v,sizeof v);
    const WORD x[6]={0,1,2,0,2,3}; D.vb=wallV; D.ib=mk(sizeof x); memcpy(D.ib->data,x,sizeof x); D.dc=mk(4);
    plain=(Wsh){&ps,&a,3,0,4,1,0,{7,5,4}}; holes=(Wsh){&ps,&b,19,0,4,1,0,{7,5,4}};
    /* Off by the switch, and off without maps. */
    env="0"; plInit(); CHECK(!strcmp(lastLog,"PLASTER mode=0 streaks=1") && ask(key,4,&on)==&plain && !on);
    env=0; plInit(); files=0; ready(); CHECK(ask(key,4,&on)==&plain && !on && pl.missing);
    plInit(); files=1; ready(); CHECK(!strncmp(asked,"gfx_hd",6)); plInit(); files=2; ready(); CHECK(!strncmp(asked,"gfx_r01",7) && ask(key,4,&on)==&holes && on && wanted==19);
    CHECK(!locks && wallV->refs==1 && ledgeV->refs==1 && D.ib->refs==1 && D.dc->refs==1);
    /* House metres are free of the placement: x -0.4..0.8, height 7.3..7.9 in the world. The ledge was read once and marked. */
    PlMesh *m=pl.near_; CHECK(pl.nm==1 && m->parts==1 && m->held==1 && fabsf(m->frame.lo[2]-7.3f)<.01f && fabsf(m->frame.lo[0]+.4f)<.01f && fabsf(m->frame.hi[0]-.8f)<.01f);
    int marks=0; for(int t=0;t<4;t++) for(int y=0;y<PLH_N;y++) for(int k=0;k<PLH_N/8;k++) marks+=pl.bits[0][t][y][k]!=0; CHECK(marks>0 && m->map && m->built);
    /* A house without a known hold, or with none that can be read, stays whole. So does one behind a lost buffer. */
    plRelease(); plInit(); for(int i=0;i<60;i++) { frameNo++; CHECK(ask(key,4,&on)==&plain && !on); }
    pool=0; ready(); CHECK(ask(key,4,&on)==&plain && pl.near_[0].unread && !pl.near_[0].held); pool=1;
    plRelease(); plInit(); skinned=1; ready(); CHECK(!pl.near_[0].parts && ask(key,4,&on)==&plain); skinned=0;
    /* After five seconds the log names the house and the reason, once. */
    plRelease(); plInit(); for(int i=0;i<310;i++) { frameNo++; ask(key,4,&on); if(i==100) CHECK(!on); } CHECK(on && !strncmp(lastLog,"PLASTER house=",14));      /* no part of its own in two seconds: it opens */
    plRelease(); plInit(); while(!pl.nm) { frameNo++; ask(key,4,&on); } pl.near_[0].blind=1; for(int i=0;i<310;i++) { frameNo++; ask(key,4,&on); } CHECK(!on && !strncmp(lastLog,"PLASTER whole=",14) && pl.near_[0].told); lastLog[0]=0; frameNo++; ask(key,4,&on); CHECK(!lastLog[0]);
    plRelease(); plInit();
    /* An object standing elsewhere is no part of this house, one on its wall is. */
    ready(); D.s.vc[8][3]+=30; neighbour(); CHECK(pl.near_[0].parts==1); D.s.vc[8][3]-=30;
    /* One which moves along the wall leaves no print, one which stands still is a part within ten frames. */
    for(int i=0;i<40;i++) { D.s.vc[8][3]+=.005f; frameNo++; neighbour(); } CHECK(pl.near_[0].parts==1);
    for(int i=0;i<10;i++) { frameNo++; neighbour(); } CHECK(pl.near_[0].parts==2 && pl.near_[0].held==1);
    D.s.vc[8][3]=50; ready(); CHECK(ask(key,4,&on)==&holes && on);
    /* A card in an unknown format on the same house is left out and does not stop the plaster. */
    ready(); int parts=pl.near_[0].parts; posType=16; D.vb=ledgeV; frameNo++; plNeighbour(&D,(const DWORD[4]){1,2,3,4},0,0,4,3,1); posType=7; D.vb=wallV;
    CHECK(pl.near_[0].parts==parts+1 && pl.near_[0].unread==1 && !pl.near_[0].blind && ask(key,4,&on)==&holes && on);
    /* With the list of real edges its own edge is a hold: here one strip two units above the wall's foot, and one of another house which is too large. */
    { static HoPoint q[8]; HoEntry e[2]={{1,2,0,1,1,{-.4f,0,.5f},{.8f,.1f,.6f}},{2,2,4,1,1,{-40,0,0},{40,0,1}}};
      for(int i=0;i<4;i++) q[i]=(HoPoint){{(short)(i==1||i==2?8:-4),0,(short)(i<2?4:5),26214},{0,0}};
      PlMesh *z=pl.near_; memset(pl.bits[0],0,sizeof pl.bits[0]); int set=0;
      CHECK(!plCards(z)); ho.on=1; ho.entry=e; ho.point=q; ho.entries=2; CHECK(plCards(z)==-1);
      ho.slot[1]=(HoSlot){z->part.vb,z->part.start,z->part.n,2,e}; CHECK(plCards(z)==1);
      for(int t=0;t<4;t++) for(int y=0;y<PLH_N;y++) for(int k=0;k<PLH_N/8;k++) set+=pl.bits[0][t][y][k]!=0;
      CHECK(set>0); memset(&ho,0,sizeof ho); }
    /* Stone gets the streaks alone, and only next to a real hold. A map out of sight for ten seconds is given back. */
    { const DWORD stone[4]={0xf56101c5u,2,0x8cf6cf8cu,3}; plRelease(); plInit();
      for(int i=0;i<200;i++) { frameNo++; ask(stone,4,&on); } CHECK(!on);
      for(int i=0;i<30;i++) { frameNo++; neighbour(); ask(stone,4,&on); } CHECK(on && wanted==(3|PL_STONE<<3) && pl.near_[0].map);
      plStreaks=0; CHECK(!plLayer(stone,4)); plStreaks=1;
      frameNo+=PL_IDLE+1; neighbour(); D.vb=ledgeV; ask(key,4,&on); D.vb=wallV; CHECK(!pl.near_[0].map && !pl.near_[0].built);
      plRelease(); plInit(); ready(); }
    /* The same wall in the shadow map or the depth pass has one texture. It is no hold of itself, nor is anything else read there. */
    { int n=pl.near_[0].parts,h=pl.near_[0].held; const DWORD depth[4]={0xc972dd49u,0,0,0},other[4]={1,2,3,4};
      frameNo++; plNeighbour(&D,depth,0,0,4,0,2); D.vb=ledgeV; frameNo++; plNeighbour(&D,depth,0,0,4,3,1); D.vb=wallV; frameNo++; plNeighbour(&D,other,0,0,4,0,2);
      CHECK(pl.near_[0].parts==n && pl.near_[0].held==h); }
    /* Which layer: second, first, the only one. Other walls stay as they were. */
    const DWORD first[4]={1,2,0xe8cd95dau,0x5ac31a88u},one[4]={1,0xf3b755f5u,0,0},none[4]={1,2,3,4};
    CHECK(ask(first,4,&on)==&holes && on && wanted==11 && ask(one,1,&on)==&holes && on && wanted==11);
    CHECK(ask(none,4,&on)==&plain && !on && ask(key,2,&on)==&plain && !on);
    /* The ordinary wall is drawn until the variant is warm, or when it cannot be made. */
    holes.fr=frameNo-29; CHECK(ask(key,4,&on)==&plain && !on); holes.fr=0;
    holes.sh=0; CHECK(ask(key,4,&on)==&plain && !on); holes.sh=&b;
    /* Holes grow over 40 frames once a wall comes into sight. */
    frameNo+=31; ask(key,4,&on); CHECK(on && pl.c[3]==0); for(int i=0;i<20;i++) { frameNo++; ask(key,4,&on); } CHECK(fabsf(pl.c[3]-.5f)<1e-5f);
    /* State: bound as planned, then restored exactly. Then the same with each call failing once. */
    State before=D.s; int refs=a.refs;
    CHECK(!plBind(&D,&holes,4,key,&o) && D.s.tx[11]==pl.tex[0] && D.s.tx[8]==pl.tex[1] && D.s.tx[9]==pl.tex[2] && D.s.tx[10]==pl.near_[0].map && D.s.sm[10][0]==3);
    CHECK(D.s.sm[11][D3DSAMP_SRGBTEXTURE]==305 && D.s.sm[8][D3DSAMP_SRGBTEXTURE]==105 && !D.s.sm[9][D3DSAMP_SRGBTEXTURE] && D.s.sm[11][0]==1);
    for(int i=0;i<224;i++) if(i!=197 && i!=199 && i!=206 && i!=207 && i!=210 && i!=211) CHECK(!memcmp(D.s.pc[i],before.pc[i],16));
    D.calls=0; CHECK(!plUnbind(&D,&o) && !memcmp(&before,&D.s,sizeof before) && a.refs==refs && !pl.bad);
    D.calls=0; plBind(&D,&holes,4,key,&o); int n=D.calls; plUnbind(&D,&o);
    for(int i=1;i<=n;i++) {
        D.calls=0; D.fail=i; HRESULT h=plBind(&D,&holes,4,key,&o); D.fail=0;
        CHECK(h && pl.bad && !o.n && !memcmp(&before,&D.s,sizeof before) && a.refs==refs);
        CHECK(ask(key,4,&on)==&plain && !on); pl.bad=0;
    }
    plRelease(); CHECK(!pl.tex[0] && !pl.nm);
    printf("plaster state: %d failing calls, all restored\n",n); return 0;
}
