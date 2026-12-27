/* Render after lamp contact shadows and flame halos, before temporal AA.
   The AO pass owns all D3D state. It already holds the resolved depth. */
#include "waft_math.h"
#include "waft_code.h"
enum { wfVS = lPt+1, wfPS = lPt+2 };
_Static_assert(wfPS < sizeof(((AoR*)0)->r)/sizeof(void*), "light resource table");
_Static_assert(sizeof(WfVertex)==24,"XYZW TEX1");

static WfSource wfLast[wfMax];
static unsigned wfStamp;
static unsigned wfClock,wfAge[wfMax];
static float wfEye[3],wfForward[3];
static int wfCount;
static void wfMake(Dev *d, void **r) {
    wfCount=0;
    /* A failed optional shader must not disable the parent light pass.
       aoFree() releases both slots at Reset / detach. */
    if (IDirect3DDevice9_CreateVertexShader(d, WfVertexCode, (IDirect3DVertexShader9**)&r[wfVS]) ||
        IDirect3DDevice9_CreatePixelShader(d, WfPixelCode, (IDirect3DPixelShader9**)&r[wfPS])) {
        Log("waft unavailable");
    }
}

static int wfLight(Dev *d, IDirect3DSurface9 *dst, float night) {
    if (!(night>.02f) || cmF!=frameNo || aoF!=frameNo || aoZf!=frameNo ||
        !ltR->r[wfPS] || !ltR->r[wfVS] || !aoR->r[aZ] ||
        !(aoT[0]>.04f && aoT[1]>.04f && aoW && aoH)) { wfCount=0; return 0; }
    int fires=hsF==frameNo && nhs>0 && nhs<=40 ? nhs : 0;
    int lights=lsF==frameNo && nls>0 && nls<=32 ? nls : 0;
    if (!fires && !lights) { wfCount=0; return 0; }
    WfView view={{0},aoT[0],aoT[1],1.f/aoW,1.f/aoH};
    WfSource rank[wfMax+1]={0};
    unsigned clock=GetTickCount(),dt=clock-wfClock;
    int accepted[40]={0};
    float jump=0,turn=0;
    for (int j=0;j<3;j++) {
        float s = j<2 ? aoT[j] : 1;
        for (int i=0;i<3;i++) view.m[j*3+i]=cmW[4*j+i]*s;
        float delta=cmE[j]-wfEye[j];
        jump+=delta*delta;
        turn+=cmW[8+j]*wfForward[j];
        wfEye[j]=cmE[j]; wfForward[j]=cmW[8+j];
    }
    /* A skipped frame, pause, teleport or camera cut breaks continuity. */
    int previous=(unsigned)frameNo-wfStamp==1u && dt<=120u && jump<4 && turn>.5f ? wfCount:0;
    /* haloNote only reports additive flame draws on the main target.
       Positions are already in view space, sizes in scene units. */
    for (int i=0;i<fires;i++) {
        Hal *h=&Hs[i];
        if (!(h->r>=0 && h->r<2.8f)) continue;
        float radius=wfClip(1.7f*h->r);
        WfSource p={{h->x,h->y,h->z},{1,.48f,.17f},
                    .52f+.67f*radius,night*(.47f+.53f*radius),0,0,1,{0},0};
        wfWorld(&p,&view,cmE);
        accepted[i]=wfOffer(rank,&view,p,wfLast,previous);
    }
    /* Lamp IDs are unstable across draw ordering. Anchor motion to their
       world coordinates, not to the loop index or frame number. */
    for (int i=0;i<lights;i++) {
        Lmp *l=&Ls[i];
        if (!(l->c[0]>.02f && l->c[0]>l->c[2] && l->c[0]>.85f*l->c[1])) continue;
        WfSource p={0};
        float r=l->c[0], warm=wfSmooth((1-l->c[2]/r)*1.75f);
        p.gain=night*warm*wfClip(lum3(l->c)/(l->amb+.1f));
        p.size=.58f+.48f*wfClip(l->p[3]/36);
        p.rgb[0]=1; p.rgb[1]=.28f+.50f*wfClip(l->c[1]/r);
        p.rgb[2]=.10f+.36f*wfClip(l->c[2]/r);
        for(int j=0;j<3;j++) p.world[j]=l->p[j];
        p.phase=wfPhase(p.world);
        for (int j=0;j<3;j++) {
            const float *row=cmW+4*j;
            p.xyz[j]=(row[0]*l->p[0]+row[1]*l->p[1]+row[2]*l->p[2]+row[3])*(j<2 ? aoT[j] : 1);
        }
        /* Flame already present at the point light, don't double its glow. */
        for (int j=0;j<fires;j++) if(accepted[j]) {
            float x=p.xyz[0]-Hs[j].x,y=p.xyz[1]-Hs[j].y,z=p.xyz[2]-Hs[j].z;
            p.gain*=wfSmooth((x*x+y*y+z*z-.09f)*2);
        }
        wfOffer(rank,&view,p,wfLast,previous);
    }
    wfStamp=(unsigned)frameNo; wfCount=0;
    if (!(rank[0].score>0)) return 0;
    static WfVertex vertices[wfQuads*6];
    static const DWORD Q[][2]={
        {D3DRS_ALPHABLENDENABLE,TRUE},{D3DRS_BLENDOP,D3DBLENDOP_ADD},
        {D3DRS_SEPARATEALPHABLENDENABLE,FALSE},{D3DRS_SRCBLEND,D3DBLEND_INVDESTCOLOR},
        {D3DRS_DESTBLEND,D3DBLEND_ONE},{D3DRS_COLORWRITEENABLE,7}
    };
    unsigned age[wfMax];
    float gain[wfMax];
    wfClock=clock;
    wfEnvelope(rank,wfLast,previous,wfAge,dt,age,gain);
    int touched=0, fault=0;
    for (int i=0;i<wfMax && rank[i].score>0;i++) {
        float c[8];
        int count=wfBuild(&view,&rank[i],rank[wfMax].score,clock,vertices,c);
        if (!count) continue;
        for(int j=4;j<7;j++) c[j]*=gain[i];
        if (!touched) {
            touched=1;
            HRESULT hr=0;
            for (int j=0;j<6;j++) hr |= IDirect3DDevice9_SetRenderState(d,Q[j][0],Q[j][1]);
            for (int j=0;j<4;j++) hr |= IDirect3DDevice9_SetTexture(d,j,0);
            hr |= IDirect3DDevice9_SetRenderTarget(d,0,dst);
            hr |= IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)aoR->r[aZ]);
            hr |= IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
            hr |= IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
            hr |= IDirect3DDevice9_SetVertexShader(d,(IDirect3DVertexShader9*)ltR->r[wfVS]);
            hr |= IDirect3DDevice9_SetPixelShader(d,(IDirect3DPixelShader9*)ltR->r[wfPS]);
            if (FAILED(hr)) { fault=9; break; }
        }
        if (FAILED(IDirect3DDevice9_SetPixelShaderConstantF(d,4,c,2))) { fault=10; break; }
        if (FAILED(baseU(d,D3DPT_TRIANGLELIST,count/3,vertices,sizeof(WfVertex)))) { fault=11; break; }
        wfAge[wfCount]=age[i];
        wfLast[wfCount++]=rank[i];
        /* Evidence of successful submission, independent of fragments
           surviving scene depth. No sampling or log I/O in steady state. */
        static unsigned wfSeen;
        unsigned kind=rank[i].fire ? 1u:0u;
        if (!(wfSeen & (1u<<kind))) {
            int hot=0;
            if (kind) for (int j=0;j<count;j+=6) hot+=vertices[j].power<0;
            if (!kind || hot) {
                wfSeen|=1u<<kind;
                Log("WAFT source=%d frame=%d embers=%d triangles=%d",kind,frameNo,hot,count/3);
            }
        }
        static unsigned wfDraws;
        if(++wfDraws==1 || wfDraws%3600==0)
            Log("ATMOS draw=%d frame=%d triangles=%d",wfDraws,frameNo,count/3);
    }
    if (touched) {
        HRESULT hr=IDirect3DDevice9_SetVertexShader(d,(IDirect3DVertexShader9*)aoR->r[aVS]);
        hr |= IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,FALSE);
        hr |= IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE,15);
        hr |= IDirect3DDevice9_SetTexture(d,0,0);
        if (FAILED(hr)) fault=12;
    }
    if (fault) wfCount=0;
    return fault;
}
