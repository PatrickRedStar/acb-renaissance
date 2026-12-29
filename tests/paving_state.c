/* CPU-only contract test for the live paving adapter. The shader is already
   cached. No compiled shader, Direct3D runtime or assets are required. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef unsigned DWORD, UINT, D3DSAMPLERSTATETYPE, D3DPRIMITIVETYPE;
typedef int INT, HRESULT;
enum { E_FAIL = -1, DRAW_FAILED = -2, UNTOUCHED = 19 };
#define FAILED(hr) ((hr) < 0)
#define SUCCEEDED(hr) ((hr) >= 0)
enum { D3DPT_TRIANGLELIST = 4, D3DTADDRESS_WRAP = 1, D3DTEXF_LINEAR = 2,
       D3DZB_TRUE = 1, D3DCMP_LESS = 2, D3DCMP_LESSEQUAL = 4 };
enum { D3DRS_ALPHATESTENABLE, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC };
enum { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER,
       D3DSAMP_MIPFILTER, D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE,
       SAMPLERS };
static const DWORD incoming[SAMPLERS] = { 2, 3, 1, 3, 1, 0x3f000000, 4, 1 };
static const DWORD paving[SAMPLERS] = { 1, 1, 2, 2, 2, 0, 0, 0 };
static const DWORD keys[][4] = {
    {0x672b6a85, 0xec862f5e, 0x55b92664, 0x329d5179},
    {0x672b6a85, 0xa4ab8819, 0x55b92664, 0x25beef0d},
    {0x672b6a85, 0x58cfcca4, 0x55b92664, 0xa81d52d0},
    {0x672b6a85, 0xbfd9f6bb, 0x55b92664, 0x019539dd}
};

typedef struct { int refs; DWORD hash; } Object;
typedef Object IDirect3DBaseTexture9, IDirect3DTexture9, IDirect3DPixelShader9;
static void retain(Object *o) { if (o) { assert(o->refs > 0); ++o->refs; } }
static void drop(Object *o) { if (o) { assert(o->refs > 0); --o->refs; } }
static void replace(Object **slot, Object *value) {
    retain(value);
    drop(*slot);
    *slot = value;
}
#define KEEP retain
#define UNKEEP drop
#define DROP drop
#define IDirect3DBaseTexture9_Release drop

enum Fault {
    NONE, READ_RENDER, READ_SAMPLER, READ_TEXTURE, SET_TEXTURE, SET_SAMPLER,
    SET_PS, DRAW, RESTORE_PS, RESTORE_TEXTURE, RESTORE_SAMPLER, NO_HEIGHT
};
typedef struct {
    Object orig, wide, variant, previous, height;
    Object *tex, *ps, *before;
    DWORD state[SAMPLERS], render[4];
    enum Fault fault, second;
    unsigned index;
    int calls, regular, faults, restoring, reads, writes;
} Dev;
static int fails(Dev *d, enum Fault fault) {
    if (fault != d->fault && fault != d->second) return 0;
    ++d->faults;
    return 1;
}
static HRESULT IDirect3DDevice9_GetRenderState(Dev *d, unsigned k, DWORD *out) {
    assert(k < 4);
    ++d->reads;
    if (k == d->index && fails(d, READ_RENDER)) return E_FAIL;
    *out = d->render[k];
    return 0;
}
static HRESULT IDirect3DDevice9_GetSamplerState(Dev *d, UINT s, UINT k, DWORD *out) {
    assert(s == 7 && k < SAMPLERS);
    ++d->reads;
    if (k == d->index && fails(d, READ_SAMPLER)) return E_FAIL;
    *out = d->state[k];
    return 0;
}
static HRESULT IDirect3DDevice9_GetTexture(Dev *d, UINT s, Object **out) {
    assert(s == 7);
    ++d->reads;
    if (fails(d, READ_TEXTURE)) return E_FAIL;
    *out = d->tex;
    retain(*out);
    return 0;
}
static HRESULT IDirect3DDevice9_SetTexture(Dev *d, UINT s, Object *value) {
    assert(s == 7 && (value == d->before || value == &d->height));
    ++d->writes;
    d->restoring = value == d->before;
    if (fails(d, d->restoring ? RESTORE_TEXTURE : SET_TEXTURE)) return E_FAIL;
    replace(&d->tex, value);
    return 0;
}
static HRESULT IDirect3DDevice9_SetSamplerState(Dev *d, UINT s, UINT k, DWORD value) {
    assert(s == 7 && k < SAMPLERS);
    assert(value == (d->restoring ? incoming[k] : paving[k]));
    ++d->writes;
    if (k == d->index && fails(d, d->restoring ? RESTORE_SAMPLER : SET_SAMPLER))
        return E_FAIL;
    d->state[k] = value;
    return 0;
}
static HRESULT IDirect3DDevice9_SetPixelShader(Dev *d, Object *value) {
    ++d->writes;
    if (value == &d->variant && fails(d, SET_PS)) return E_FAIL;
    if (value == &d->orig && fails(d, RESTORE_PS)) return E_FAIL;
    replace(&d->ps, value);
    return 0;
}
static Object *wallMap(Dev *d, DWORD key) {
    assert(key == 0x55b92664u);
    return fails(d, NO_HEIGHT) ? NULL : &d->height;
}
static HRESULT base(Dev *d, UINT t, INT b, UINT mi, UINT nv, UINT start, UINT n) {
    assert(t == D3DPT_TRIANGLELIST && b == -2 && mi == 2 && nv == 64 && start == 9 && n == 28);
    ++d->calls;
    if (d->ps == &d->wide) {
        ++d->regular;
        assert(d->tex == d->before && !memcmp(d->state, incoming, sizeof(incoming)));
    } else {
        assert(d->ps == &d->variant && d->tex == &d->height);
        assert(!memcmp(d->state, paving, sizeof(paving)));
    }
    return fails(d, DRAW) ? DRAW_FAILED : 0;
}

static int frameNo = 120, ready;
static const char *mode;
static DWORD GetEnvironmentVariableA(const char *name, char *out, DWORD cap) {
    assert(!strcmp(name, "ACB_PAVING") && strlen(mode) < cap);
    strcpy(out, mode);
    return (DWORD)strlen(mode);
}
static DWORD psHash(Object *o) { return o->hash; }
static int ripe(Object *o) { return o && ready; }
static void Log(const char *format, ...) { (void)format; }
static HRESULT IDirect3DPixelShader9_GetFunction(Object *o, void *p, UINT *n) {
    (void)o; (void)p; (void)n;
    assert(0 && "unexpected cache miss");
    return E_FAIL;
}
static HRESULT IDirect3DDevice9_CreatePixelShader(Dev *d, const DWORD *p, Object **out) {
    (void)d; (void)p; (void)out;
    assert(0 && "unexpected shader creation");
    return E_FAIL;
}

#define RP_OBSERVE_H
static unsigned sampled;
static void rpObserve(Dev *d,int k,INT b,UINT mi,UINT nv,UINT s,UINT n){
    assert(d->ps==&d->variant && d->tex==&d->height && k>=1 && k<=3);
    assert(b==-2 && mi==2 && nv==64 && s==9 && n==28);
    ++sampled;
}
#include "../next/paving/paving_d9.h"

static int cases;
static void setup(Dev *d, const char *setting, int empty) {
    ++cases;
    *d = (Dev){ .orig = {1, 0x546f0258u}, .wide = {1, 0x11120388u},
                .variant = {1, 0}, .previous = {1, 0}, .height = {1, 0},
                .render = {0, D3DZB_TRUE, 1, D3DCMP_LESSEQUAL} };
    memcpy(d->state, incoming, sizeof(incoming));
    d->before = empty ? NULL : &d->previous;
    replace(&d->tex, d->before);
    replace(&d->ps, &d->orig);
    mode = setting;
    ready = 1;
    rpInit();
    rp.source = &d->wide;
    KEEP(rp.source);
    rp.variant = &d->variant;
}
static void finish(Dev *d) {
    replace(&d->ps, NULL);
    replace(&d->tex, NULL);
    rpRelease();
    assert(d->orig.refs == 1 && d->wide.refs == 1 && d->variant.refs == 0);
    assert(d->previous.refs == 1 && d->height.refs == 1);
}
static int invoke(Dev *d, unsigned family, HRESULT *hr) {
    return rpDraw(d, keys[family], &d->orig, &d->wide, D3DPT_TRIANGLELIST,
                  -2, 2, 64, 9, 28, hr);
}
static void check_state(Dev *d, enum Fault lost) {
    assert(d->ps == (lost == RESTORE_PS ? &d->variant : &d->orig));
    assert(d->tex == (lost == RESTORE_TEXTURE ? &d->height : d->before));
    for (unsigned j = 0; j < SAMPLERS; ++j)
        assert(d->state[j] == (lost == RESTORE_SAMPLER && j == d->index ? paving[j] : incoming[j]));
    assert(d->previous.refs == 1 + (d->tex == &d->previous));
    assert(d->height.refs == 1 + (d->tex == &d->height));
    assert(d->orig.refs == 1 + (d->ps == &d->orig));
    assert(d->variant.refs == 1 + (d->ps == &d->variant));
    assert(d->wide.refs == 2);
}
/* Mirror the WIDE fallback at the call site. A failed submission counts as
   submitted and must never cause another attempt on the same geometry. */
