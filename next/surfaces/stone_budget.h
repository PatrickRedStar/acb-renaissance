/* Per-frame admission. A placement is not a geometry cache key. Its only
   privilege is a reserved CPU check, NEVER a draw without revalidation. */
#ifndef STONE_BUDGET_H
#define STONE_BUDGET_H
#include <string.h>
/* 24 meshes at the 34 300-vertex cap are 52 MB, doubled by the managed
   pool. SwBuildQueue keeps one bit per slot, so 32 is the hard limit. */
#define SW_ACTIVE 24
#define SW_PROBES 8
#define SW_HOLD 6
#define SW_SLICE_VERTICES 5200
typedef char SwSlotBits[SW_ACTIVE<=32 ? 1 : -1];

/* Count distinct frames, not draws. Multiple placements in a frame can
   cross higher thresholds but cannot inflate the lower counters. */
enum { SW_WARM,SW_ADMITTED,SW_DRAW,SW_HALF,SW_STRONG,SW_STAGES };
typedef struct {
    unsigned n[SW_STAGES],last[SW_STAGES],peak,stamp;
} SwPace;
static inline int swRecordPace(SwPace *p,unsigned frame,int event,float weight) {
    int lo=event,hi=event,first=0;
    if(event==SW_DRAW) {
        if(!(weight>0 && weight<=1)) return 0;
        unsigned value=(unsigned)(weight*1000.f);
        if(value>p->peak) p->peak=value;
        hi=weight>=.9f ? SW_STRONG : weight>=.5f ? SW_HALF:SW_DRAW;
    }
    for(int j=lo;j<=hi;j++) {
        if(p->n[j] && p->last[j]==frame) continue;
        if(++p->n[j]==1) first=1;
        p->last[j]=frame;
    }
    if(!first && (frame-p->stamp<600u ||
       (event==SW_ADMITTED && p->n[SW_DRAW] && frame-p->last[SW_DRAW]==1))) return 0;
    p->stamp=frame;
    return 1;
}

/* Collect the closest validated placement for each unfinished mesh.
   One frame of observation avoids spending this frame's only slice on
   whichever surface the engine happens to submit first. No D3D resources
   are retained here. The selected mesh must pass all checks again. */
typedef struct {
    unsigned frame,pending,chosen,age[SW_ACTIVE];
    float distance[SW_ACTIVE];
} SwBuildQueue;

/* A recycled slot must not inherit another mesh's priority or age. */
static void swForgetBuild(SwBuildQueue *q,int i) {
    unsigned bit=1u<<i;
    q->pending&=~bit;
    if(q->chosen==bit) q->chosen=0;
    q->age[i]=0;
}

/* After 28 consecutive visible frames, finish older jobs first. A cold
   mesh needs fewer slices than this even with whole-face rounding. */
enum { SW_BUILD_WAIT=28 };
static void swPickBuild(SwBuildQueue *q,unsigned frame) {
    unsigned visible=frame-q->frame==1 ? q->pending : 0;
    int best=-1;
    unsigned oldest=0;
    for(int i=0;i<SW_ACTIVE;i++){
        if(!(visible & (1u<<i))) { q->age[i]=0; continue; }
        q->age[i]++;
        unsigned due=q->age[i]>=SW_BUILD_WAIT ? q->age[i] : 0;
        if(best<0 || due>oldest || (due==oldest && q->distance[i]<q->distance[best])){
            best=i; oldest=due;
        }
    }
    q->chosen=best<0 ? 0 : 1u<<best;
    q->frame=frame;
    q->pending=0;
}

/* Return the number of complete faces to build. Keep recording offers
   after the slice has been spent, including shared mesh placements. */
