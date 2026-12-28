/* Experimental D3D9 adapter, not linked to the installed renderer.
   Call from a single render thread, at the unmodified WIDE draw only.
   Include rp_observe.h first. Store one zero-initialized RpRoadCache
   outside the stack. On reset or teardown call rpRoadReset. */
#ifndef RP_ROAD_DEVICE_H
#define RP_ROAD_DEVICE_H
#include <stddef.h>
#include <string.h>
#include "paving_shader.h"
#include "rp_unpack.h"
#include "rp_road_bind.h"

enum { RP_ROAD_SLICE=2600 };
typedef struct {
    /* Known keys and matched, borrowed bindings from the caller. */
    DWORD keys[4];
    IDirect3DBaseTexture9 *expected[4];
    const SwU8 *height; /* 256 x 256, four passes in total, see rpRoadFinishField */
    D3DPRIMITIVETYPE primitive;
    INT base;
    UINT first,vertices,start,faces,frame;
} RpRoadRequest;

/* Finish preprocessing once outside the draw, after the common filter
   has been applied to a private 256 x 256 copy. Never touch the L8 source. */
static void rpRoadFinishField(SwU8 *data) {
    for(int i=1;i<4;i++) rpRoadSmooth(data);
}

typedef struct {
    UINT stride,nv,faces;
    DWORD keys[4];
    float scale[2],other[2],gain,bias,ao[3];
    BYTE v[SW_LIMIT*28],aux[SW_LIMIT*4],i[SW_MAXF*6];
} RpRoadSource;
typedef struct { float worldEye[4],world[12],clipW[4]; } RpRoadCamera;
typedef struct {
    Dev *device;
    RpRoadSource current,probe;
    SwInput input;
    RpRoad profile;
    SwU8 field[SW_SIDE*SW_SIDE];
    IDirect3DVertexBuffer9 *vb;
    IDirect3DIndexBuffer9 *ib;
    IDirect3DVertexDeclaration9 *decl;
    UINT done,slices,raised,stamp;
    int stamped,poison;
} RpRoadCache;

enum RpRoadStatus {
    RR_SKIP,   /* ineligible draw, use ordinary path */
    RR_WAIT,   /* building, use ordinary path */
    RR_DRAW,   /* already submitted successfully */
    RR_ERROR   /* never issue the same draw twice, propagate HRESULT */
};

static void rpRoadDrop(RpRoadCache *c) {
    if(c->vb) IDirect3DVertexBuffer9_Release(c->vb);
    if(c->ib) IDirect3DIndexBuffer9_Release(c->ib);
    if(c->decl) IDirect3DVertexDeclaration9_Release(c->decl);
    c->vb=NULL; c->ib=NULL; c->decl=NULL;
    c->done=c->slices=c->raised=0;
    c->current.nv=0;
}
static void rpRoadReset(RpRoadCache *c) {
    rpRoadDrop(c);
    c->device=NULL;
    c->poison=c->stamped=0;
}

/* Only accept whole read-capable, ordinary managed buffers. Never map
   WRITEONLY memory, mixed ranges, spare vertex capacity or a partial IB. */
