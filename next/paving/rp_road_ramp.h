/* Isolated two-placement experiment. One render thread, no recursive draws.
   Include rp_observe.h first. Keep the zeroed bank off the stack and close
   it before device reset. Does not change the default game path. */
#ifndef RP_ROAD_RAMP_H
#define RP_ROAD_RAMP_H
#include "rp_road_device.h"
#include "rp_road_fade.h"
#include "rp_road_vs.h"
#include <math.h>

typedef struct { float p[3],n[3],t[3]; } RpFlatVertex;
typedef struct {
    RpRoadCache mesh;
    RpRoadFade fade;
    IDirect3DVertexBuffer9 *flat;
    float world[12];
    unsigned seen;
} RpSite;
typedef struct {
    Dev *device;
    IDirect3DVertexShader9 *shader;
    IDirect3DVertexDeclaration9 *layout;
    RpSite site[2];
    unsigned frame,step,spent,turn,missed,reserved;
    int bad;
} RpBank;

static void rpSiteClose(RpSite *s) {
    if(s->flat) IDirect3DVertexBuffer9_Release(s->flat);
    s->flat=NULL;
    rpRoadReset(&s->mesh);
    memset(&s->fade,0,sizeof s->fade);
    s->seen=0;
}
static void rpBankClose(RpBank *b) {
    for(int i=0;i<2;i++) rpSiteClose(b->site+i);
    if(b->layout) IDirect3DVertexDeclaration9_Release(b->layout);
    if(b->shader) IDirect3DVertexShader9_Release(b->shader);
    b->shader=NULL; b->layout=NULL; b->device=NULL;
    b->frame=b->step=b->spent=b->turn=0;
    b->bad=0;b->missed=b->reserved=0;
}

static int rpBankOpen(RpBank *b,Dev *d) {
    static const D3DVERTEXELEMENT9 el[]={
#define RP_ATTR(field,type,use,i) {0,offsetof(RpRoadVertex,field),D3DDECLTYPE_FLOAT##type,0,D3DDECLUSAGE_##use,i}
        RP_ATTR(p,4,POSITION,0),RP_ATTR(uv,2,TEXCOORD,0),RP_ATTR(normal,4,NORMAL,0),
        RP_ATTR(tangent,4,TANGENT,0),RP_ATTR(light,1,TEXCOORD,4),RP_ATTR(color,4,COLOR,0),
#undef RP_ATTR
        {1,offsetof(RpFlatVertex,p),D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,5},
        {1,offsetof(RpFlatVertex,n),D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,6},
        {1,offsetof(RpFlatVertex,t),D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,7},
        D3DDECL_END()};
    IDirect3DVertexShader9 *vs=NULL;
    DWORD words[RP_ROAD_VS_WORDS];
    UINT length=0;
    int ok=!IDirect3DDevice9_GetVertexShader(d,&vs) && vs &&
        !vs->lpVtbl->GetFunction(vs,NULL,&length) && length==458*4 &&
        !vs->lpVtbl->GetFunction(vs,words,&length) && length==458*4 &&
        rpRoadProgram(words,RP_ROAD_VS_WORDS,words,458)==RP_ROAD_VS_WORDS;
    if(vs) IDirect3DVertexShader9_Release(vs);
    if(!ok || IDirect3DDevice9_CreateVertexShader(d,words,&b->shader) ||
       IDirect3DDevice9_CreateVertexDeclaration(d,el,&b->layout)) {
        rpBankClose(b);
        return 0;
    }
    b->device=d;
    return 1;
}

/* Same barycentrics as rpRoadFace at amplitude zero. Only the three
   changing XYZ attributes are needed. Both W weights, UV, tint, sign and
   AO continue to come exclusively from the primary vertex buffer. */
static void rpFlatFace(const SwInput *src,unsigned face,int div,RpFlatVertex *dst) {
    const SwU16 *ii=src->ix+3*face;
    const SwVertex *a=src->v+ii[0],*b=src->v+ii[1],*c=src->v+ii[2];
    float inv=1.f/div;
    for(int y=0;y<=div;y++) for(int x=0;x<=div-y;x++,dst++) {
#define RP_FLAT(q) swMix(a->q,b->q,c->q,div-y-x,x,y,inv)
        for(int j=0;j<3;j++) {
            dst->p[j]=8.f*RP_FLAT(p[j]);
            dst->n[j]=RP_FLAT(normal[j]);
            dst->t[j]=RP_FLAT(tangent[j]);
        }
#undef RP_FLAT
    }
}

