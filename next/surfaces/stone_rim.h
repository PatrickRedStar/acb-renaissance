/* Position-only guard for projecting a rim. A split in indices, UVs or
   shading is not evidence that the adjacent surface ends here. Call once
   after swPlan on the render thread, never concurrently or recursively. */
#ifndef STONE_RIM_H
#define STONE_RIM_H

enum { SW_RIM_COUNT=3*SW_MAXF, SW_RIM_LEAVES=(SW_RIM_COUNT+3)/4 };
typedef struct { float lo[3],hi[3]; } SwRimBox;
typedef struct {
    SwRimBox edge[SW_RIM_COUNT],tree[2*SW_RIM_LEAVES];
    unsigned key[SW_RIM_COUNT],bins[256];
    SwU16 id[SW_RIM_COUNT],tmp[SW_RIM_COUNT];
} SwRimScratch;
typedef char SwRimFits[sizeof(SwRimScratch)<=128*1024 && SW_RIM_COUNT<65536 ? 1 : -1];

static const float *swRimPoint(const SwInput *in,unsigned id,unsigned step) {
    return in->v[in->ix[3*(id/3)+(id%3+step)%3]].p;
}
static void swRimUnion(SwRimBox *a,const SwRimBox *b) {
    for(int k=0;k<3;k++) {
        if(b->lo[k]<a->lo[k]) a->lo[k]=b->lo[k];
        if(b->hi[k]>a->hi[k]) a->hi[k]=b->hi[k];
    }
}
static int swRimNear(const SwRimBox *a,const SwRimBox *b) {
    for(int k=0;k<3;k++)
        if(a->lo[k]-b->hi[k]>.00025f || b->lo[k]-a->hi[k]>.00025f) return 0;
    return 1;
}
/* Interpolate both lines at the two ends of their common interval. Use
   the strongest coordinate of the longer span, even on vertical roofs.
   A point touch is allowed. A partly covered edge is closed in full.
   The small local tolerance is conservative at quantized UV seams. */
static int swRimOverlap(const SwInput *in,const SwRimBox *box,unsigned i,unsigned j) {
    const SwRimBox *a=box+i,*b=box+j;
    int axis=0;
    float length=0;
    for(int k=0;k<3;k++) {
        float s=a->hi[k]-a->lo[k],t=b->hi[k]-b->lo[k];
        if(t>s) s=t;
        if(s>length) { length=s; axis=k; }
    }
    float lo=a->lo[axis]>b->lo[axis]?a->lo[axis]:b->lo[axis];
    float hi=a->hi[axis]<b->hi[axis]?a->hi[axis]:b->hi[axis];
    if(!(hi>lo)) return 0;
    const float *p=swRimPoint(in,i,1),*q=swRimPoint(in,i,2);
    const float *r=swRimPoint(in,j,1),*s=swRimPoint(in,j,2);
    double x=(double)q[axis]-p[axis],y=(double)s[axis]-r[axis];
    for(int k=0;k<3;k++) if(k!=axis) {
        double u=((double)q[k]-p[k])/x,v=((double)s[k]-r[k])/y;
        double slope=u-v;
        if(!(slope>=-.02 && slope<=.02)) return 0;
        double first=(double)p[k]-r[k]+u*((double)lo-p[axis])-v*((double)lo-r[axis]);
        double last=first+slope*((double)hi-lo);
        if(first<-.00025 || first>.00025 || last<-.00025 || last>.00025) return 0;
    }
    return 1;
}
/* Ten bits per axis, interleaved into a 30-bit Morton code. This sort
   only groups nearby boxes. It never decides whether two edges coincide. */