static int swBuildCount(SwBuildQueue *q,int enabled,int frame,int *lastSlice,
                        int slot,float distance,int remaining,int vpf) {
    if(remaining<=0 || vpf<=0 || vpf>SW_SLICE_VERTICES) return 0;
    unsigned bit=1u<<slot;
    if(enabled) {
        if(q->frame!=(unsigned)frame) swPickBuild(q,(unsigned)frame);
        if(!(q->pending&bit) || distance<q->distance[slot]) q->distance[slot]=distance;
        q->pending|=bit;
        if(q->chosen!=bit) return 0;
    }
    if(*lastSlice==frame) return 0;
    *lastSlice=frame;
    int limit=SW_SLICE_VERTICES/vpf;
    if(remaining>limit) return limit;
    swForgetBuild(q,slot);
    return remaining;
}
enum { SW_STONE,SW_TILES,SW_DOOR,SW_TRIM,SW_ORNAMENT,SW_CASTLE,SW_CORNICE };
typedef struct { unsigned normal, key; float height, outer, ramp; int form; } SwMaterial;
static const SwMaterial swMat[]={
    /* At 1440 lines and a 45 degree field a rise of h covers 1738*h/d
       pixels. Every carved row fades out where that reaches about three.
       A climber must still see real ledges: no row rises more than half of the
       protrusion which nine in ten of the game's own holds have on that wall. */
    {0xc3e1033cu,0xfc1f7b74u,.045f,26.f,13.f,SW_TILES},
    {0x37b3f468u,0x0ee03349u,.040f,23.f,12.f,SW_STONE},
    {0xf56101c5u,0x8cf6cf8cu,.020f,12.f,6.f,SW_STONE},
    {0x600bb116u,0x4ca101b6u,.012f, 8.f,4.f,SW_STONE},
    {0xc0998276u,0xa9ad9535u,.025f,14.f,7.f,SW_STONE},
    {0x678e2727u,0xf1349b86u,.020f,11.f,6.f,SW_DOOR},
    {0xd8486d16u,0x9f798707u,.020f,12.f,6.f,SW_TRIM},
    {0x6bd034a2u,0x8e294ee9u,.024f,14.f,7.f,SW_TRIM},
    {0xaa5cbaedu,0x0567e7f1u,.018f,10.f,5.f,SW_DOOR},
    {0xde07949bu,0xb1ac1478u,.018f,10.f,5.f,SW_ORNAMENT},
    {0x54413647u,0x3d35fddau,.034f,19.f,9.f,SW_CASTLE},
    {0x46be990du,0x56fe7441u,.022f,12.f,6.f,SW_DOOR},
    {0x18164e9fu,0x8737c7d1u,.021f,12.f,6.f,SW_DOOR},
    /* Smooth stone curve for the shared trim. Leave its colour map intact. */
    {0xd584afbcu,0x99ec77c0u,.006f, 8.f,4.f,SW_CORNICE},
    {0x2adde00au,0x0c66edeeu,.004f, 7.f,3.5f,SW_CORNICE},
    /* TrimFronton_01. Rounded stone relief, only on the supported opaque pass. */
    {0xa6ad4fdbu,0x5df42f6cu,.004f, 7.f,3.5f,SW_CORNICE},
    {0xa1afe833u,0xc28cbda0u,.004f, 7.f,3.5f,SW_CORNICE},
    /* Marble_01A ashlar and EmbossStone_01A rustication. The game draws
       them as the first layer of the two-layer program. */
    {0x92030ac5u,0x2b8ea71fu,.022f,13.f,7.f,SW_STONE},
    {0xc2d95c6cu,0x97e85d8bu,.030f,17.f,9.f,SW_STONE}
};
enum { SW_KINDS=sizeof(swMat)/sizeof(*swMat) };
typedef char SwKeyBits[SW_KINDS<=32 ? 1 : -1];
static int swClass(unsigned n,unsigned k) {
    for(int i=0;i<SW_KINDS;i++) if(swMat[i].normal==n && swMat[i].key==k) return i;
    return -1;
}
/* The two M_Door atlases share the raised-panel profile. The other door
   materials retain their original curve, including when steps are enabled. */