static int rpSiteStep(RpSite *s,Dev *d,unsigned *spent) {
    RpRoadCache *c=&s->mesh;
    const SwPlan *m=&c->profile.mesh;
    /* Isolate the three allocations. The bank shares a two-stream
       declaration and never needs the old single-stream one. */
    if(!c->vb) return !IDirect3DDevice9_CreateVertexBuffer(d,
        m->vertices*sizeof(RpRoadVertex),0,0,D3DPOOL_MANAGED,&c->vb,NULL);
    if(!s->flat) return !IDirect3DDevice9_CreateVertexBuffer(d,
        m->vertices*sizeof(RpFlatVertex),0,0,D3DPOOL_MANAGED,&s->flat,NULL);
    if(!c->ib) return !IDirect3DDevice9_CreateIndexBuffer(d,
        m->indices*sizeof(SwU16),0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&c->ib,NULL);
    unsigned first=c->done;
    if(!rpRoadSlice(c)) return 0;
    unsigned bytes=m->vpf*sizeof(RpFlatVertex);
    *spent=(c->done-first)*m->vpf;
    void *p=NULL;
    if(!s->flat || IDirect3DVertexBuffer9_Lock(s->flat,first*bytes,(c->done-first)*bytes,&p,0))
        return 0;
    if(p) for(unsigned i=first;i<c->done;i++)
        rpFlatFace(&c->input,i,m->div,(RpFlatVertex*)p+(i-first)*m->vpf);
    return !IDirect3DVertexBuffer9_Unlock(s->flat) && p!=NULL;
}

#ifndef RP_RAMP_FAULT
#define RP_RAMP_FAULT(n) 0
#define RP_RAMP_FAULT_LOCAL
#endif
typedef struct {
    RpBank *bank;
    RpSite *site;
    RpRoadEmit draw;
    float weight;
    int submitted;
} RpEmission;

/* rpRoadBind keeps the original IB, streams, declaration and sampler. Its
   callback also restores the original VS and all four lanes of c255. */
static RpEmission *rpEmission;
static HRESULT rpSubmitRamp(Dev *d,UINT nv,UINT faces) {
    RpEmission *e=rpEmission;
    IDirect3DVertexShader9 *original=NULL;
    float prev[4],next[4],bias=e->weight*.125f;
    DWORD bits=0;
    memcpy(&bits,&bias,sizeof bits);
    if(IDirect3DDevice9_GetVertexShader(d,&original) || !original) return E_FAIL;
    HRESULT hr=IDirect3DDevice9_GetVertexShaderConstantF(d,255,prev,1);
    if(SUCCEEDED(hr)) {
        memcpy(next,prev,sizeof next);
        next[0]=1.f-e->weight;
        hr=RP_RAMP_FAULT(1)?E_FAIL:IDirect3DDevice9_SetStreamSource(d,1,e->site->flat,0,sizeof(RpFlatVertex));
        if(SUCCEEDED(hr)) hr=RP_RAMP_FAULT(2)?E_FAIL:IDirect3DDevice9_SetVertexShader(d,e->bank->shader);
        if(SUCCEEDED(hr)) hr=RP_RAMP_FAULT(3)?E_FAIL:IDirect3DDevice9_SetVertexShaderConstantF(d,255,next,1);
        if(SUCCEEDED(hr)) hr=RP_RAMP_FAULT(4)?E_FAIL:IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,bits);
        if(SUCCEEDED(hr)) {
            e->submitted=1;
            hr=e->draw(d,nv,faces);
        }
        HRESULT back=IDirect3DDevice9_SetVertexShaderConstantF(d,255,prev,1);
        HRESULT restore=IDirect3DDevice9_SetVertexShader(d,original);
        if(FAILED(restore)) hr=restore;
        if(FAILED(back)) hr=back;
    }
    IDirect3DVertexShader9_Release(original);
    return hr;
}
#ifdef RP_RAMP_FAULT_LOCAL
#undef RP_RAMP_FAULT_LOCAL
#undef RP_RAMP_FAULT
#endif

static HRESULT rpSendWeight(RpBank *b,Dev *d,RpSite *s,float weight,RpRoadEmit emit,int *submitted) {
    *submitted=0;
    if(rpEmission || !emit || !s->flat || s->mesh.done!=s->mesh.input.faces ||
       b->device!=d || b->bad || !(weight>=0 && weight<=1)) return E_FAIL;
    RpEmission call={b,s,emit,weight,0};
    rpEmission=&call;
    SwPlan *m=&s->mesh.profile.mesh;
    int entered=0;
    HRESULT hr=rpRoadBind(d,s->mesh.vb,s->mesh.ib,b->layout,m->vertices,m->indices/3,
                          rpSubmitRamp,&entered);
    rpEmission=NULL;
    *submitted=call.submitted;
    if(FAILED(hr) || !entered || !call.submitted) {
        b->bad=1;
        return FAILED(hr)?hr:E_FAIL;
    }
    return hr;
}