static int rpRoadReadVB(Dev *d,UINT stream,UINT stride,UINT count,BYTE *dst) {
    IDirect3DVertexBuffer9 *vb=NULL;
    D3DVERTEXBUFFER_DESC desc;
    UINT off,step;
    void *p=NULL;
    int ok=!IDirect3DDevice9_GetStreamSource(d,stream,&vb,&off,&step) && !off && step==stride;
    if(ok && stride) {
        ok=vb && !IDirect3DVertexBuffer9_GetDesc(vb,&desc) && desc.Pool==D3DPOOL_MANAGED &&
           desc.Type==D3DRTYPE_VERTEXBUFFER && !desc.Usage && desc.Format==D3DFMT_VERTEXDATA &&
           desc.Size==count*stride && !IDirect3DVertexBuffer9_Lock(vb,0,desc.Size,&p,D3DLOCK_READONLY);
        if(ok) {
            if(p) memcpy(dst,p,desc.Size);
            ok=!IDirect3DVertexBuffer9_Unlock(vb) && p!=NULL;
        }
    } else if(!stride && vb) ok=0;
    if(vb) IDirect3DVertexBuffer9_Release(vb);
    return ok;
}
static int rpRoadReadIB(Dev *d,UINT faces,BYTE *dst) {
    IDirect3DIndexBuffer9 *ib=NULL;
    D3DINDEXBUFFER_DESC desc;
    void *p=NULL;
    int ok=!IDirect3DDevice9_GetIndices(d,&ib) && ib && !IDirect3DIndexBuffer9_GetDesc(ib,&desc) &&
        desc.Pool==D3DPOOL_MANAGED && !desc.Usage && desc.Type==D3DRTYPE_INDEXBUFFER &&
        desc.Format==D3DFMT_INDEX16 && desc.Size==faces*6 &&
        !IDirect3DIndexBuffer9_Lock(ib,0,desc.Size,&p,D3DLOCK_READONLY);
    if(ok) {
        if(p) memcpy(dst,p,desc.Size);
        ok=!IDirect3DIndexBuffer9_Unlock(ib) && p!=NULL;
    }
    if(ib) IDirect3DIndexBuffer9_Release(ib);
    return ok;
}
static int rpRoadWide(Dev *d) {
    /* No inserted parallax, no shadow-rewritten or otherwise replaced PS.
       GetFunction must never write beyond the local program buffer. */
    IDirect3DPixelShader9 *ps=NULL;
    DWORD code[RP_IN];
    UINT bytes=0;
    int ok=!IDirect3DDevice9_GetPixelShader(d,&ps) && ps &&
           !ps->lpVtbl->GetFunction(ps,NULL,&bytes) && bytes==sizeof(code) &&
           !ps->lpVtbl->GetFunction(ps,code,&bytes) && bytes==sizeof(code) &&
           rpHash(code,RP_IN)==0x11120388u;
    if(ps) IDirect3DPixelShader9_Release(ps);
    return ok;
}

static int rpRoadRead(Dev *d,const RpRoadRequest *q,RpRoadSource *s,RpRoadCamera *cam) {
    if(!q->height || !rpFamily(q->keys) || q->primitive!=D3DPT_TRIANGLELIST ||
       q->base || q->first || q->start || q->vertices<3 || q->vertices>SW_LIMIT ||
       !q->faces || q->faces>SW_MAXF) return 0;
    static const D3DRENDERSTATETYPE state[]={D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,
        D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_COLORWRITEENABLE,D3DRS_DEPTHBIAS,
        D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_STENCILENABLE,D3DRS_CLIPPLANEENABLE};
    DWORD r[10],bias,mip;
    for(int i=0;i<10;i++) if(IDirect3DDevice9_GetRenderState(d,state[i],&r[i])) return 0;
    if(r[0]!=D3DZB_TRUE || !r[1] || (r[2]!=D3DCMP_LESSEQUAL && r[2]!=D3DCMP_LESS) ||
       r[3] || r[4] || (r[5]&7)!=7 || r[6] || r[7] || r[8] || r[9] ||
       IDirect3DDevice9_GetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,&bias) || bias ||
       IDirect3DDevice9_GetSamplerState(d,0,D3DSAMP_MIPFILTER,&mip) || mip!=D3DTEXF_LINEAR) return 0;
    for(int i=0;i<4;i++) {
        IDirect3DBaseTexture9 *tex=NULL;
        int ok=q->expected[i] && !IDirect3DDevice9_GetTexture(d,i,&tex) && tex==q->expected[i];
        if(tex) IDirect3DBaseTexture9_Release(tex);
        if(!ok) return 0;
    }
    UINT freq=0;
    for(int i=0;i<2;i++) if(IDirect3DDevice9_GetStreamSourceFreq(d,i,&freq) || freq!=1) return 0;
    UINT bytes=0,decl[6]={0},extent[2]={0};
    BOOL deform=TRUE;
    if(!rpRoadWide(d) || rpObsVS(d,&bytes)!=0xeccbb5a1u || bytes!=1832 ||
       IDirect3DDevice9_GetVertexShaderConstantB(d,15,&deform,1) || deform ||
       !rpObsDecl(d,decl,extent) || decl[0]!=0x700 || decl[1]!=0x508 ||
       decl[2]!=0x50c || decl[3]!=0x910) return 0;
    int split=decl[4]==0x10400 && decl[5]==0x414;
    if(!split && !(decl[4]==0x818 && decl[5]==0x814)) return 0;
    float scale[4],mix[12],ao[4],wide[4];
    if(IDirect3DDevice9_GetVertexShaderConstantF(d,100,scale,1) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,81,ao,1) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,8,cam->world,3) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,3,cam->clipW,1) ||
       IDirect3DDevice9_GetPixelShaderConstantF(d,12,cam->worldEye,1) ||
       IDirect3DDevice9_GetPixelShaderConstantF(d,216,wide,1) ||
       IDirect3DDevice9_GetPixelShaderConstantF(d,128,mix,3)) return 0;
    for(int i=0;i<4;i++) if(!(wide[i]>=0 && wide[i]<=1)) return 0;
    float direction=0;
    for(int i=0;i<3;i++) direction+=cam->clipW[i]*cam->clipW[i];
    if(!(direction>.998f && direction<1.002f)) return 0;
    for(int i=0;i<2;i++)
        if(!(mix[i]>-256 && mix[i]<256 && mix[i]!=0)) return 0;
    /* If max/saturate can switch branches within a face, interpolation
       of the old AO output differs from shading more vertices. Require
       the entire [0,1] interval to be in the same linear region. */
    for(int i=0;i<2;i++) {
        float a=ao[0]*i+ao[1];
        if(!(a>=0 && a<=1 && a>=ao[2])) return 0;
    }
    if(!(ao[2]>=-1)) return 0;
    for(int i=0;i<3;i++) for(int j=0;j<=i;j++) {
        float dot=0;
        for(int k=0;k<3;k++) dot+=cam->world[4*i+k]*cam->world[4*j+k];
        if(i==j ? !(dot>.999f && dot<1.001f) : !(dot>-.001f && dot<.001f)) return 0;
    }
    /* For the ordinary perspective pass the camera lies on clip W=0.
       Recover it in object space using the orthonormal world matrix. */
    float cameraW=cam->clipW[3];
    for(int j=0;j<3;j++) {
        float eye=0;
        for(int i=0;i<3;i++) eye+=(cam->worldEye[i]-cam->world[4*i+3])*cam->world[4*i+j];
        cameraW+=eye*cam->clipW[j];
    }
    if(!(cameraW>-.03f && cameraW<.03f)) return 0;
    s->nv=q->vertices;s->faces=q->faces;s->stride=split?24:28;
    memcpy(s->keys,q->keys,sizeof s->keys);
    memcpy(s->scale,scale,sizeof s->scale);
    memcpy(s->other,mix,sizeof s->other);
    memcpy(s->ao,ao,sizeof s->ao);
    s->gain=mix[4];s->bias=mix[8];
    return rpRoadReadVB(d,0,s->stride,s->nv,s->v) &&
           rpRoadReadVB(d,1,split?4:0,s->nv,s->aux) && rpRoadReadIB(d,s->faces,s->i);
}

