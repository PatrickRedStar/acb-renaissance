/* D3D9 part of the window details. Runs after the game's own draw and adds a
   second one with the same shaders, textures, light and stencil. Reuses the
   pass and input checks of the surfaces layer. Drawing only, no collision. */
#ifndef HOUSE_WINDOW_D9_H
#define HOUSE_WINDOW_D9_H
#include "window.h"
#define HW_SLOTS 160            /* near and far copies, houses without windows too */
#define HW_BIRTH 45.f           /* frames new parts take to unfold */
#define HW_FAR 40.f             /* metres: nothing from here */
#define HW_RAMP 12.f            /* full size from HW_FAR-HW_RAMP */
#define HW_UPLOADS 3            /* mesh rewrites per frame */
#define HW_CLOSE 14.f           /* slats flatten towards this distance */
#define HW_CHECK 16             /* least frames between content checks of a mesh, one mesh per frame */
/* Every draw with a window atlas ends in exactly one of these after SEEN. */
enum { HW_SEEN,HW_GATE,HW_STATE,HW_SHADER,HW_BUFFER,HW_FULL,HW_WAIT,HW_NOFIT,HW_DISTANT,HW_DRAWN,HW_VIEW,HW_FARCOPY,HW_ENDS };
typedef struct {
    SwPlace id;
    void *vb,*ib;
    UINT ofs,stride;
    unsigned hash,n,next,quads,plants;  /* next: windows still to fit; plants follow the quads */
    int state,seen,born,checked,bad,coarse,late; /* state: 0 free, 1 fitting, 2 ready; bad: buffers not readable; late: frame of the first refused rewrite */
    float scale,up[3];
    HwWindow w[HW_WINDOWS];
    unsigned char k[HW_WINDOWS],near_[HW_WINDOWS];  /* size and slats of each window in 1/64 as uploaded */
    IDirect3DVertexBuffer9 *mesh;
} HwSlot;
static struct {
    Dev *dev;
    int on,error,frame,reads,checks,uploads,job,logged,stamp,told,boxes;
    unsigned over,overs;        /* draws without a place in this frame and in the last one */
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DIndexBuffer9 *ib;
    IDirect3DTexture9 *cloth[2];    /* normal map and picture of the plants */
    int noCloth;
    HwSlot slot[HW_SLOTS];      /* next/shadow reads slots, decl, ib and frame */
    HwWhy why;
    unsigned n[HW_SKINS][HW_ENDS],refused[8],span,pooled,changed,meshes,windows,leaves;
} hw;
static HwMesh hwIn;             /* the one house being fitted */
static HwGlass hwPane[HW_CELLS];
static unsigned hwPanes;