static unsigned swRimBits(unsigned x) {
    x=(x|(x<<16))&0x030000ffu;
    x=(x|(x<<8)) &0x0300f00fu;
    x=(x|(x<<4)) &0x030c30c3u;
    return (x|(x<<2))&0x09249249u;
}
static void swRimSort(SwRimScratch *w,unsigned n,const SwRimBox *bounds) {
    float scale[3];
    for(int k=0;k<3;k++) {
        float span=bounds->hi[k]-bounds->lo[k];
        scale[k]=span>1.e-6f?511.5f/span:0;
    }
    for(unsigned i=0;i<n;i++) {
        const SwRimBox *a=w->edge+i;
        unsigned key=0;
        for(int k=0;k<3;k++) {
            float t=(a->lo[k]-bounds->lo[k])+(a->hi[k]-bounds->lo[k]);
            unsigned x=(unsigned)(t*scale[k]);
            key|=swRimBits(x>1023?1023:x)<<k;
        }
        w->key[i]=key; w->id[i]=(SwU16)i;
    }
    SwU16 *a=w->id,*b=w->tmp;
    for(int shift=0;shift<32;shift+=8) {
        for(int k=0;k<256;k++) w->bins[k]=0;
        for(unsigned i=0;i<n;i++) w->bins[(w->key[i]>>shift)&255]++;
        unsigned start=0;
        for(int k=0;k<256;k++) {
            unsigned count=w->bins[k]; w->bins[k]=start; start+=count;
        }
        for(unsigned i=0;i<n;i++) b[w->bins[(w->key[a[i]]>>shift)&255]++]=a[i];
        SwU16 *tmp=a; a=b; b=tmp;
    }
}
static void swRimBoundaries(const SwInput *in,SwU8 *out) {
    static SwRimScratch w;
    if(!out) return;
    for(unsigned f=0;f<SW_MAXF;f++) out[f]=0;
    if(!in || !in->faces || in->faces>SW_MAXF || in->count<3 || in->count>SW_LIMIT) return;
    unsigned n=3*in->faces, leaves=(n+3)/4;
    for(unsigned i=0;i<n;i++) if(in->ix[i]>=in->count) return;
    SwRimBox bounds={{1024,1024,1024},{-1024,-1024,-1024}};
    for(unsigned i=0;i<n;i++) {
        const float *a=swRimPoint(in,i,1),*b=swRimPoint(in,i,2);
        SwRimBox *box=w.edge+i;
        int valid=0;
        for(int k=0;k<3;k++) {
            if(!(a[k]>=-1024 && a[k]<=1024 && b[k]>=-1024 && b[k]<=1024)) return;
            box->lo[k]=a[k]<b[k]?a[k]:b[k];
            box->hi[k]=a[k]>b[k]?a[k]:b[k];
            valid|=a[k]!=b[k];
        }
        if(!valid) return;
        swRimUnion(&bounds,box);
    }
    swRimSort(&w,n,&bounds);
    for(unsigned i=0;i<n;i++) {
        SwRimBox *box=w.tree+leaves+i/4;
        if(i%4) swRimUnion(box,w.edge+w.id[i]);
        else *box=w.edge[w.id[i]];
    }
    for(unsigned node=leaves-1;node;node--) {
        w.tree[node]=w.tree[2*node];
        swRimUnion(w.tree+node,w.tree+2*node+1);
    }
    /* Every query includes previously closed neighbours. A long segment
       may cover several shorter ones, including two halves of a T-joint.
       Pathological fans cost bounded work and get no projecting rim. */
    unsigned visits=128*n,pairs=32*n;
    for(unsigned f=0;f<in->faces;f++) out[f]=7;
    for(unsigned i=0;i<n;i++) {
        if(!(out[i/3]&(1u<<(i%3)))) continue;
        unsigned stack[16]={1},depth=1;
        while(depth) {
            unsigned node=stack[--depth];
            if(!visits--) goto unknown;
            if(!swRimNear(w.edge+i,w.tree+node)) continue;
            if(node<leaves) {
                if(depth>14) goto unknown;
                stack[depth++]=2*node+1; stack[depth++]=2*node;
                continue;
            }
            unsigned start=4*(node-leaves);
            for(unsigned k=start;k<n && k<start+4;k++) {
                unsigned j=w.id[k];
                if(i==j || !swRimNear(w.edge+i,w.edge+j)) continue;
                if(!pairs--) goto unknown;
                if(swRimOverlap(in,w.edge,i,j)) {
                    out[i/3]&=(SwU8)~(1u<<(i%3));
                    out[j/3]&=(SwU8)~(1u<<(j%3));
                    depth=0;
                    break;
                }
            }
        }
    }
    return;
unknown:
    for(unsigned f=0;f<in->faces;f++) out[f]=0;
}
#endif