/* WIDE starts extrapolating alpha at 25 units. Check each original vertex,
   including on every cache hit. The convex hull of a triangle stays in
   this ball. The 12 mm lift has ample slack. Require positive clip W. */
static int rpRoadNear(const SwInput *src,const RpRoadCamera *cam) {
    for(UINT i=0;i<src->count;i++) {
        const float *v=src->v[i].p;
        float dist=0,clip=cam->clipW[3];
        for(int j=0;j<3;j++) {
            const float *m=cam->world+4*j;
            float diff=m[3]-cam->worldEye[j];
            for(int k=0;k<3;k++) diff+=v[k]*m[k];
            dist+=diff*diff;clip+=v[j]*cam->clipW[j];
        }
        if(!(dist<=14.f*14.f && clip>.1f && clip<32.f)) return 0;
    }
    return 1;
}

static int rpRoadSame(const RpRoadCache *c,const SwU8 *map) {
    const RpRoadSource *a=&c->current,*b=&c->probe;
    return a->nv && !memcmp(a,b,offsetof(RpRoadSource,v)) &&
           !memcmp(a->v,b->v,a->stride*a->nv) &&
           (a->stride!=24 || !memcmp(a->aux,b->aux,4*a->nv)) &&
           !memcmp(a->i,b->i,6*a->faces) && !memcmp(map,c->field,sizeof c->field);
}

static int rpRoadAllocate(RpRoadCache *c,Dev *d) {
    static const D3DVERTEXELEMENT9 el[]={
#define RP_ELEMENT(field,type,use,i) {0,offsetof(RpRoadVertex,field),D3DDECLTYPE_FLOAT##type,0,D3DDECLUSAGE_##use,i}
        RP_ELEMENT(p,4,POSITION,0),RP_ELEMENT(uv,2,TEXCOORD,0),RP_ELEMENT(normal,4,NORMAL,0),
        RP_ELEMENT(tangent,4,TANGENT,0),RP_ELEMENT(light,1,TEXCOORD,4),RP_ELEMENT(color,4,COLOR,0),
#undef RP_ELEMENT
        D3DDECL_END()};
    SwPlan *m=&c->profile.mesh;
    return !IDirect3DDevice9_CreateVertexDeclaration(d,el,&c->decl) &&
           !IDirect3DDevice9_CreateVertexBuffer(d,m->vertices*sizeof(RpRoadVertex),0,0,
                                                  D3DPOOL_MANAGED,&c->vb,NULL) &&
           !IDirect3DDevice9_CreateIndexBuffer(d,m->indices*2,0,D3DFMT_INDEX16,
                                                 D3DPOOL_MANAGED,&c->ib,NULL);
}

