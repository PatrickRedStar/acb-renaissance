/* Native CPU harness for sun.h, extracted by test_shadow_guard.py. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef int BOOL, HRESULT;
typedef unsigned UINT;
typedef unsigned char BYTE;
#define WINAPI
#define MAX_PATH 260
#define INVALID_FILE_ATTRIBUTES (-1)
#define D3DRTYPE_TEXTURE 3
#define D3DUSAGE_DEPTHSTENCIL 2
#define D3DFMT_D24X8 77
#define D3DFMT_D24S8 75
#define ab fabsf
#define Log(...) ((void)0)
#define DROP(x) do { if (x) { assert((x)->refs > 1); --(x)->refs; (x)=NULL; } } while (0)
#define IDirect3DPixelShader9_AddRef(x) (++(x)->refs)
#define IDirect3DPixelShader9_Release(x) (--(x)->refs)

typedef struct { int refs; } IDirect3DPixelShader9;
typedef IDirect3DPixelShader9 Shader;
typedef struct { UINT Width, Height, Usage, Format; } D3DSURFACE_DESC;
typedef struct { int refs, type, desc_error; D3DSURFACE_DESC desc; } IDirect3DBaseTexture9;
typedef IDirect3DBaseTexture9 IDirect3DTexture9;
typedef IDirect3DTexture9 Texture;
typedef struct { float f[96][4]; BOOL b[16]; } Constants;
typedef struct Dev Dev;
typedef struct { HRESULT (*GetPixelShader)(Dev *, Shader **); } VTable;
enum Op { READ_PS, READ_EDGE, READ_RAD, READ_BOOL, READ_15, READ_11,
          WRITE_EDGE, WRITE_RAD, WRITE_BOOL, WRITE_PS, NOP };
struct Dev {
    VTable *lpVtbl;
    Constants c;
    Shader *ps;
    Texture *tex[16];
    unsigned calls[NOP], fail[NOP]; /* bit i injects an error on the i-th call */
};
static Dev dev;
static Texture atlas, local;
static Shader orig, variant, overlay, overlay_variant;
static Shader *suCur, *suEff;
static int frameNo, smRestore, disabled, file_off, ready, runs;
static const char dir[] = "";
#define LB(i) (assert((i)==50), disabled)
static int GetFileAttributesA(const char *p) {
    assert(!strcmp(p,"soft_off"));
    return file_off ? 1 : INVALID_FILE_ATTRIBUTES;
}
static int failed(Dev *d, enum Op op) {
    assert(d->calls[op] < 32);
    return !!(d->fail[op] & (1u << d->calls[op]++));
}
static HRESULT get_ps(Dev *d, Shader **p) {
    if (failed(d,READ_PS)) return -1;
    *p=d->ps;
    if (*p) ++(*p)->refs;
    return 0;
}
static VTable table = {get_ps};
static HRESULT baseSP(Dev *d, Shader *ps) {
    if (failed(d,WRITE_PS)) return -1;
    if (ps) ++ps->refs;
    DROP(d->ps);
    d->ps=ps;
    return 0;
}
static Shader *sunOf(Dev *d, Shader *ps) {
    assert(d==&dev);
    return ps==&orig ? &variant : ps==&overlay ? &overlay_variant : ps;
}
static int softPre(Dev *d) {
    assert(d==&dev);
    if (ready<0) { smRestore=-7; return 0; }
    return ready;
}
static HRESULT IDirect3DDevice9_GetTexture(Dev *d, UINT slot, Texture **t) {
    assert(slot==11 || slot==15);
    if (failed(d,slot==15 ? READ_15 : READ_11)) return -1;
    *t=d->tex[slot];
    if (*t) ++(*t)->refs;
    return 0;
}
static int IDirect3DBaseTexture9_GetType(Texture *t) {
    return t->type;
}
static HRESULT IDirect3DTexture9_GetLevelDesc(Texture *t, UINT level, D3DSURFACE_DESC *out) {
    assert(!level);
    if (t->desc_error) return -1;
    *out=t->desc;
    return 0;
}
static HRESULT IDirect3DDevice9_GetPixelShaderConstantF(Dev *d, UINT reg, float *to, UINT count) {
    assert((reg==64 && count==2) || (reg==77 && count==10));
    if (failed(d,reg==64 ? READ_EDGE : READ_RAD)) return -1;
    memcpy(to,d->c.f+reg,count*sizeof d->c.f[0]);
    return 0;
}
static HRESULT IDirect3DDevice9_SetPixelShaderConstantF(Dev *d, UINT reg, const float *from, UINT count) {
    assert((reg==64 && count==2) || (reg==77 && count==1));
    if (failed(d,reg==64 ? WRITE_EDGE : WRITE_RAD)) return -1;
    memcpy(d->c.f+reg,from,count*sizeof d->c.f[0]);
    return 0;
}
static HRESULT IDirect3DDevice9_GetPixelShaderConstantB(Dev *d, UINT reg, BOOL *b, UINT count) {
    assert(reg==15 && count==1);
    if (failed(d,READ_BOOL)) return -1;
    *b=d->c.b[reg];
    return 0;
}
static HRESULT IDirect3DDevice9_SetPixelShaderConstantB(Dev *d, UINT reg, const BOOL *b, UINT count) {
    assert(reg==15 && count==1);
    if (failed(d,WRITE_BOOL)) return -1;
    d->c.b[reg]=*b;
    return 0;
}