static inline int swPanelMode(const SwMaterial *m,int steps) {
    if(m->form!=SW_DOOR) return 0;
    if(steps && ((m->key==0xf1349b86u && m->normal==0x678e2727u) ||
                 (m->key==0x0567e7f1u && m->normal==0xaa5cbaedu))) return 2;
    return 1;
}
typedef struct {
    unsigned key,first,start,nv,faces;
    float world[12];
} SwPlace;
#define SW_GAIN .05f
#define SW_KEEP .025f
enum { SW_SCAN=SW_ACTIVE+1, SW_FADE=8, SW_CHALLENGERS=4 };
typedef struct {
    SwPlace id;
    unsigned seen,born;
    int active,used,cache;
    float rank; /* swRank: size on screen, 0 beyond the material range */
} SwLease;
typedef struct {
    SwLease slot[SW_ACTIVE];
    unsigned frame,probes,total,missed,turn,skip;
    /* With all placements occupied, a challenger must outrank the
       weakest one by SW_GAIN and stay SW_KEEP ahead for eight steps. The
       margin stops two walls from swapping. Misses reverse the fade.
       The outgoing placement keeps its cache through the fade. */
    SwPlace next;
    unsigned scans,promoted;
    int enabled,weak,retire,phase,confirmed,checked,reserved;
    float floor;
} SwBudget;
/* Size on screen in 0..1. close = metres from the camera to the mesh, ahead =
   metres to it from a point SW_AHEAD in front of the camera, where the player
   stands. A wall a player faces beats the same wall beside or behind him.
   size = longest side of the mesh, metres: small parts give way to walls. */
#define SW_AHEAD 4.f
static inline float swRank(float close,float ahead,float size) {
    float s=size<.5f?.5f:size>4?4:size,d=.5f*(close+ahead);
    s=2+.75f*s;
    return close>=0 && ahead>=0 ? s/(s+d) : 0;
}
/* Boxes of meshes which were read once. With them every draw can be ranked
   without reading its vertices, so only the best SW_ACTIVE of the frame are
   ever inspected. need = their weakest rank in the previous frame. */
enum { SW_GUESSES=4096, SW_BINS=64 };
typedef struct { unsigned tag,dead,seen; float lo[3],hi[3]; } SwGuess;
typedef struct { SwGuess mesh[SW_GUESSES]; unsigned frame,bin[SW_BINS]; float need; } SwView;
static inline SwGuess *swGuess(SwView *v,const SwPlace *p,unsigned buffer) {
    unsigned h=2166136261u,k[6]={p->key,p->first,p->start,p->nv,p->faces,buffer};
    for(int i=0;i<6;i++) h=(h^k[i])*16777619u;
    h^=h>>15; if(!h) h=1;
    /* Four places per mesh. The one seen longest ago gives way, so visible meshes do not erase each other. */
    SwGuess *g=0;
    for(unsigned i=0;i<4;i++) {
        SwGuess *q=v->mesh+((h+i)&(SW_GUESSES-1));
        if(q->tag==h) { q->seen=v->frame; return q; }
        if(!g || v->frame-q->seen>v->frame-g->seen) g=q;
    }
    memset(g,0,sizeof *g); g->tag=h; g->seen=v->frame; g->hi[0]=-1;      /* hi<lo: not read yet */
    return g;
}
static inline void swViewTick(SwView *v,unsigned frame) {
    if(v->frame==frame) return;
    int n=0,i=SW_BINS;
    while(i>0 && n<SW_ACTIVE) n+=v->bin[--i];
    v->need=n<SW_ACTIVE || frame!=v->frame+1 ? 0 : i*(1.f/SW_BINS);
    memset(v->bin,0,sizeof v->bin);
    v->frame=frame;
}
/* Count a visible mesh. 0 = others deserve the budget more. */
static inline int swDeserves(SwView *v,float rank) {
    int i=(int)(rank*SW_BINS);
    v->bin[i<0?0:i>=SW_BINS?SW_BINS-1:i]++;
    return rank>=v->need;
}
static int swSamePlace(const SwPlace *a,const SwPlace *b) {
    if(a->key!=b->key || a->first!=b->first || a->start!=b->start ||
       a->faces!=b->faces || a->nv!=b->nv) return 0;
    for(int i=0;i<12;i++) if(a->world[i]!=b->world[i]) return 0;
    return 1;
}
static inline int swResident(const SwBudget *b,const SwPlace *p) {
    for(int i=0;i<SW_ACTIVE;i++) if(b->slot[i].active && swSamePlace(&b->slot[i].id,p)) return 1;
    return 0;
}
static int swCacheBusy(const SwBudget *b,int slot) {
    for(int i=0;i<SW_ACTIVE;i++)
        if(b->slot[i].active && b->slot[i].cache==slot) return 1;
    return 0;
}
static float swGain(const SwBudget *b,int probe) {
    if(!b->enabled) return 1;
    if(probe<0 || probe>=SW_ACTIVE) return 0;
    /* A newly admitted placement can share an old, already warm mesh. */
    unsigned age=b->frame-b->slot[probe].born;
    if(age<18){
        float u=age*(1.f/18.f);
        return u*u*(3-2*u);
    }
    if(!b->retire || probe!=b->retire-1) return 1;
    float f=b->phase*(1.f/SW_FADE);
    return 1-f*f*(3-2*f);
}
static void swTick(SwBudget *b,unsigned frame) {
    if(frame==b->frame) return;
    /* Step by the number actually inspected. A short scan must not
       skip every other group of four placements on dense streets. */
    b->turn=b->missed && b->turn+b->probes<b->total ? b->turn+b->probes : 0;
    b->skip=b->turn;
    int consecutive=frame==b->frame+1;
    b->frame=frame; b->probes=b->total=b->missed=0;
    b->weak=b->reserved=0;
    int full=1;
    for(int i=0;i<SW_ACTIVE;i++){
        SwLease *s=b->slot+i;
        if(s->active && frame-s->seen>SW_HOLD) s->active=0;
        if(!s->active) full=0;
        s->used=0;
    }
    if(b->retire){
        SwLease *s=b->slot+b->retire-1;
        if(!s->active) b->phase=b->retire=0;
        else if(full && consecutive && b->confirmed) {
            if(++b->phase==SW_FADE){
                s->active=0;
                b->reserved=1; b->phase=b->retire=0;
                full=0;
            }
        } else {
            if(b->phase) b->phase--;
            if(!b->phase) b->retire=0;
        }
    }
    b->confirmed=b->checked=0;
    if(full && b->enabled && !b->retire && consecutive) {
        b->floor=1;
        for(int i=0;i<SW_ACTIVE;i++) {
            SwLease *s=b->slot+i;
            if(frame-s->seen==1 && frame-s->born>=18 && s->rank<b->floor) {
                b->floor=s->rank; b->weak=i+1;
            }
        }
    }
}
/* A competing probe may only establish eligibility, never draw.
   New residents revalidate the input and state every frame. */
