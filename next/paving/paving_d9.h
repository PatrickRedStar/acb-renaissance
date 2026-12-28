/* WIDE mixed-ground draw only. The foliage draw inherits texture slots
   but is made separately, after unbinding the added height texture. */
#include "paving_shader.h"
#include "rp_observe.h"
static IDirect3DTexture9 *wallMap(Dev *,DWORD);
static struct {
    IDirect3DPixelShader9 *source,*variant;
    int mode,bad,seen[4],shown[4];
    unsigned skipped[4],observed,lastSample;
} rp;
static void rpRelease(void) {
    DROP(rp.variant); UNKEEP(rp.source);
    memset(&rp,0,sizeof(rp));
}
static void rpInit(void) {
    rpRelease();
    char mode[8]={0};
    DWORD n=GetEnvironmentVariableA("ACB_PAVING",mode,sizeof(mode));
    rp.mode=(!n || (n==1 && mode[0]=='2'))?2:(n==1 && mode[0]=='1'?1:0);
}
static int rpShader(Dev *d,IDirect3DPixelShader9 *source) {
    if(rp.bad || !source) return 0;
    if(rp.source==source) return ripe(rp.variant);
    /* Same length convention as the y6 psHash and sunOf paths. Some
       D3D9 implementations leave the supplied buffer size unchanged. */
    if(psHash(source)!=0x11120388u) return 0;
    static RpWord in[8192],out[RP_MAX];
    UINT length=sizeof(in);
    in[RP_IN-1]=0;
    if(IDirect3DPixelShader9_GetFunction(source,in,&length) || length<4*RP_IN) return 0;
    unsigned count=rpPatch(in,RP_IN,out,RP_MAX);
    if(!count) return 0;
    if(rp.variant) {
        /* WIDE can be evicted and recreated on the same device. */
        KEEP(source); UNKEEP(rp.source); rp.source=source;
        return ripe(rp.variant);
    }
    if(IDirect3DDevice9_CreatePixelShader(d,out,&rp.variant) || !rp.variant) {
        rp.bad=1; Log("PAVE failed=shader"); return 0;
    }
    KEEP(source); rp.source=source;
    Log("PAVE built=%d frame=%d",count,frameNo);
    return ripe(rp.variant);
}
typedef struct { IDirect3DBaseTexture9 *tex; DWORD old[8]; } RpBinding;
static const D3DSAMPLERSTATETYPE rpState[8]={
    D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,
    D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE,D3DSAMP_MIPMAPLODBIAS,D3DSAMP_MAXMIPLEVEL};
static int rpRestore(Dev *d,RpBinding *b) {
    HRESULT h=IDirect3DDevice9_SetTexture(d,7,b->tex);
    for(int j=0;j<8;j++) h|=IDirect3DDevice9_SetSamplerState(d,7,rpState[j],b->old[j]);
    if(b->tex) IDirect3DBaseTexture9_Release(b->tex);
    if(FAILED(h)) { rp.bad=1; Log("PAVE failed=restore"); return 0; }
    return 1;
}
static int rpBind(Dev *d,IDirect3DTexture9 *t,RpBinding *b) {
    const DWORD cfg[8]={D3DTADDRESS_WRAP,D3DTADDRESS_WRAP,D3DTEXF_LINEAR,D3DTEXF_LINEAR,
        D3DTEXF_LINEAR,0,0,0};
    for(int j=0;j<8;j++) if(IDirect3DDevice9_GetSamplerState(d,7,rpState[j],&b->old[j])) return 0;
    if(IDirect3DDevice9_GetTexture(d,7,&b->tex)) return 0;
    HRESULT h=IDirect3DDevice9_SetTexture(d,7,(IDirect3DBaseTexture9*)t);
    for(int j=0;j<8 && !h;j++) h=IDirect3DDevice9_SetSamplerState(d,7,rpState[j],cfg[j]);
    if(!h) return 1;
    rpRestore(d,b);
    return 0;
}
/* Record the first observation of each gate, including transient ones.
   A later successful draw supersedes a warm-up or cache miss. */