#include "shadow_impl.h"

static void reset(void) {
    assert(!suPass && !suVariant && !scOn && !dev.ps);
    dev=(Dev){.lpVtbl=&table};
    orig.refs=variant.refs=overlay.refs=overlay_variant.refs=1;
    atlas=(Texture){1,D3DRTYPE_TEXTURE,0,{16384,4096,D3DUSAGE_DEPTHSTENCIL,D3DFMT_D24X8}};
    local=(Texture){1,D3DRTYPE_TEXTURE,0,{512,512,D3DUSAGE_DEPTHSTENCIL,D3DFMT_D24S8}};
    dev.tex[15]=&atlas;
    for (int i=0; i<96; ++i) for (int j=0; j<4; ++j) dev.c.f[i][j]=(float)(4*i+j);
    for (int i=0; i<15; ++i) dev.c.b[i]=i%2;
    memset(dev.c.f+64,0,2*sizeof dev.c.f[0]);
    dev.c.f[77][0]=0;
    dev.c.f[82][0]=1.f/118; dev.c.f[83][0]=1.f/25;
    dev.c.f[80][0]=1.f/11; dev.c.f[78][0]=.2f;
    dev.c.f[86][0]=16384; dev.c.f[86][1]=4096;
    ready=file_off=disabled=0;
    frameNo+=121;
    assert(!SunSet(&dev,&orig));
    assert(dev.ps==&orig && suCur==&orig && suEff==&variant);
    dev.calls[WRITE_PS]=0;
}

static void finish(void) {
    assert(!suPass && !suVariant && !scOn);
    sunForget();
    DROP(dev.ps);
    assert(orig.refs==1 && variant.refs==1 && overlay.refs==1 && overlay_variant.refs==1);
    assert(atlas.refs==1 && local.refs==1);
    ++runs;
}

static Constants expected(Constants c, int mask) {
    if (mask&1) for (int i=64; i<=65; ++i) for (int j=0; j<4; ++j)
        if (!c.f[i][j]) c.f[i][j]=i==64 ? .0022f : .9978f;
    if (mask&2) c.f[77][0]=2;
    if (mask&4) c.b[15]=1;
    return c;
}

static void queried(Shader *want) {
    Shader *got=NULL;
    assert(!psGet(&dev,&got) && got==want);
    DROP(got);
}

/* A layer may get, replace and restore a PS inside a protected draw. Its
   logical Get must not expose the active shadow variant. */
static void nested_draw(void) {
    Shader *saved=NULL;
    assert(!psGet(&dev,&saved) && saved==&orig);
    assert(!SunSet(&dev,&overlay) && dev.ps==&overlay_variant);
    queried(&overlay);
    assert(!SunSet(&dev,saved) && dev.ps==&variant);
    DROP(saved);
}

static void draw(int mask, int swapped) {
    Constants before=dev.c, inside=expected(before,mask);
    Shader *initial=dev.ps;
    int fixes=scFix;
    sunBegin(&dev);
    assert(!smRestore && scOn==mask && scFix==fixes+!!mask);
    assert(dev.ps==(swapped ? &variant : initial));
    assert(suPass==(swapped ? &orig : NULL) && suVariant==(swapped ? &variant : NULL));
    assert(!memcmp(&inside,&dev.c,sizeof inside));
    queried(initial);
    if (swapped) nested_draw();
    assert(!sunEnd(&dev) && dev.ps==initial);
    assert(!memcmp(&before,&dev.c,sizeof before));
    assert(!sunEnd(&dev)); /* no stale second rollback */
    finish();
}

