/* D3D9 part of the window details. Runs after the game's own draw and adds a
   second one with the same shaders, textures, light and stencil. Reuses the
   pass and input checks of the surfaces layer. Drawing only, no collision. */
#ifndef HOUSE_WINDOW_D9_H
#define HOUSE_WINDOW_D9_H
#include "window.h"
#define HW_SLOTS 48
#define HW_FAR 40.f             /* metres: nothing from here */
#define HW_RAMP 12.f            /* full size from HW_FAR-HW_RAMP */
#define HW_UPLOADS 3            /* mesh rewrites per frame */
#define HW_CHECK 16             /* least frames between content checks of a mesh, one mesh per frame */
typedef struct {
    SwPlace id;
    void *vb,*ib;
    UINT ofs,stride;
    unsigned hash,n,next,quads;     /* next: windows still to fit */
    int state,seen,born,checked;    /* state: 0 free, 1 fitting, 2 ready */
    float scale;
    HwWindow w[HW_WINDOWS];
    unsigned char k[HW_WINDOWS];    /* size of each window in 1/64 as uploaded */
    IDirect3DVertexBuffer9 *mesh;
} HwSlot;
static struct {
    Dev *dev;
    int on,error,frame,reads,checks,uploads,job,logged,stamp;
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DIndexBuffer9 *ib;
    HwSlot slot[HW_SLOTS];
    HwWhy why;
    unsigned calls,state,shader,source,big,full,changed,meshes,windows,leaves,sills,drawn,distant;
} hw;
/* Input and pieces of the one mesh being fitted. */
static SwInput hwIn;
static HwPiece hwPart[HW_PIECES];
static unsigned hwParts;

