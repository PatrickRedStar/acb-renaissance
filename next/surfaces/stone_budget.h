/* Per-frame admission. A placement is not a geometry cache key. Its only
   privilege is a reserved CPU check, NEVER a draw without revalidation. */
#ifndef STONE_BUDGET_H
#define STONE_BUDGET_H
#define SW_ACTIVE 4
#define SW_PROBES 8
#define SW_HOLD 6
enum { SW_STONE,SW_TILES,SW_DOOR,SW_TRIM,SW_ORNAMENT };
typedef struct { unsigned normal, key; float height, outer, ramp; int form; } SwMaterial;
static const SwMaterial swMat[]={
    {0xc3e1033cu,0xfc1f7b74u,.035f,13.f,6.f,SW_TILES},
    {0x37b3f468u,0x0ee03349u,.020f, 8.f,4.f,SW_STONE},
    {0xf56101c5u,0x8cf6cf8cu,.012f, 7.f,3.f,SW_STONE},
    {0x600bb116u,0x4ca101b6u,.006f, 6.f,3.f,SW_STONE},
    {0xc0998276u,0xa9ad9535u,.014f, 9.f,4.f,SW_STONE},
    {0x678e2727u,0xf1349b86u,.018f, 8.f,4.f,SW_DOOR},
    {0xd8486d16u,0x9f798707u,.021f,10.f,5.f,SW_TRIM},
    {0x6bd034a2u,0x8e294ee9u,.016f, 9.f,5.f,SW_TRIM},
    {0xaa5cbaedu,0x0567e7f1u,.016f, 8.f,4.f,SW_DOOR},
    {0xde07949bu,0xb1ac1478u,.012f, 8.f,4.f,SW_ORNAMENT}
};
enum { SW_KINDS=sizeof(swMat)/sizeof(*swMat) };
typedef char SwKeyBits[SW_KINDS<=32 ? 1 : -1];
static int swClass(unsigned n,unsigned k) {
    for(int i=0;i<SW_KINDS;i++) if(swMat[i].normal==n && swMat[i].key==k) return i;
    return -1;
}
typedef struct {
    unsigned key,first,start,nv,faces;
    float world[12];
} SwPlace;
typedef struct { SwPlace id; unsigned seen; int active,used; } SwLease;
typedef struct {
    SwLease slot[SW_ACTIVE];
    unsigned frame,probes,total,missed,turn,skip;
} SwBudget;
static int swSamePlace(const SwPlace *a,const SwPlace *b) {
    if(a->key!=b->key || a->first!=b->first || a->start!=b->start ||
       a->faces!=b->faces || a->nv!=b->nv) return 0;
    for(int i=0;i<12;i++) if(a->world[i]!=b->world[i]) return 0;
    return 1;
}
static void swTick(SwBudget *b,unsigned frame) {
    if(frame==b->frame) return;
    /* Rotate the search window among previously unclaimed, possibly
       far-away draws. Residents are separate, independent of draw order. */
    b->turn=b->missed && b->turn+SW_PROBES<b->total ? b->turn+SW_PROBES : 0;
    b->skip=b->turn;
    b->frame=frame; b->probes=b->total=b->missed=0;
    for(int i=0;i<SW_ACTIVE;i++){
        SwLease *s=b->slot+i;
        if(s->active && frame-s->seen>SW_HOLD) s->active=0;
        s->used=0;
    }
}
/* Return resident slot, SW_ACTIVE for a new check, or -1 to keep y6.
   Redundant submissions of a placement get the unmodified game pass. */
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
    if(!vacancy) return -1;
    b->total++;
    if(b->skip){ b->skip--; return -1; }
    if(b->probes>=SW_PROBES){ b->missed++; return -1; }
    b->probes++;
    return SW_ACTIVE;
}
static int swAdmit(SwBudget *b,const SwPlace *p,int probe) {
    if(probe<0) return 0;
    if(probe<SW_ACTIVE) {
        b->slot[probe].seen=b->frame;
        return 1;
    }
    for(int i=0;i<SW_ACTIVE;i++) if(!b->slot[i].active) {
        SwLease *s=b->slot+i;
        s->id=*p; s->seen=b->frame; s->active=s->used=1;
        return 1;
    }
    return 0;
}
#endif