static void submit(Dev *d, unsigned family, int active, HRESULT expected) {
    int prior = d->calls;
    HRESULT hr = UNTOUCHED;
    int handled = invoke(d, family, &hr);
    assert(handled == active && !rp.bad);
    check_state(d, NONE);
    if (!handled) {
        assert(hr == UNTOUCHED && prior == d->calls);
        assert(!IDirect3DDevice9_SetPixelShader(d, &d->wide));
        hr = base(d, D3DPT_TRIANGLELIST, -2, 2, 64, 9, 28);
        assert(!IDirect3DDevice9_SetPixelShader(d, &d->orig));
    }
    assert(hr == expected && d->calls == prior + 1);
    check_state(d, NONE);
}
static void recoverable(enum Fault fault, unsigned index) {
    Dev d;
    setup(&d, "2", 0);
    d.fault = fault;
    d.index = index;
    submit(&d, 0, fault == DRAW, fault == DRAW ? DRAW_FAILED : 0);
    assert(d.faults == 1 && d.regular == (fault != DRAW) && !rp.shown[1]);
    d.fault = NONE;
    submit(&d, 0, 1, 0);
    assert(rp.shown[1]);
    finish(&d);
}
static void fatal(enum Fault lost, unsigned index, int during_setup) {
    Dev d;
    setup(&d, "2", 0);
    d.fault = lost;
    d.second = during_setup ? SET_PS : NONE;
    d.index = index;
    HRESULT hr = UNTOUCHED;
    assert(invoke(&d, 0, &hr) && hr == E_FAIL && rp.bad && !rp.shown[1]);
    assert(d.calls == !during_setup && d.faults == 1 + during_setup);
    check_state(&d, lost);
    int reads = d.reads, writes = d.writes;
    hr = UNTOUCHED;
    assert(!invoke(&d, 0, &hr) && hr == UNTOUCHED);
    assert(d.reads == reads && d.writes == writes && d.calls == !during_setup);
    finish(&d);
}
int main(void) {
    Dev d;
    setup(&d,"2",0);
    submit(&d,0,1,0);
    assert(sampled==1);
    submit(&d,1,1,0);
    frameNo+=14;
    submit(&d,2,1,0);
    assert(sampled==1);
    ++frameNo;
    submit(&d,0,1,0);
    assert(sampled==1);
    submit(&d,1,1,0);
    assert(sampled==2);
    finish(&d);
    for (unsigned family = 0; family < 3; ++family) {
        setup(&d, "", family == 1);
        if (family == 2) d.render[D3DRS_ZFUNC] = D3DCMP_LESS;
        submit(&d, family, 1, 0);
        assert(!d.regular && rp.shown[family + 1]);
        finish(&d);
    }
    for (unsigned i = 0; i < 3; ++i) {
        setup(&d, ((const char *[]){"0", "1", "invalid"})[i], 0);
        submit(&d, 0, 0, 0);
        assert(rp.seen[1] == (i == 1) && !d.reads && d.writes == 2);
        finish(&d);
    }
    setup(&d, "2", 0);
    submit(&d, 3, 0, 0);
    ready = 0;
    submit(&d, 0, 0, 0);
    ready = 1;
    d.orig.hash = 0;
    submit(&d, 0, 0, 0);
    finish(&d);
    for (unsigned i = 0; i < 4; ++i) {
        setup(&d, "2", 0);
        d.render[i] = (DWORD[]){1, 0, 0, 3}[i];
        submit(&d, 0, 0, 0);
        finish(&d);
        recoverable(READ_RENDER, i);
    }
    recoverable(READ_TEXTURE, 0);
    recoverable(NO_HEIGHT, 0);
    recoverable(SET_TEXTURE, 0);
    recoverable(SET_PS, 0);
    recoverable(DRAW, 0);
    fatal(RESTORE_PS, 0, 0);
    fatal(RESTORE_TEXTURE, 0, 0);
    fatal(RESTORE_TEXTURE, 0, 1);
    for (unsigned i = 0; i < SAMPLERS; ++i) {
        recoverable(READ_SAMPLER, i);
        recoverable(SET_SAMPLER, i);
        fatal(RESTORE_SAMPLER, i, 0);
        fatal(RESTORE_SAMPLER, i, 1);
    }
    printf("paving_state OK (%d cases, %d sampler states, mock D3D9)\n", cases, SAMPLERS);
    return 0;
}