static void hwFree(HwSlot *s) {
    if(s->mesh) IDirect3DVertexBuffer9_Release(s->mesh);
    if(hw.job==(int)(s-hw.slot)+1) hw.job=0;
    memset(s,0,sizeof *s);
}
static void hwRelease(void) {
    for(int i=0;i<HW_SLOTS;i++) hwFree(hw.slot+i);
    if(hw.decl) IDirect3DVertexDeclaration9_Release(hw.decl);
    if(hw.ib) IDirect3DIndexBuffer9_Release(hw.ib);
    memset(&hw,0,sizeof hw);
}
static void hwInit(Dev *d) {
    static const D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},
        {0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
        {0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},
        {0,24,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    char v[8]={0};
    hwRelease(); hw.dev=d;
    DWORD len=GetEnvironmentVariableA("ACB_HOUSES",v,8);
    hw.on=!len || (len==1 && v[0]=='1');
    SwU16 *p=0;
    enum { QUADS=HW_WINDOWS*HW_QUADS };
    if(hw.on && (IDirect3DDevice9_CreateVertexDeclaration(d,el,&hw.decl) ||
        IDirect3DDevice9_CreateIndexBuffer(d,QUADS*12,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_MANAGED,&hw.ib,0) ||
        IDirect3DIndexBuffer9_Lock(hw.ib,0,0,(void**)&p,0) || !p)) hw.on=0;
    if(p) {
        static const SwU8 Q[6]={0,1,2,0,2,3};
        for(int i=0;i<QUADS;i++) for(int j=0;j<6;j++) *p++=(SwU16)(4*i+Q[j]);
        if(IDirect3DIndexBuffer9_Unlock(hw.ib)) hw.on=0;
    }
    Log("HOUSE init on=%d env=%d",hw.on,(int)len);
}
/* The surfaces checks count and log under a material of their own. Silence
   them here and leave that layer's statistics and shader cache untouched. */
typedef struct { SwStat stat; int kind,mode,logged; } HwQuiet;
static void hwQuiet(HwQuiet *q) {
    q->kind=sw.kind; q->mode=sw.mode; q->logged=sw.logged; q->stat=sw.stats[0];
    sw.kind=0; sw.mode=1; sw.logged=-1; sw.stats[0].details=~0u;
}
static void hwLoud(const HwQuiet *q) {
    sw.kind=q->kind; sw.mode=q->mode; sw.logged=q->logged; sw.stats[0]=q->stat;
}
static unsigned hwHash(const SwInput *in) {
    unsigned h=2166136261u;
    const unsigned char *p=(const unsigned char*)in->v;
    unsigned x;
    for(unsigned i=0;i<in->count*sizeof(SwVertex);i+=4) { memcpy(&x,p+i,4); h=(h^x)*16777619u; }
    for(unsigned i=0;i<in->faces*3;i++) h=(h^in->ix[i])*16777619u;
    return h;
}
static int hwRead(Dev *d,const SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT n,SwInput *in) {
    SwOld t={0};
    t.colored=o->colored;
    int ok=swSource(d,&t,b,mi,nv,s,n,in);
    swDrop(&t);
    return ok;
}
static HwSlot *hwFind(const SwOld *o) {
    HwSlot *c=0;
    for(int i=0;i<HW_SLOTS;i++) {
        HwSlot *s=hw.slot+i;
        if(!s->state) { if(!c || c->state) c=s; continue; }
        if(s->vb==(void*)o->vb[0] && s->ib==(void*)o->ib && s->ofs==o->ofs[0] &&
           s->stride==o->stride[0] && swSamePlace(&s->id,&o->id)) return s;
        if(hw.frame-s->seen>120 && (!c || (c->state && s->seen<c->seen))) c=s;
    }
    if(!c) return 0;
    hwFree(c);
    c->id=o->id; c->vb=o->vb[0]; c->ib=o->ib; c->ofs=o->ofs[0]; c->stride=o->stride[0];
    c->scale=o->scale;
    return c;
}
/* One read to build, one to check and at most two window fits per frame. */
static void hwStep(Dev *d,HwSlot *c,const SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(!c->state) {
        /* The mesh being fitted may have left the view. */
        if(hw.job && hw.frame-hw.slot[hw.job-1].seen>4) hwFree(hw.slot+hw.job-1);
        if(hw.job || hw.reads++) return;
        c->checked=hw.frame;
        c->state=2;             /* a refusal is remembered as an empty mesh */
        if(!hwRead(d,o,b,mi,nv,s,n,&hwIn)) { hw.source++; return; }
        float down[3]={-o->id.world[8],-o->id.world[9],-o->id.world[10]};
        c->hash=hwHash(&hwIn);
        if(!hwNorm(down)) return;
        hwParts=hwPieces(&hwIn,c->scale,down,hwPart,&hw.why);
        c->n=hwWindows(hwPart,hwParts,c->w,&hw.why);
        if(c->n) { c->state=1; c->next=0; hw.job=(int)(c-hw.slot)+1; }
        if(hw.logged<60) {
            hw.logged++;
            Log("HOUSE mesh faces=%d pieces=%d windows=%d place=%d %d %d",(int)n,(int)hwParts,(int)c->n,
                (int)c->id.world[3],(int)c->id.world[7],(int)c->id.world[11]);
        }
        return;
    }
    static int fitted;
    if(c->state!=1 || hw.job!=(int)(c-hw.slot)+1 || fitted==hw.frame) return;
    fitted=hw.frame;
    for(int i=0;i<2 && c->next<c->n;i++) {
        HwWindow w=c->w[c->next];
        if(hwFit(&hwIn,c->scale,&w,hwPart,hwParts,&hw.why)) {
            c->w[c->next++]=w;
            hw.windows++; hw.leaves+=w.leaf[0]>0?2:0; hw.sills+=w.right>w.left;
        } else c->w[c->next]=c->w[--c->n];
    }
    if(c->next<c->n) return;
    hw.job=0; c->state=2; c->born=hw.frame;
    HwOut out;
    if(c->n && !hwRange(c->w,c->n,c->scale,&out)) c->n=0;
    if(c->n) hw.meshes++;
}
/* Write the mesh again only when the size of some window has changed. */
static int hwUpload(Dev *d,HwSlot *c,const SwOld *o) {
    unsigned char k[HW_WINDOWS];
    float birth=swEase((hw.frame-c->born)/18.f);
    int any=0,change=0;
    for(unsigned i=0;i<c->n;i++) {
        float p[3];
        for(int j=0;j<3;j++) p[j]=o->eye[j]*c->scale-c->w[i].u[j]*c->w[i].h*.5f;
        k[i]=(unsigned char)(64*birth*swEase((HW_FAR-hwDist(p,c->w[i].o))/HW_RAMP)+.5f);
        any|=k[i]; change|=k[i]!=c->k[i];
    }
    if(!any) { hw.distant++; return 0; }
    if(!change) return c->quads>0;
    if(hw.uploads>=HW_UPLOADS) return c->quads>0;
    hw.uploads++;
    if(!c->mesh && IDirect3DDevice9_CreateVertexBuffer(d,c->n*HW_QUADS*4*sizeof(HwVertex),D3DUSAGE_WRITEONLY,0,
                                                      D3DPOOL_MANAGED,&c->mesh,0)) { hw.error=1; return 0; }
    HwOut out={0};
    c->quads=0;
    if(IDirect3DVertexBuffer9_Lock(c->mesh,0,0,(void**)&out.v,0)) { hw.error=1; return 0; }
    if(out.v && hwRange(c->w,c->n,c->scale,&out))
        for(unsigned i=0;i<c->n;i++) { hwEmit(&out,c->w+i,k[i]*(1.f/64)); c->k[i]=k[i]; }
    if(IDirect3DVertexBuffer9_Unlock(c->mesh)) { hw.error=1; return 0; }
    c->quads=out.quads;
    return c->quads>0;
}
static void hwSubmit(Dev *d,HwSlot *c,const SwOld *o) {
    HRESULT r=IDirect3DDevice9_SetVertexDeclaration(d,hw.decl);
    if(!r) r=IDirect3DDevice9_SetStreamSource(d,0,c->mesh,0,sizeof(HwVertex));
    if(!r) r=IDirect3DDevice9_SetIndices(d,hw.ib);
    if(!r) r=base(d,D3DPT_TRIANGLELIST,0,0,c->quads*4,0,c->quads*2);
    HRESULT q=IDirect3DDevice9_SetIndices(d,o->ib);
    q|=IDirect3DDevice9_SetStreamSource(d,0,o->vb[0],o->ofs[0],o->stride[0]);
    q|=IDirect3DDevice9_SetVertexDeclaration(d,o->decl);
    if(r || q) { hw.error=1; Log("HOUSE error draw=%x restore=%x",r,q); return; }
    if(!hw.drawn++) Log("HOUSE draw frame=%d windows=%d quads=%d",hw.frame,(int)c->n,(int)c->quads);
}
static void hwReport(void) {
    if(hw.stamp && hw.frame-hw.stamp<600) return;
    hw.stamp=hw.frame;
    const HwWhy *y=&hw.why;
    Log("HOUSE count frame=%d calls=%d state=%d vs=%d source=%d big=%d full=%d changed=%d meshes=%d windows=%d leaves=%d sills=%d far=%d drawn=%d",
        hw.frame,hw.calls,hw.state,hw.shader,hw.source,hw.big,hw.full,hw.changed,hw.meshes,hw.windows,hw.leaves,hw.sills,hw.distant,hw.drawn);
    Log("HOUSE why pieces=%d partial=%d overlap=%d shape=%d lonely=%d size=%d crowded=%d noleaf=%d nosill=%d",
        y->seen,y->partial,y->overlap,y->shape,y->lonely,y->size,y->crowded,y->noleaf,y->nosill);
}
/* Call after a successful game draw, with its state still bound. */
static void hwDraw(Dev *d,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(!hw.on || hw.error || hw.dev!=d || !n) return;
    IDirect3DBaseTexture9 *x=0;
    if(IDirect3DDevice9_GetTexture(d,1,&x) || !x) return;
    DWORD key=HdKey(x);
    IDirect3DBaseTexture9_Release(x);
    if(key!=HW_KEY) return;
    IDirect3DPixelShader9 *ps=0;
    if(IDirect3DDevice9_GetPixelShader(d,&ps) || !ps) return;
    IDirect3DPixelShader9_Release(ps);
    if(!(samples(ps)&2)) return;     /* stage 1 may hold a texture of an earlier draw */
    if(hw.frame!=frameNo) { hw.frame=frameNo; hw.reads=hw.checks=hw.uploads=0; }
    hw.calls++;
    HwQuiet quiet;
    SwOld o={0};
    UINT freq=0;
    hwQuiet(&quiet);
    if(n>SW_MAXF || nv>SW_LIMIT) { hw.big++; goto end; }
    if(!swPass(d,&o)) { hw.state++; goto end; }
    /* The two-layer programs of the surfaces layer scale UV and read blend weights. */
    if(!swVS(d,&o) || o.program>1) { hw.shader++; goto end; }
    if(IDirect3DDevice9_GetVertexDeclaration(d,&o.decl) || !o.decl || IDirect3DDevice9_GetIndices(d,&o.ib) || !o.ib ||
       IDirect3DDevice9_GetStreamSource(d,0,&o.vb[0],&o.ofs[0],&o.stride[0]) || !o.vb[0] ||
       IDirect3DDevice9_GetStreamSourceFreq(d,0,&freq) || freq!=1) { hw.source++; goto end; }
    o.id.key=key; o.id.first=(unsigned)b+mi; o.id.start=s; o.id.nv=nv; o.id.faces=n;
    HwSlot *c=hwFind(&o);
    if(!c) { hw.full++; goto end; }
    c->seen=hw.frame;
    /* The game may stream other geometry into the same buffers. */
    if(c->state==2 && c->n && !hw.checks && hw.frame-c->checked>=HW_CHECK) {
        hw.checks=1;
        static SwInput now;
        if(!hwRead(d,&o,b,mi,nv,s,n,&now) || hwHash(&now)!=c->hash) { hw.changed++; hwFree(c); goto end; }
        c->checked=hw.frame;
    }
    if(c->state!=2) hwStep(d,c,&o,b,mi,nv,s,n);
    if(c->state==2 && c->n && hwUpload(d,c,&o)) hwSubmit(d,c,&o);
end:
    hwLoud(&quiet);
    hwReport();
    swDrop(&o);
}
#endif