static float rpRange(const SwPlan *m,const RpRoadCamera *cam) {
    /* Bound the whole placement, not just its closest corner. Model axes
       have unit scale by rpRoadRead. Reserve a margin inside the near gate. */
    float far2=0;
    for(int j=0;j<3;j++) {
        float eye=0;
        for(int i=0;i<3;i++) eye+=(cam->worldEye[i]-cam->world[4*i+3])*cam->world[4*i+j];
        float a=eye-m->lo[j],b=eye-m->hi[j];
        far2+=a*a>b*b?a*a:b*b;
    }
    return far2>1.f?sqrtf(far2)-1.f:0.f;
}

static enum RpRoadStatus rpRampRoute(RpBank *b,Dev *d,const RpRoadRequest *q,
                                     RpRoadEmit emit,int *submitted,HRESULT *result,float *weight) {
    *submitted=0; *result=S_FALSE; *weight=0;
    if(!d || !q || !emit || rpEmission) return RR_SKIP;
    if(b->device && b->device!=d) rpBankClose(b);
    if(b->bad) { *result=E_FAIL; return RR_ERROR; }
    if(b->frame!=q->frame) { b->frame=q->frame; b->step=b->spent=0; }
    RpRoadSource *probe=&b->site[0].mesh.probe;
    RpRoadCamera cam;
    if(!rpRoadRead(d,q,probe,&cam)) return RR_SKIP;
    if(!b->device && !rpBankOpen(b,d)) return RR_SKIP;
    int found=-1,freeSlot=-1;
    unsigned oldest=0;
    for(int k=0;k<2;k++) {
        RpSite *s=b->site+k;
        RpRoadCache *c=&s->mesh;
        if(!c->current.nv) { freeSlot=k; oldest=~0u; continue; }
        if(!memcmp(s->world,cam.world,sizeof s->world)) {
            if(k) memcpy(&c->probe,probe,sizeof *probe);
            if(rpRoadSame(c,q->height)) { found=k; break; }
        }
        unsigned gap=q->frame-s->seen;
        if(gap>8 && gap>oldest) { freeSlot=k; oldest=gap; }
    }
    int id=found>=0?found:freeSlot;
    if(id<0) return RR_SKIP; /* do not evict a recently visible neighbour */
    RpSite *s=b->site+id,*other=b->site+(1-id);
    RpRoadCache *c=&s->mesh;
    if(found>=0) {
        if(!rpRoadNear(&c->input,&cam)) {
            memset(&s->fade,0,sizeof s->fade);
            return RR_SKIP;
        }
        s->seen=q->frame;
    }
    if(found<0 || c->done<c->input.faces) {
        /* Reserve one planning, allocation or paired upload step for the
           whole frame. Give an overlooked neighbour first chance next time.
           A missing neighbour can cause at most one skipped frame. */
        if(b->step) {
            if(b->turn==(unsigned)id) { b->missed=q->frame; b->reserved=(unsigned)id+1; }
            return RR_WAIT;
        }
        int competing=other->mesh.current.nv && other->mesh.done<other->mesh.input.faces &&
                      q->frame-other->seen<=1;
        if(b->turn!=(unsigned)id && (competing ||
            (b->reserved==b->turn+1 && q->frame-b->missed==1))) return RR_WAIT;
        b->step=1; b->turn=1u-(unsigned)id; b->reserved=0;
        if(found<0) {
            rpSiteClose(s);
            int split=probe->stride==24;
            if(!rpUnpack(&c->input,probe->v,probe->nv*probe->stride,probe->stride,
                         split?probe->aux:NULL,split?4*probe->nv:0,probe->i,6*probe->faces,
                         probe->nv,probe->faces) || !rpRoadNear(&c->input,&cam) ||
               !rpRoadPlan(&c->input,&c->profile,probe->scale[0],probe->scale[1],probe->gain,probe->bias))
                return RR_SKIP;
            memcpy(&c->current,probe,sizeof *probe);
            memcpy(c->field,q->height,sizeof c->field);
            memcpy(s->world,cam.world,sizeof s->world);
            s->seen=q->frame;
        } else if(!rpSiteStep(s,d,&b->spent)) {
            rpSiteClose(s); return RR_SKIP;
        }
        c->stamp=q->frame;
        return RR_WAIT;
    }
    if(c->stamp==q->frame) return RR_WAIT;
    if(!c->raised) return RR_SKIP;
    *weight=rpRoadVisibleWeight(&s->fade,q->frame,rpRange(&c->profile.mesh,&cam));
    if(!(*weight>0)) return RR_SKIP;
    *result=rpSendWeight(b,d,s,*weight,emit,submitted);
    return FAILED(*result)?RR_ERROR:RR_DRAW;
}
#endif