static void hwFree(HwSlot *s) {
    if(s->mesh) IDirect3DVertexBuffer9_Release(s->mesh);
    if(hw.job==(int)(s-hw.slot)+1) hw.job=0;
    memset(s,0,sizeof *s);
}
static void hwRelease(void) {
    for(int i=0;i<HW_SLOTS;i++) hwFree(hw.slot+i);
    if(hw.decl) IDirect3DVertexDeclaration9_Release(hw.decl);
    if(hw.ib) IDirect3DIndexBuffer9_Release(hw.ib);
    for(int i=0;i<2;i++) if(hw.cloth[i]) IDirect3DTexture9_Release(hw.cloth[i]);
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
    enum { QUADS=HW_WINDOWS*(HW_QUADS+HW_SLATS+HW_PLANTS) };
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
/* The whole house from the buffers of this draw: walls, frames and grilles are
   other materials of the same mesh. The buffers may hold other meshes too.
   in=0: only hash the window's own data. */
static int hwRead(Dev *d,const SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT n,HwMesh *in,unsigned *hash) {
    D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1];
    D3DVERTEXBUFFER_DESC vd[2];
    D3DINDEXBUFFER_DESC id;
    IDirect3DVertexBuffer9 *side=0;
    UINT ne=MAXD3DDECLLENGTH+1,sofs=0,sstride=0,freq=0,stride=o->stride[0];
    int pos=-1,nor=-1,tan=-1,uv=-1,ao=-1,aos=0,aoc=0,col=-1,cos_=0,swap=0,ok=0;
    INT64 first=(INT64)b+mi;
    if(IDirect3DVertexDeclaration9_GetDeclaration(o->decl,el,&ne) || ne>MAXD3DDECLLENGTH+1) return 0;
    for(UINT i=0;i<ne && el[i].Stream!=0xff;i++) {
        int u=el[i].Usage,t=el[i].Type,j=el[i].UsageIndex,x=el[i].Offset,byte=t==D3DDECLTYPE_D3DCOLOR || t==D3DDECLTYPE_UBYTE4N;
        if(el[i].Stream>1 || el[i].Method) return 0;
        if(u==D3DDECLUSAGE_TEXCOORD && j==4 && byte) { ao=x; aos=el[i].Stream; aoc=t==D3DDECLTYPE_D3DCOLOR?2:0; }
        if(o->colored && u==D3DDECLUSAGE_COLOR && !j && byte) { col=x; cos_=el[i].Stream; swap=t==D3DDECLTYPE_UBYTE4N; }
        if(el[i].Stream || j) continue;
        if(u==D3DDECLUSAGE_POSITION && t==D3DDECLTYPE_SHORT4) pos=x;
        if(u==D3DDECLUSAGE_NORMAL && t==D3DDECLTYPE_UBYTE4) nor=x;
        if(u==D3DDECLUSAGE_TANGENT && t==D3DDECLTYPE_UBYTE4) tan=x;
        if(u==D3DDECLUSAGE_TEXCOORD && t==D3DDECLTYPE_SHORT2N) uv=x;
    }
    if(pos<0 || nor<0 || tan<0 || uv<0 || ao<0 || (o->colored && col<0) || !stride || stride>64 ||
       (UINT)pos+8>stride || (UINT)nor+4>stride || (UINT)tan+4>stride || (UINT)uv+4>stride ||
       (!aos && (UINT)ao+4>stride) || (col>=0 && !cos_ && (UINT)col+4>stride)) return 0;
    if(IDirect3DVertexBuffer9_GetDesc(o->vb[0],vd) || IDirect3DIndexBuffer9_GetDesc(o->ib,&id) ||
       vd[0].Pool!=D3DPOOL_MANAGED || (vd[0].Usage&D3DUSAGE_DYNAMIC) || id.Pool!=D3DPOOL_MANAGED ||
       (id.Usage&D3DUSAGE_DYNAMIC) || id.Format!=D3DFMT_INDEX16) return 0;
    UINT count=0,from=0,to=0,total=id.Size/2,at=s%3,skip;
    if(first<0 || s>total || n>(total-s)/3 || o->ofs[0]+(first+nv)*stride>vd[0].Size) return 0;
    if(aos || (col>=0 && cos_)) {
        if(IDirect3DDevice9_GetStreamSource(d,1,&side,&sofs,&sstride) || !side) return 0;
        ok=!IDirect3DDevice9_GetStreamSourceFreq(d,1,&freq) && freq==1 && !IDirect3DVertexBuffer9_GetDesc(side,vd+1) &&
           vd[1].Pool==D3DPOOL_MANAGED && !(vd[1].Usage&D3DUSAGE_DYNAMIC) && sstride && sstride<=64 &&
           (!aos || (UINT)ao+4<=sstride) && (!cos_ || (UINT)col+4<=sstride);
        if(!ok) goto out;
        ok=0;
    }
    BYTE *p=0,*q=0;
    SwU16 *x=0;
    if(IDirect3DIndexBuffer9_Lock(o->ib,0,0,(void**)&x,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) goto out;
    if(!x) goto unlock;
    skip=(s-at)/3;
    if(in) {
        if(!hwSpan(x+at,(total-at)/3,skip,n,&from,&to,&count)) { hw.span++; goto unlock; }
        first=b;                /* the house starts at its index 0 */
        if(first<0 || o->ofs[0]+(first+count)*stride>vd[0].Size || (side && sofs+(first+count)*sstride>vd[1].Size)) goto unlock;
        if(from || b || o->ofs[0] || at || to<(total-at)/3) hw.pooled++;
    } else count=nv;
    if(IDirect3DVertexBuffer9_Lock(o->vb[0],(UINT)(o->ofs[0]+first*stride),count*stride,(void**)&p,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) goto unlock;
    ok=p!=0 && (!in || (mi<=count && nv<=count-mi));
    if(ok) {
        unsigned h=2166136261u,w;
        const BYTE *own=p+(in?mi:0)*stride;
        for(UINT i=0;i+4<=nv*stride;i+=4) { memcpy(&w,own+i,4); h=(h^w)*16777619u; }
        for(UINT i=0;i<n*3;i++) h=(h^x[s+i])*16777619u;
        *hash=h;
    }
    if(ok && in) {
        in->count=count; in->faces=to-from; in->first=skip-from; in->n=n;
        memcpy(in->ix,x+at+3*from,(to-from)*6);
        for(UINT i=0;i<count;i++) {
            HwSource *v=in->v+i;
            const BYTE *a=p+i*stride;
            short k[4],t[2];
            memcpy(k,a+pos,8); memcpy(t,a+uv,4);
            float scale=ab(k[3]*HW_UNIT);
            for(int j=0;j<3;j++) v->p[j]=k[j]*scale;
            v->p[3]=k[3]<0?-1.f:1.f;
            for(int j=0;j<2;j++) v->uv[j]=t[j]==-32768?-1.f:t[j]*(1.f/32767);
            memcpy(v->normal,a+nor,4); memcpy(v->tangent,a+tan,4);
            v->light=1; memset(v->color,255,4);
            if(!aos) v->light=a[ao+aoc]*(1.f/255);
            if(col>=0 && !cos_) memcpy(v->color,a+col,4);
        }
    }
    IDirect3DVertexBuffer9_Unlock(o->vb[0]);
unlock:
    IDirect3DIndexBuffer9_Unlock(o->ib);
    if(ok && in && side) {
        ok=!IDirect3DVertexBuffer9_Lock(side,(UINT)(sofs+first*sstride),count*sstride,(void**)&q,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE);
        if(ok) {
            if(q) for(UINT i=0;i<count;i++) {
                const BYTE *a=q+i*sstride;
                if(aos) in->v[i].light=a[ao+aoc]*(1.f/255);
                if(cos_) memcpy(in->v[i].color,a+col,4);
            } else ok=0;
            IDirect3DVertexBuffer9_Unlock(side);
        }
    }
    if(ok && in && swap) for(UINT i=0;i<count;i++) { SwU8 *c=in->v[i].color,t=c[0]; c[0]=c[2]; c[2]=t; }
out:
    if(side) IDirect3DVertexBuffer9_Release(side);
    return ok;
}
/* Neutral cloth of the street props, one texture a frame. 1 when decided. */
static int hwCloth(Dev *d) {
    static const char *const name[2]={"gfx_hd\\1bb4e1c3.tex","gfx_hd\\b702a80c.tex"};
    static int last;
    for(int i=0;i<2 && !hw.noCloth;i++) if(!hw.cloth[i]) {
        if(last==hw.frame) return 0;
        last=hw.frame;
        hw.cloth[i]=load(d,name[i]);
        if(!hw.cloth[i]) { hw.noCloth=1; Log("HOUSE no texture %d, no flower boxes",i); }
        return hw.noCloth;
    }
    return 1;
}
/* The near copy in the place of a far one. */
static HwSlot *hwNear(const HwSlot *c) {
    for(int i=0;i<HW_SLOTS;i++) {
        HwSlot *s=hw.slot+i;
        if(s->state!=2 || s->coarse || !s->n || s->id.key!=c->id.key) continue;
        int same=1;
        for(int j=0;j<12;j++) same&=ab(s->id.world[j]-c->id.world[j])<.001f;
        if(same) return s;
    }
    return 0;
}
/* The place of a known house, a free one, or the one longest out of view. With more
   houses in view than places, one draw a frame, drawn by lot, takes the place of a
   mesh without parts: in the end only such meshes are left out. */
static HwSlot *hwFind(const SwOld *o) {
    HwSlot *c=0;
    for(int i=0;i<HW_SLOTS;i++) {
        HwSlot *s=hw.slot+i;
        if(!s->state) { if(!c || c->state) c=s; continue; }
        if(s->vb==(void*)o->vb[0] && s->ib==(void*)o->ib && s->ofs==o->ofs[0] &&
           s->stride==o->stride[0] && swSamePlace(&s->id,&o->id)) return s;
        if(hw.frame-s->seen>1 && (!c || (c->state && s->seen<c->seen))) c=s;
    }
    if(!c) {
        unsigned lot=hwMix((unsigned)hw.frame*4096u+hw.over++);
        if(hw.job || hw.reads || lot%(hw.overs?hw.overs:1)) return 0;
        for(int i=0;i<HW_SLOTS;i++) {
            HwSlot *s=hw.slot+i;
            if(s->state==2 && !s->n && (!c || s->checked<c->checked) && !(s->coarse && hwNear(s))) c=s;
        }
        if(!c) return 0;
    }
    hwFree(c);
    c->id=o->id; c->vb=o->vb[0]; c->ib=o->ib; c->ofs=o->ofs[0]; c->stride=o->stride[0];
    c->scale=o->scale;
    return c;
}
/* One read to build, one to check and at most one window fit per frame. */
static void hwStep(Dev *d,HwSlot *c,int skin,const SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(!c->state) {
        /* The mesh being fitted may have left the view. */
        if(hw.job && hw.frame-hw.slot[hw.job-1].seen>4) hwFree(hw.slot+hw.job-1);
        if(hw.job || hw.reads++) return;
        c->checked=hw.frame;
        c->state=2;             /* a refusal is remembered as an empty mesh */
        hwIn.skin=skin;
        int read=hwRead(d,o,b,mi,nv,s,n,&hwIn,&c->hash);
        memcpy(c->up,o->id.world+8,12);
        c->coarse=read && hwCoarse(skin,n,hwIn.faces);
        if(c->coarse) c->n=0;
        else if(read && hwNorm(c->up)) {
            hwPanes=hwCollect(&hwIn,c->scale,c->up,hwPane,&hw.why);
            c->n=hwWindows(&hwIn,c->scale,c->up,hwPane,hwPanes,c->w,&hw.why);
        } else c->bad=1;
        if(c->n) { c->state=1; c->next=0; hw.job=(int)(c-hw.slot)+1; }
        if(hw.logged<60) {
            hw.logged++;
            Log("HOUSE mesh read=%d base=%d faces=%d of %d vertices=%d glass=%d windows=%d place=%d %d %d",read,b,(int)n,
                read?(int)hwIn.faces:0,read?(int)hwIn.count:0,read?(int)hwPanes:0,(int)c->n,
                (int)c->id.world[3],(int)c->id.world[7],(int)c->id.world[11]);
        }
        return;
    }
    static int fitted;
    if(c->state!=1 || hw.job!=(int)(c-hw.slot)+1 || fitted==hw.frame) return;
    fitted=hw.frame;
    if(!hwCloth(d)) return;
    if(c->next<c->n) {
        HwWindow w=c->w[c->next];
        float place[3];
        for(int j=0;j<3;j++) place[j]=o->id.world[4*j+3]+hwDot(o->id.world+4*j,w.o)/c->scale;
        if(hwFit(&hwIn,c->scale,&w,hwPane,hwPanes,c->w,c->next,place,&hw.why)) {
            /* Plants need the vertex colour of the first shader. */
            if(!o->colored || hw.noCloth) w.seed=0;
            c->w[c->next++]=w;
            hw.windows++; hw.leaves+=w.leaf[0]>0?2:0;
            if(w.seed && hw.boxes<16) { hw.boxes++; Log("HOUSE box place=%d %d %d facing=%d %d",(int)place[0],(int)place[1],(int)place[2],
                (int)(hwDot(o->id.world,w.n)/c->scale*100),(int)(hwDot(o->id.world+4,w.n)/c->scale*100)); }
        } else c->w[c->next]=c->w[--c->n];
    }
    if(c->next<c->n) return;
    hw.job=0; c->state=2; c->born=hw.frame;
    /* The same house from other buffers must not grow again. */
    for(int i=0;i<HW_SLOTS;i++) {
        const HwSlot *t=hw.slot+i;
        if(t!=c && t->state==2 && t->n && hw.frame-t->seen<60 && t->born<c->born && t->id.world[3]==c->id.world[3] &&
           t->id.world[7]==c->id.world[7] && t->id.world[11]==c->id.world[11]) c->born=t->born;
    }
    HwOut out;
    if(c->n && !hwRange(c->w,c->n,c->scale,&out)) c->n=0;
    if(c->n) hw.meshes++;
}
/* Write the mesh again only when the size of some window has changed.
   1 ready, 0 not yet, -1 too far. */
static int hwUpload(Dev *d,HwSlot *c,const SwOld *o) {
    unsigned char k[HW_WINDOWS],z[HW_WINDOWS];
    float birth=swEase((hw.frame-c->born)/HW_BIRTH);
    int any=0,change=0;
    for(unsigned i=0;i<c->n;i++) {
        float p[3];
        for(int j=0;j<3;j++) p[j]=o->eye[j]*c->scale-c->w[i].u[j]*c->w[i].h*.5f;
        float far_=hwDist(p,c->w[i].o);
        k[i]=(unsigned char)(64*birth*swEase((HW_FAR-far_)/HW_RAMP)+.5f);
        z[i]=(unsigned char)(64*swEase((HW_CLOSE-far_)/5)+.5f);
        any|=k[i]; change|=k[i]!=c->k[i] || z[i]!=c->near_[i];
    }
    if(!any || !change) { c->late=0; return any?c->quads>0:-1; }
    /* Houses in view that wait longer go first. */
    int before=0;
    for(int i=0;i<HW_SLOTS;i++) {
        const HwSlot *t=hw.slot+i;
        before+=t->late && hw.frame-t->seen<2 && (!c->late || t->late<c->late);
    }
    if(hw.uploads+before>=HW_UPLOADS) { if(!c->late) c->late=hw.frame; return c->quads>0; }
    c->late=0; hw.uploads++;
    if(!c->mesh && IDirect3DDevice9_CreateVertexBuffer(d,c->n*(HW_QUADS+HW_SLATS+HW_PLANTS)*4*sizeof(HwVertex),D3DUSAGE_WRITEONLY,0,
                                                      D3DPOOL_MANAGED,&c->mesh,0)) { hw.error=1; return 0; }
    HwOut out={0};
    c->quads=c->plants=0;
    if(IDirect3DVertexBuffer9_Lock(c->mesh,0,0,(void**)&out.v,0)) { hw.error=1; return 0; }
    unsigned solid=0;
    out.limit=c->n*(HW_QUADS+HW_SLATS+HW_PLANTS);
    if(out.v && hwRange(c->w,c->n,c->scale,&out)) {
        for(unsigned i=0;i<c->n;i++) { hwEmit(&out,c->w+i,k[i]*(1.f/64),z[i]*(1.f/64)); c->k[i]=k[i]; c->near_[i]=z[i]; }
        solid=out.quads;
        for(unsigned i=0;i<c->n;i++) hwPlant(&out,c->w+i,k[i]*(1.f/64));
    }
    if(IDirect3DVertexBuffer9_Unlock(c->mesh)) { hw.error=1; return 0; }
    c->quads=solid; c->plants=out.quads-solid;
    return c->quads>0;
}
static void hwSubmit(Dev *d,HwSlot *c,const SwOld *o) {
    HRESULT r=IDirect3DDevice9_SetVertexDeclaration(d,hw.decl);
    if(!r) r=IDirect3DDevice9_SetStreamSource(d,0,c->mesh,0,sizeof(HwVertex));
    if(!r) r=IDirect3DDevice9_SetIndices(d,hw.ib);
    /* The game's program is one for glass: where the picture's alpha says window it adds the
       lamp behind the pane (c133) and the sky in it (c134), both without shade. The plants'
       cloth has alpha 1 and some louvres have a part of it, so none of that for the parts.
       The colour factor c128 stays: about .5, the program doubles. */
    static const float none[8]={0};
    float glass[8];
    if(!r) r=IDirect3DDevice9_GetPixelShaderConstantF(d,133,glass,2);
    if(!r) {
        r=IDirect3DDevice9_SetPixelShaderConstantF(d,133,none,2);
        if(!r) r=base(d,D3DPT_TRIANGLELIST,0,0,c->quads*4,0,c->quads*2);
        if(!r && c->plants) {
            IDirect3DBaseTexture9 *t[2]={0};
            for(int i=0;i<2;i++) r|=IDirect3DDevice9_GetTexture(d,i,t+i);
            if(!r) {
                for(int i=0;i<2;i++) r|=IDirect3DDevice9_SetTexture(d,i,(IDirect3DBaseTexture9*)hw.cloth[i]);
                if(!r) r=base(d,D3DPT_TRIANGLELIST,0,c->quads*4,c->plants*4,c->quads*6,c->plants*2);
                for(int i=0;i<2;i++) r|=IDirect3DDevice9_SetTexture(d,i,t[i]);
            }
            for(int i=0;i<2;i++) if(t[i]) IDirect3DBaseTexture9_Release(t[i]);
        }
        r|=IDirect3DDevice9_SetPixelShaderConstantF(d,133,glass,2);
    }
    HRESULT q=IDirect3DDevice9_SetIndices(d,o->ib);
    q|=IDirect3DDevice9_SetStreamSource(d,0,o->vb[0],o->ofs[0],o->stride[0]);
    q|=IDirect3DDevice9_SetVertexDeclaration(d,o->decl);
    if(r || q) { hw.error=1; Log("HOUSE error draw=%x restore=%x",r,q); return; }
    static Dev *shown;
    if(shown!=d) Log("HOUSE draw frame=%d windows=%d quads=%d",hw.frame,(int)c->n,(int)c->quads);
    shown=d;
}
/* The game fades a house by a constant blend factor, with this same program and
   depth written, a depth bias and a stencil test that changes nothing. The parts drawn
   in that state fade with it. Only the guard is asked without these four; the state is
   the game's again before any draw, so the parts have the bias of their house. */
static int hwPass(Dev *d,SwOld *o) {
    static const D3DRENDERSTATETYPE q[]={D3DRS_ALPHABLENDENABLE,D3DRS_STENCILENABLE,D3DRS_DEPTHBIAS,D3DRS_SLOPESCALEDEPTHBIAS,
        D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_TWOSIDEDSTENCILMODE,D3DRS_STENCILFAIL,D3DRS_STENCILZFAIL,D3DRS_STENCILPASS};
    DWORD r[10];
    for(int i=0;i<10;i++) if(IDirect3DDevice9_GetRenderState(d,q[i],r+i)) return 0;
    if(!r[0] || r[4]!=D3DBLEND_BLENDFACTOR || r[5]!=D3DBLEND_INVBLENDFACTOR ||
       (r[1] && (r[6] || r[7]!=D3DSTENCILOP_KEEP || r[8]!=D3DSTENCILOP_KEEP || r[9]!=D3DSTENCILOP_KEEP))) return swPass(d,o);
    int ok=1,back=1;
    for(int i=0;i<4;i++) ok&=!IDirect3DDevice9_SetRenderState(d,q[i],0);
    ok=ok && swPass(d,o);
    for(int i=0;i<4;i++) back&=!IDirect3DDevice9_SetRenderState(d,q[i],r[i]);
    if(!back) hw.error=1;
    return ok && back;
}
/* The states behind a refusal, each combination once. */
static void hwRefused(Dev *d,DWORD key,DWORD ps) {
    static const D3DRENDERSTATETYPE q[]={D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,
        D3DRS_COLORWRITEENABLE,D3DRS_STENCILENABLE,D3DRS_STENCILFUNC,D3DRS_STENCILZFAIL,D3DRS_STENCILPASS,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_STENCILFAIL,
        D3DRS_DEPTHBIAS,D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_TWOSIDEDSTENCILMODE};
    DWORD r[16]={0},h=key^ps;
    if(hw.told>=8) return;
    for(int i=0;i<16;i++) { IDirect3DDevice9_GetRenderState(d,q[i],r+i); h=(h^r[i])*16777619u; }
    for(int i=0;i<hw.told;i++) if(hw.refused[i]==h) return;
    hw.refused[hw.told++]=h;
    Log("HOUSE refused key=%08x ps=%x z=%d write=%d func=%d blend=%d(%d,%d) atest=%d mask=%x stencil=%d func=%d fail=%d zfail=%d pass=%d bias=%x slope=%x two=%d",
        key,ps,r[0],r[1],r[2],r[3],r[10],r[11],r[4],r[5],r[6],r[7],r[12],r[8],r[9],r[13],r[14],r[15]);
}
static void hwReport(void) {
    if(frameNo-hw.stamp<600) return;
    hw.stamp=frameNo;
    for(int i=0;i<HW_SKINS;i++) {
        const unsigned *n=hw.n[i];
        Log("HOUSE count key=%08x frame=%d seen=%d gate=%d state=%d vs=%d buffer=%d full=%d wait=%d nofit=%d far=%d drawn=%d view=%d farcopy=%d",
            hwSkin[i].key,frameNo,n[HW_SEEN],n[HW_GATE],n[HW_STATE],n[HW_SHADER],n[HW_BUFFER],n[HW_FULL],n[HW_WAIT],n[HW_NOFIT],n[HW_DISTANT],n[HW_DRAWN],n[HW_VIEW],n[HW_FARCOPY]);
    }
    const HwWhy *y=&hw.why;
    Log("HOUSE fit error=%d span=%d pooled=%d changed=%d meshes=%d windows=%d leaves=%d",
        hw.error,hw.span,hw.pooled,hw.changed,hw.meshes,hw.windows,hw.leaves);
    Log("HOUSE why glass=%d slanted=%d ragged=%d size=%d crowded=%d part=%d arch=%d group=%d twin=%d barred=%d noleaf=%d noseat=%d boxes=%d",
        y->glass,y->slanted,y->ragged,y->size,y->crowded,y->part,y->arch,y->group,y->twin,y->barred,y->noleaf,y->noseat,y->boxes);
}
/* Call after a successful game draw, with its state still bound. */
static void hwDraw(Dev *d,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(!hw.on || hw.dev!=d || !n) return;
    hwReport();                 /* also when no window is ever met */
    if(hw.error) return;
    IDirect3DBaseTexture9 *x=0;
    if(IDirect3DDevice9_GetTexture(d,1,&x) || !x) return;
    DWORD key=HdKey(x);
    IDirect3DBaseTexture9_Release(x);
    int skin=0;
    while(skin<HW_SKINS && hwSkin[skin].key!=key) skin++;
    if(skin==HW_SKINS) return;
    unsigned *count=hw.n[skin];
    int end=HW_WAIT;
    count[HW_SEEN]++;
    IDirect3DPixelShader9 *ps=0;
    if(IDirect3DDevice9_GetPixelShader(d,&ps) || !ps) { count[HW_GATE]++; return; }
    IDirect3DPixelShader9_Release(ps);
    if(!(samples(ps)&2)) { count[HW_GATE]++; return; }     /* stage 1 may hold a texture of an earlier draw */
    if(hw.frame!=frameNo) { hw.frame=frameNo; hw.overs=hw.over; hw.over=0; hw.reads=hw.checks=hw.uploads=0; }
    HwQuiet quiet;
    SwOld o={0};
    UINT freq=0;
    hwQuiet(&quiet);
    sw.stats[0].view=0;
    if(!hwPass(d,&o)) { end=sw.stats[0].view?HW_VIEW:HW_STATE; if(end==HW_STATE) hwRefused(d,key,psHash(ps)); goto end; }
    /* The two-layer programs of the surfaces layer scale UV and read blend weights. */
    if(!swVS(d,&o) || o.program>1) { end=HW_SHADER; goto end; }
    if(IDirect3DDevice9_GetVertexDeclaration(d,&o.decl) || !o.decl || IDirect3DDevice9_GetIndices(d,&o.ib) || !o.ib ||
       IDirect3DDevice9_GetStreamSource(d,0,&o.vb[0],&o.ofs[0],&o.stride[0]) || !o.vb[0] ||
       IDirect3DDevice9_GetStreamSourceFreq(d,0,&freq) || freq!=1) { end=HW_BUFFER; goto end; }
    o.id.key=key; o.id.first=(unsigned)b+mi; o.id.start=s; o.id.nv=nv; o.id.faces=n;
    HwSlot *c=hwFind(&o);
    if(!c) { end=HW_FULL; goto end; }
    c->seen=hw.frame;
    /* The game may stream other geometry into the same buffers. */
    if(c->state==2 && c->n && !hw.checks && hw.frame-c->checked>=HW_CHECK) {
        hw.checks=1;
        unsigned now=0;
        if(hwRead(d,&o,b,mi,nv,s,n,0,&now) && now!=c->hash) {      /* a buffer busy for once is no reason to drop the parts */
             hw.changed++; hwFree(c); goto end; }
        c->checked=hw.frame;
    }
    if(c->state!=2) hwStep(d,c,skin,&o,b,mi,nv,s,n);
    if(c->coarse) {
        HwSlot *t=hwNear(c);
        if(!t) { end=HW_FARCOPY; goto end; }
        t->seen=hw.frame; c=t;
    }
    if(c->state==2 && !c->n) end=c->bad?HW_BUFFER:HW_NOFIT;
    if(c->state==2 && c->n) {
        int ready=hwUpload(d,c,&o);
        if(ready>0) hwSubmit(d,c,&o);
        end=ready>0?HW_DRAWN:ready?HW_DISTANT:HW_WAIT;
    }
end:
    count[end]++;
    hwLoud(&quiet);
    swDrop(&o);
}
#endif