static void states(void) {
    int start=scFix;
    reset(); draw(7,0); /* no soft map yet */
    reset(); dev.c.f[64][0]=.01f; dev.c.f[65][0]=.99f; draw(7,0);
    reset(); dev.c.b[15]=1; draw(3,0);
    reset(); dev.c.f[77][0]=3; draw(5,0);
    reset(); dev.c.b[15]=1; dev.c.f[77][0]=3; draw(0,0);
    reset(); dev.c.f[64][2]=.01f; draw(0,0);
    reset(); dev.c.f[65][3]=.99f; draw(0,0);
    reset(); dev.tex[15]=NULL; draw(0,0);
    reset(); dev.tex[11]=&local; local.desc.Usage=0; draw(0,0);
    reset(); assert(!baseSP(&dev,&overlay)); ready=1; draw(0,0);
    reset(); suEff=suCur; ready=1; draw(0,0);
    reset(); dev.c.f[78][0]=0; draw(0,0);
    reset(); dev.c.f[86][1]=0; draw(0,0);
    assert(scFix-start==4);
    reset(); ready=1; dev.tex[11]=&local; atlas.desc.Format=D3DFMT_D24S8; draw(7,1);
    reset(); ready=1; dev.c.b[15]=1; dev.tex[11]=&local; local.type=0; draw(3,1);
    assert(!dev.calls[READ_11]);
    reset(); ready=1; dev.c.f[77][0]=3; draw(5,1);
    reset(); ready=1; dev.c.f[65][2]=.995f; draw(0,1);
    reset(); ready=1; disabled=1; draw(0,0);
    reset(); ready=1; frameNo+=121; file_off=1; draw(0,0);
    reset(); ready=1; suEff=NULL; draw(0,0);
    reset(); assert(!baseSP(&dev,NULL)); ready=1; draw(0,0);
    reset(); atlas.type=0; draw(0,0);
    reset(); atlas.desc.Usage=0; draw(0,0);
    reset(); atlas.desc.Format=0; draw(0,0);
    reset(); atlas.desc.Width=4096; draw(0,0);
    reset(); atlas.desc.Height=1024; draw(0,0);
    reset(); atlas.desc_error=1; draw(0,0);
    reset(); dev.tex[11]=&local; local.desc.Format=0; draw(0,0);
    reset(); dev.c.f[86][0]=NAN; draw(0,0);
    reset(); dev.c.f[86][0]=-1; draw(0,0);
    reset(); dev.c.f[64][1]=NAN; draw(0,0);
    const int scales[]={82,83,80,78};
    const float reject[]={0,.0001f,10,-10,NAN,INFINITY};
    for (int s=0; s<4; ++s) {
        for (int j=0; j<6; ++j) {
            reset(); dev.c.f[scales[s]][0]=reject[j]; draw(0,0);
        }
        reset(); dev.c.f[scales[s]][0]=-.25f; draw(7,0);
    }
}

static void faults(void) {
    for (int op=READ_PS; op<=WRITE_BOOL; ++op) {
        reset(); dev.fail[op]=1; draw(0,0);
    }
    reset(); ready=1; dev.fail[WRITE_PS]=1; draw(7,0);
    for (int op=WRITE_EDGE; op<=WRITE_BOOL; ++op) {
        reset(); ready=1; dev.fail[op]=2; draw(7,1);
        assert(dev.calls[op]==3);
    }
    /* A persistent driver failure must be observable, even though a full
       restore cannot be guaranteed. Verify which registers remain dirty. */
    for (int op=WRITE_EDGE; op<=WRITE_BOOL; ++op) {
        reset(); ready=1; dev.fail[op]=6;
        Constants partial=expected(dev.c,1<<(op-WRITE_EDGE));
        sunBegin(&dev);
        assert(scOn==7 && suPass && !smRestore);
        assert(sunEnd(&dev)!=0 && dev.calls[op]==3 && dev.ps==&orig);
        assert(!memcmp(&partial,&dev.c,sizeof partial));
        finish();
    }
    reset(); ready=1; dev.fail[WRITE_PS]=2;
    Constants before=dev.c;
    sunBegin(&dev);
    assert(suPass && sunEnd(&dev)!=0 && !suCur && !suEff && dev.ps==&variant);
    assert(!memcmp(&before,&dev.c,sizeof before));
    finish();
    /* The failed setup rolls back before the draw. Its error travels via
       smRestore, distinct from sunEnd's return code. */
    reset(); ready=1; dev.fail[WRITE_BOOL]=1; dev.fail[WRITE_EDGE]=6;
    Constants partial=expected(dev.c,1);
    sunBegin(&dev);
    assert(smRestore && !suPass && !scOn && dev.ps==&orig);
    assert(!memcmp(&partial,&dev.c,sizeof partial));
    assert(!sunEnd(&dev));
    finish();
}

#ifdef ROME_DRAW
/* Use the prepared build's actual Draw and rpDraw functions. The middle of
   DrawX, resource cache, render states, texture binding and draw are doubles.
   The test exercises ordering and ownership, not the shader patch or sampler. */