/* Never draw partial buffers. Disjoint managed spans, one bounded slice
   per frame for this standalone single-entry cache. */
static int rpRoadSlice(RpRoadCache *c) {
    const SwPlan *m=&c->profile.mesh;
    UINT count=RP_ROAD_SLICE/m->vpf;
    if(count>c->input.faces-c->done) count=c->input.faces-c->done;
    UINT vbytes=m->vpf*sizeof(RpRoadVertex),ibytes=m->ipf*sizeof(SwU16);
    void *vp=NULL,*ip=NULL;
    if(!count || IDirect3DVertexBuffer9_Lock(c->vb,c->done*vbytes,count*vbytes,&vp,0)) return 0;
    int locked=!IDirect3DIndexBuffer9_Lock(c->ib,c->done*ibytes,count*ibytes,&ip,0);
    int ok=locked && vp && ip;
    for(UINT i=0;ok && i<count;i++) {
        int n=rpRoadFace(&c->input,&c->profile,c->field,c->done+i,.012f,
                         (RpRoadVertex*)vp+i*m->vpf,(SwU16*)ip+i*m->ipf);
        if(n<0) ok=0;
        else c->raised+=(unsigned)n;
    }
    if(locked && IDirect3DIndexBuffer9_Unlock(c->ib)) ok=0;
    if(IDirect3DVertexBuffer9_Unlock(c->vb)) ok=0;
    if(!ok) return 0;
    c->done+=count;
    c->slices++;
    return 1;
}

static enum RpRoadStatus rpRoadRoute(RpRoadCache *c,Dev *d,const RpRoadRequest *q,
                                     RpRoadEmit emit,int *submitted,HRESULT *result) {
    *submitted=0;
    *result=S_FALSE;
    if(!d || !q || !emit) return RR_SKIP;
    if(c->device!=d) { rpRoadReset(c); c->device=d; }
    if(c->poison) { *result=E_FAIL; return RR_ERROR; }
    RpRoadCamera cam;
    if(!rpRoadRead(d,q,&c->probe,&cam)) return RR_SKIP;
    if(!rpRoadSame(c,q->height)) {
        if(c->stamped && c->stamp==q->frame) return RR_WAIT;
        c->stamped=1;c->stamp=q->frame;
        rpRoadDrop(c);
        RpRoadSource *s=&c->probe;
        int split=s->stride==24;
        if(!rpUnpack(&c->input,s->v,s->nv*s->stride,s->stride,split?s->aux:NULL,
                     split?4*s->nv:0,s->i,6*s->faces,s->nv,s->faces) ||
           !rpRoadNear(&c->input,&cam) ||
           !rpRoadPlan(&c->input,&c->profile,s->scale[0],s->scale[1],s->gain,s->bias)) return RR_SKIP;
        memcpy(c->field,q->height,sizeof c->field);
        memcpy(&c->current,s,sizeof *s);
        return RR_WAIT;
    }
    if(!rpRoadNear(&c->input,&cam)) return RR_SKIP;
    if(c->done<c->input.faces) {
        if(c->stamped && c->stamp==q->frame) return RR_WAIT;
        c->stamped=1;c->stamp=q->frame;
        if(!c->vb) {
            if(!rpRoadAllocate(c,d)) { rpRoadDrop(c); return RR_SKIP; }
            return RR_WAIT;
        }
        if(!rpRoadSlice(c)) { rpRoadDrop(c); return RR_SKIP; }
        return RR_WAIT;
    }
    /* A second pass of the last build frame must not see a different mesh. */
    if(c->stamped && c->stamp==q->frame) return RR_WAIT;
    if(!c->raised) return RR_SKIP;
    const SwPlan *p=&c->profile.mesh;
    *result=rpRoadBind(d,c->vb,c->ib,c->decl,p->vertices,p->indices/3,emit,submitted);
    if(FAILED(*result)) {
        /* No second emission, even if a Set failed before the callback.
           Require explicit reset following any uncertain transaction. */
        c->poison=1;
        return RR_ERROR;
    }
    return RR_DRAW;
}
#endif