static int swProbe(SwBudget *b,const SwPlace *p,unsigned frame) {
    swTick(b,frame);
    int vacancy=0;
    for(int i=0;i<SW_ACTIVE;i++) {
        SwLease *s=b->slot+i;
        if(!s->active) vacancy=1;
        else if(swSamePlace(&s->id,p)) {
            if(s->used) return -1;
            s->used=1;
            return i;
        }
    }
    if(b->reserved || b->retire) {
        if(b->checked || !swSamePlace(p,&b->next)) return -1;
        b->checked=1;
        b->probes++;
        if(b->reserved) return SW_ACTIVE;
        b->scans++;
        return SW_SCAN;
    }
    if(!vacancy && !b->weak) return -1;
    b->total++;
    if(b->skip){ b->skip--; return -1; }
    if(b->probes>=(vacancy ? SW_PROBES : SW_CHALLENGERS)){ b->missed++; return -1; }
    b->probes++;
    if(!vacancy){ b->scans++; return SW_SCAN; }
    return SW_ACTIVE;
}
static int swCanChallenge(const SwBudget *b,float rank) {
    float need=b->retire ? b->slot[b->retire-1].rank+SW_KEEP : b->floor+SW_GAIN;
    return rank>=need && rank<=1.f;
}
static void swConfirm(SwBudget *b,const SwPlace *p,float rank) {
    if(!swCanChallenge(b,rank)) return;
    if(!b->retire && b->weak){
        b->retire=b->weak;
        b->next=*p;
        b->checked=1;
    }
    if(b->retire && swSamePlace(p,&b->next)) b->confirmed=1;
}
static int swAdmit(SwBudget *b,const SwPlace *p,int probe,int cache,float rank) {
    if(probe<0 || probe>SW_ACTIVE) return 0;
    if(probe<SW_ACTIVE) {
        SwLease *s=b->slot+probe;
        s->seen=b->frame; s->rank=rank; s->cache=cache;
        return 1;
    }
    for(int i=0;i<SW_ACTIVE;i++) if(!b->slot[i].active) {
        SwLease *s=b->slot+i;
        s->id=*p; s->seen=s->born=b->frame; s->active=s->used=1;
        s->cache=cache; s->rank=rank;
        if(b->reserved) b->promoted++;
        return 1;
    }
    return 0;
}
#endif