typedef unsigned DWORD;
typedef int D3DPRIMITIVETYPE, INT;
enum { D3DPT_TRIANGLELIST=4, D3DRS_ALPHATESTENABLE, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE,
       D3DRS_ZFUNC, D3DZB_TRUE=1, D3DCMP_LESSEQUAL=4, D3DCMP_LESS=2, E_FAIL=-16 };
enum { RP_PS, RP_DEPTH, RP_WARMUP, RP_WIDE, RP_HEIGHT, RP_BIND, RP_SET, RP_DRAW };
#define IDirect3DDevice9_SetPixelShader SunSet
#define FAILED(h) ((h)<0)
#define SUCCEEDED(h) ((h)>=0)
typedef struct { int held; } RpBinding;
static struct { int mode,bad,seen[4],shown[4]; Shader *source,*variant; } rp;
static int fdOn, submissions, draw_result;
static int rpFamily(const DWORD *key) { return key[0]==1; }
static DWORD psHash(Shader *s) { return s==&orig ? 0x546f0258u : 0; }
static int rpSkip(int k, int reason) { assert(k==1 && reason==RP_DRAW); return 0; }
static int rpShader(Dev *d, Shader *wide) { return d==&dev && wide==&overlay; }
static Texture *wallMap(Dev *d, DWORD key) {
    assert(d==&dev && key==0x55b92664u);
    return &local;
}
static int rpBind(Dev *d, Texture *t, RpBinding *r) {
    assert(d==&dev && t==&local && !r->held);
    return r->held=1;
}
static int rpRestore(Dev *d, RpBinding *r) {
    assert(d==&dev && r->held);
    r->held=0;
    return 1;
}
static HRESULT IDirect3DDevice9_GetRenderState(Dev *d, int reg, DWORD *v) {
    assert(d==&dev);
    *v=reg==D3DRS_ALPHATESTENABLE ? 0 : reg==D3DRS_ZFUNC ? D3DCMP_LESSEQUAL : 1;
    return 0;
}
static HRESULT base(Dev *d,int t,int b,UINT mi,UINT nv,UINT s,UINT n) {
    assert(d==&dev && t==D3DPT_TRIANGLELIST && !b && !mi && nv==3 && !s && n==1);
    assert(scOn==7 && suPass==&orig && d->ps==&overlay_variant);
    queried(&overlay);
    ++submissions;
    return draw_result;
}
#include "paving_impl.h"

static HRESULT DrawX(Dev *d,int t,int b,UINT mi,UINT nv,UINT s,UINT n) {
#include "begin_impl.h"
    const DWORD keys[]={1};
    Shader *original=NULL;
    HRESULT result=0;
    assert(!psGet(d,&original) && original==&orig);
    assert(rpDraw(d,keys,original,&overlay,t,b,mi,nv,s,n,&result));
    DROP(original);
    return result;
}
/* Cloth interception is independent of the PS and is disabled in this fixture. */
#define NOAO
#define base0 base
#include "draw_impl.h"

static void layered(void) {
    enum { NORMAL, BASE_FAIL, PS_BACK_FAIL, SOFT_FAIL, RETRY, BOTH_FAIL, CONST_FAIL, COUNT };
    const int want[COUNT]={0,-11,E_FAIL,-7,0,-11,-1};
    for (int i=0; i<COUNT; ++i) {
        reset();
        memset(&rp,0,sizeof rp);
        rp.mode=2; rp.variant=&overlay;
        ready=i==SOFT_FAIL ? -1 : 1;
        draw_result=i==BASE_FAIL || i==BOTH_FAIL ? -11 : 0;
        fdOn=1; submissions=0;
        int dirty=i==BOTH_FAIL || i==CONST_FAIL;
        Constants after=expected(dev.c,dirty ? 1 : 0);
        if (i==PS_BACK_FAIL) dev.fail[WRITE_PS]=4;
        if (i==RETRY) dev.fail[WRITE_EDGE]=2;
        if (dirty) dev.fail[WRITE_EDGE]=6;
        assert(Draw(&dev,D3DPT_TRIANGLELIST,0,0,3,0,1)==want[i]);
        assert(!fdOn && submissions==(i!=SOFT_FAIL) && rp.bad==(i==PS_BACK_FAIL));
        assert(!memcmp(&after,&dev.c,sizeof after) && dev.ps==&orig);
        finish();
    }
    puts("CPU Rome 01 Draw + rpDraw OK (7 cases)");
}
#endif

int main(void) {
    states();
    faults();
#ifdef ROME_DRAW
    layered();
#endif
    printf("CPU shadow guard OK: %d cases, including recovery and persistent driver errors\n",runs);
    return 0;
}
