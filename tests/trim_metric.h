#ifndef ROME_TRIM_METRIC_H
#define ROME_TRIM_METRIC_H
#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>

/* Zero-initialize once per run. Counts refer to overlapping pixel triples. */
typedef struct { uint64_t n, sum, peak, ge4, ge8, ge16, upper, upper8; } TrimBand;
typedef struct {
    TrimBand all, covered, edge, depth;
    uint64_t isolated, holes, invalid, jumps, jumpWindows, jumpPeak, coincident8;
} TrimMetric;

static inline unsigned tmRecord(TrimBand *t, int a, int b, int c) {
    int u=b-a, v=b-c;
    unsigned h=0;
    if(u>0 && v>0) h=(unsigned)(u<v?u:v);
    if(u<0 && v<0) h=(unsigned)(u>v?-u:-v);
    t->n++; t->sum+=h;
    if(h>t->peak) t->peak=h;
    t->ge4+=h>=4; t->ge8+=h>=8; t->ge16+=h>=16;
    t->upper+=h>0 && u>0; t->upper8+=h>=8 && u>0;
    return h;
}

/* A8R8G8B8: R luminance, G binary coverage, B height. Skip malformed masks.
   Depth statistics require 111. Each such window offers two depth steps. */
static inline void tmAdd(TrimMetric *m,const uint32_t *a,const uint32_t *b,const uint32_t *c,int n) {
    for(int i=0;i<n;i++) {
        int x=(a[i]>>8)&255, y=(b[i]>>8)&255, z=(c[i]>>8)&255;
        if((x&&x!=255)||(y&&y!=255)||(z&&z!=255)){ m->invalid++; continue; }
        int p=(a[i]>>16)&255, q=(b[i]>>16)&255, r=(c[i]>>16)&255;
        tmRecord(&m->all,p,q,r);
        if(x&&y&&z) {
            unsigned h=tmRecord(&m->covered,p,q,r);
            int l=a[i]&255, mid=b[i]&255, right=c[i]&255;
            tmRecord(&m->depth,l,mid,right);
            int s=l>mid?l-mid:mid-l, t=right>mid?right-mid:mid-right;
            unsigned peak=(unsigned)(s>t?s:t);
            m->jumps+=(s>8)+(t>8); m->jumpWindows+=peak>8;
            m->coincident8+=peak>8 && h>=8;
            if(peak>m->jumpPeak) m->jumpPeak=peak;
        } else if(x==z && x!=y) {
            tmRecord(&m->edge,p,q,r);
            m->isolated+=y!=0; m->holes+=y==0;
        }
    }
}

static inline void tmPrintBand(FILE *out,const char *name,const TrimBand *b) {
    fprintf(out,"\"%s\":{\"n\":%" PRIu64 ",\"sum\":%" PRIu64 ",\"peak\":%" PRIu64
            ",\"ge4\":%" PRIu64 ",\"ge8\":%" PRIu64 ",\"ge16\":%" PRIu64
            ",\"upper\":%" PRIu64 ",\"upper8\":%" PRIu64 "}",
            name,b->n,b->sum,b->peak,b->ge4,b->ge8,b->ge16,b->upper,b->upper8);
}
static inline void tmPrint(FILE *out,const TrimMetric *m) {
    fputc('{',out); tmPrintBand(out,"all",&m->all);
    fputc(',',out); tmPrintBand(out,"covered",&m->covered);
    fputc(',',out); tmPrintBand(out,"edge",&m->edge);
    fputc(',',out); tmPrintBand(out,"depth",&m->depth);
    fprintf(out,",\"isolated\":%" PRIu64 ",\"holes\":%" PRIu64 ",\"invalid\":%" PRIu64
            ",\"jumps\":%" PRIu64 ",\"jumpWindows\":%" PRIu64 ",\"jumpPeak\":%" PRIu64
            ",\"coincident8\":%" PRIu64 "}",m->isolated,m->holes,m->invalid,m->jumps,
            m->jumpWindows,m->jumpPeak,m->coincident8);
}
#endif
