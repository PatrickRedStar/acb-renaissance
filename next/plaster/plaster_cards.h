/* A part of a house in a format plRead does not know may be a hold. The list of the
   game's own climbing edges (layer holds) is written house by house, so the entries
   next to one that is known for this house belong to it too. Their edges get the
   same margin. Included after holds_d9.h, does nothing without it. */
#ifndef PLASTER_CARDS_H
#define PLASTER_CARDS_H
enum { PL_NEAR=4 };      /* entries to either side. On the real list this finds 89 % of a house, and 85 % of what it takes is right; the rest only costs a little brick */
static int plCards(PlMesh *m) {
#ifdef HOLDS_D9_H
    const HoEntry *known=0; int found=0; float T[12];
    if(!ho.on) return 0;
    for(int i=0;i<HO_SLOTS && !known;i++) {
        const HoSlot *s=ho.slot+i;
        if(s->state!=2) continue;
        if(s->vb==(void*)m->part.vb && s->start==m->part.start && s->faces==m->part.n) known=s->e;
        for(int k=0;k<m->parts && !known;k++) {
            const PlPart *q=m->part_+k;
            if(s->vb==(void*)q->vb && s->start==q->start && s->faces==q->n && q->at[0]==m->w[3] && q->at[1]==m->w[7] && q->at[2]==m->w[11]) known=s->e;
        }
    }
    if(!known) return -1;      /* not read yet */
    plFrameOf(m,m->w,T);
    for(DWORD i=0;i<ho.entries;i++) {
        const HoEntry *e=ho.entry+i; int rank=0,out=0;
        /* Entries are sorted by hash, their points lie in the order of the houses. */
        DWORD a=e->first<known->first?e->first:known->first,b=e->first<known->first?known->first:e->first;
        if(b-a>PL_NEAR*4096) continue;
        for(DWORD j=0;j<ho.entries;j++) rank+=ho.entry[j].first>a && ho.entry[j].first<=b;
        if(rank>PL_NEAR) continue;
        for(int r=0;r<3;r++) {
            float lo=T[4*r+3],hi=lo;
            for(int c=0;c<3;c++) { float x=T[4*r+c]*e->lo[c],y=T[4*r+c]*e->hi[c]; lo+=x<y?x:y; hi+=x<y?y:x; }
            if(lo<m->frame.lo[r]-1 || hi>m->frame.hi[r]+1) out=1;
        }
        if(out) continue;
        for(DWORD q=0;q<e->quads;q++) for(int half=0;half<2;half++) {
            float o[3][3];
            for(int k=0;k<3;k++) {
                const short *p=ho.point[e->first+4*q+(k?k+half:0)].p; float g=ab((float)p[3])*3.81481368e-6f;
                for(int r=0;r<3;r++) o[k][r]=(T[4*r]*p[0]+T[4*r+1]*p[1]+T[4*r+2]*p[2])*g+T[4*r+3];
            }
            plHold(pl.bits[m-pl.near_],0,&m->frame,(const float(*)[3])o);
            for(int r=0;r<3;r++) { float x=o[1][r]; o[1][r]=o[2][r]; o[2][r]=x; }      /* the strips face either way */
            plHold(pl.bits[m-pl.near_],0,&m->frame,(const float(*)[3])o);
        }
        found+=(int)e->edges;
    }
    return found;
#else
    (void)m; return 0;
#endif
}
#endif