enum { RP_PS,RP_DEPTH,RP_WIDE,RP_WARMUP,RP_HEIGHT,RP_BIND,RP_SET,RP_DRAW };
static int rpSkip(int family,unsigned gate) {
    if(!(rp.skipped[family]&(1u<<gate))) {
        rp.skipped[family]|=1u<<gate;
        Log("PAVE skip=%d gate=%d frame=%d",family,gate,frameNo);
    }
    return 0;
}
/* Zero means caller must submit regular WIDE. Nonzero means already
   submitted or state restoration failed. Never double-submit geometry. */
static int rpDraw(Dev *d,const DWORD *key,IDirect3DPixelShader9 *original,
                  IDirect3DPixelShader9 *widePS,D3DPRIMITIVETYPE t,INT b,
                  UINT mi,UINT nv,UINT s,UINT n,HRESULT *result) {
    int k=rpFamily(key);
    if(!k || !rp.mode || rp.bad || t!=D3DPT_TRIANGLELIST || !original || !widePS) return 0;
    DWORD h=psHash(original);
    if(!rp.seen[k]) {
        rp.seen[k]=1;
        Log("PAVE candidate=%d ps=%x wide=%x frame=%d",k,h,psHash(widePS),frameNo);
    }
    if(rp.mode!=2) return 0;
    if(h!=0x546f0258u) return rpSkip(k,RP_PS);
    DWORD test,z,write,zfunc;
    if(IDirect3DDevice9_GetRenderState(d,D3DRS_ALPHATESTENABLE,&test) || test ||
       IDirect3DDevice9_GetRenderState(d,D3DRS_ZENABLE,&z) || z!=D3DZB_TRUE ||
       IDirect3DDevice9_GetRenderState(d,D3DRS_ZWRITEENABLE,&write) || !write ||
       IDirect3DDevice9_GetRenderState(d,D3DRS_ZFUNC,&zfunc) ||
       (zfunc!=D3DCMP_LESSEQUAL && zfunc!=D3DCMP_LESS)) return rpSkip(k,RP_DEPTH);
    if(!rpShader(d,widePS)) return rpSkip(k,rp.source==widePS?RP_WARMUP:RP_WIDE);
    IDirect3DTexture9 *height=wallMap(d,0x55b92664u);
    RpBinding old={0};
    if(!height) return rpSkip(k,RP_HEIGHT);
    if(!rpBind(d,height,&old)) {
        if(rp.bad) { *result=E_FAIL; return 1; }
        return rpSkip(k,RP_BIND);
    }
    if(IDirect3DDevice9_SetPixelShader(d,rp.variant)) {
        if(!rpRestore(d,&old)) { *result=E_FAIL; return 1; }
        return rpSkip(k,RP_SET);
    }
    *result=base(d,t,b,mi,nv,s,n);
    /* Sample the actual ground pass before the engine binds foliage.
       One read-only sample per material family and draw size. A later
       small draw can still qualify after an oversized first draw. */
    if(SUCCEEDED(*result) && rp.observed!=511u) {
        unsigned kind=n>768 || nv>2048 ? 2 : n>128 ? 1 : 0;
        unsigned bit=1u<<(3u*(k-1)+kind);
        if(!(rp.observed&bit) && (!rp.observed || (unsigned)frameNo-rp.lastSample>=15)) {
            rpObserve(d,k,b,mi,nv,s,n);
            rp.observed|=bit;
            rp.lastSample=(unsigned)frameNo;
        }
    }
    HRESULT back=IDirect3DDevice9_SetPixelShader(d,original);
    int restored=rpRestore(d,&old);
    if(back && restored) Log("PAVE failed=restore");
    if(!restored || back) { rp.bad=1; *result=E_FAIL; return 1; }
    if(FAILED(*result)) rpSkip(k,RP_DRAW);
    if(SUCCEEDED(*result) && !rp.shown[k]) {
        rp.shown[k]=1; Log("PAVE draw=%d frame=%d faces=%d",k,frameNo,n);
    }
    return 1;
}
