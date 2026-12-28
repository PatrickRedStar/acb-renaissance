/* Shutters, sills, surrounds and flower boxes for the windows of the atlases
   R_Windows_01A (469065ea) and M_Windows_01A (b662d5f2). Portable CPU part: no D3D, heap or globals.
   Needs stone_mesh.h, ab(), sq(). Built against the 280 meshes of the game which
   use them: glass is a modelled quad with a part of the atlas on it, the
   atlas is stored upside down (v grows upwards), and all materials of a house
   share one vertex buffer, so walls, frames and grilles can be measured. */
#ifndef HOUSE_WINDOW_H
#define HOUSE_WINDOW_H
#define HW_WINDOWS 16
#define HW_VERTS 12288
#define HW_FACES 8192
#define HW_CELLS 160             /* glass triangles before merging */
#define HW_NEAR 1024
#define HW_UNIT 3.81481368e-6f   /* c4.x of the game's vertex shader */
#define HW_LEAF .04f             /* projection from the supporting surface, metres */
#define HW_SILL .09f
#define HW_SILL_H .08f
#define HW_JAMB .12f             /* surround: width and projection */
#define HW_JAMB_H .045f
#define HW_BOX .10f
#define HW_FLAT .05f             /* unevenness allowed under a sill */
#define HW_FRAME .16f            /* and under a shutter, which hangs over the frame */
#define HW_DEEP .35f             /* deepest accepted window recess */
#define HW_FRONT 1.f             /* anything up to here in front of the wall blocks */

/* The faces of one house around the window's faces first..first+n in an index
   buffer that may hold more meshes. In all 280 meshes of the game the materials
   use separate rising vertex ranges and the first face is 0 1 2, so lower
   indices belong to the house up to that face, higher ones until they drop. */
static int hwSpan(const SwU16 *ix,unsigned total,unsigned first,unsigned n,unsigned *from,unsigned *to,unsigned *count) {
    unsigned lo=65536,hi=0,a=first,b=first+n;
    if(!n || first>total || n>total-first || n>HW_FACES) return 0;
    for(unsigned i=3*a;i<3*b;i++) { if(ix[i]<lo) lo=ix[i]; if(ix[i]>hi) hi=ix[i]; }
#define HW_START(f) (ix[3*(f)]==0 && ix[3*(f)+1]==1 && ix[3*(f)+2]==2)
    while(!HW_START(a)) {
        const SwU16 *t=ix+3*a-3;
        if(!a || b-a==HW_FACES || t[0]>=lo || t[1]>=lo || t[2]>=lo) return 0;
        a--;
    }
#undef HW_START
    for(;b<total;b++) {
        const SwU16 *t=ix+3*b;
        if(t[0]<=hi || t[1]<=hi || t[2]<=hi) break;
        if(b-a==HW_FACES) return 0;
    }
    *from=a; *to=b; *count=0;
    for(unsigned i=3*a;i<3*b;i++) if(ix[i]>=*count) *count=ix[i]+1u;
    return *count<=HW_VERTS;
}

/* Glass in atlas pixels of a 2576x1288 view. open: may get shutters. */
typedef struct { float u0,v0,u1,v1; int open; } HwZone;
#define HW_U(x) ((x)*(1.f/2576))
#define HW_V(y) ((y)*(1.f/1288))
#define HW_ZONE(a,b,c,d,o) {HW_U((a)-8),HW_V((b)-8),HW_U((c)+8),HW_V((d)+8),o}
static const HwZone hwRich[]={
    HW_ZONE( 322, 335, 526, 985,1),   /* barred */
    HW_ZONE( 526, 335, 728,1190,0),   /* closed louvres */
    HW_ZONE( 920, 405,1322,1112,1),   /* leaded glass */
    HW_ZONE(1650,  80,1900, 322,1),   /* square lattice */
    HW_ZONE(1585, 490,1965,1050,1),   /* bottle glass */
    HW_ZONE(2055,   0,2350, 292,1),   /* panes below the arch */
    HW_ZONE(2110, 765,2402,1222,0),   /* closed grey shutters */
    HW_ZONE( 975,  30,1120, 212,1),   /* small barred */
    HW_ZONE(   0, 645, 222,1240,0)    /* closed brown shutters */
};
/* The second one was measured in a view of 2048x1024. */
#define HW_M(x) ((x)*(2576.f/2048))
#define HW_MID(a,b,c,d,o) HW_ZONE(HW_M(a),HW_M(b),HW_M(c),HW_M(d),o)
static const HwZone hwPlain[]={
    HW_MID(  28,  58, 174, 106,1), HW_MID(  28, 122, 174, 302,1), HW_MID(  28, 350, 174, 467,1),   /* barred */
    HW_MID(   6, 590, 156,1000,1),
    HW_MID( 366, 100, 450, 387,1), HW_MID( 497, 102, 638, 387,1),   /* fine lattice */
    HW_MID(1008,  22,1173, 336,1),                                  /* wide lattice, one half */
    HW_MID(1176,   2,1376, 546,0),                                  /* closed boards */
    HW_MID(1402, 176,1548, 428,1), HW_MID(1408,  26,1696,  90,1),
    HW_MID(1210, 576,1280, 800,1),                                  /* below an arch, one half */
    HW_MID(1724, 116,1862, 503,1), HW_MID(1922, 152,2010, 503,1),
    HW_MID( 850, 850, 975, 960,1), HW_MID(1085, 838,1170, 980,1)
};
/* What an atlas offers. Shutter: columns from the hinge, then rails and fields
   in turn from the bottom. The rest are rectangles u0 v0 u1 v1, v0 at the top. */
typedef struct {
    unsigned key; const HwZone *zone; int zones,louvre,rows;
    float a[4],b[8],stone[4],post[4],board[4];
} HwSkin;
#define HW_RECT(a,b,c,d) {HW_U(a),HW_V(b),HW_U(c),HW_V(d)}
#define HW_N(x) (int)(sizeof(x)/sizeof(*(x)))
static const HwSkin hwSkin[]={
    {0x469065eau,hwRich,HW_N(hwRich),1,5,{2,34,188,218},{648,697,985,1040,1203,1238},
        HW_RECT(330,312,720,262),HW_RECT(245,880,312,590),HW_RECT(192,1230,214,660)},
    {0xb662d5f2u,hwPlain,HW_N(hwPlain),0,7,{HW_M(1374),HW_M(1340),HW_M(1227),HW_M(1179)},
        {HW_M(2),HW_M(14),HW_M(178),HW_M(201),HW_M(346),HW_M(380),HW_M(512),HW_M(544)},
        HW_RECT(HW_M(790),HW_M(794),HW_M(1168),HW_M(756)),HW_RECT(HW_M(164),HW_M(985),HW_M(232),HW_M(640)),HW_RECT(HW_M(1178),HW_M(785),HW_M(1206),HW_M(560))}
};
enum { HW_SKINS=sizeof(hwSkin)/sizeof(*hwSkin) };

typedef struct { float p[4],uv[2],light; SwU8 normal[4],tangent[4],color[4]; } HwSource;
/* A whole house in model units. first, n: the faces drawn with this atlas. */
typedef struct { HwSource v[HW_VERTS]; SwU16 ix[HW_FACES*3]; unsigned count,faces,first,n; int skin; } HwMesh;
/* Glass on the wall plane dot(n,p)=d. x along up x n, y up, metres. */
typedef struct { float n[3],d,x0,x1,y0,y1,area; int zone,face,open,sure; } HwGlass;
typedef struct { float light; SwU8 color[4]; } HwTone;
typedef struct {
    float o[3],r[3],u[3],n[3];   /* bottom centre of the glass in metres, unit axes */
    float w,h;
    int winding,tangent,binormal,open,barred,skin;
    float hinge[2],leaf[2],lo[2],hi[2];     /* 0 left, 1 right; leaf 0 = none */
    float top,left,right,slo,shi;           /* sill, right<=left = none */
    float jamb,jlo,jhi;                     /* surround: inner distance from the glass, <0 = none */
    unsigned seed;                          /* flower box: 0 none */
    HwTone tone[4];                         /* leaves, sill, surround */
} HwWindow;
typedef struct {
    unsigned glass,slanted,ragged,size,crowded,part,arch,group,twin,barred,noleaf,nosill,surround,boxes;
} HwWhy;
typedef struct { short p[4]; SwU8 normal[4],tangent[4]; short uv[2]; SwU8 light[4],color[4]; } HwVertex;
typedef char HwCheck[sizeof(HwVertex)==28 && sizeof(HwSource)==40 && HW_VERTS<65536 ? 1 : -1];

static float hwDot(const float *a,const float *b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static void hwCross(const float *a,const float *b,float *o) {
    float x=a[1]*b[2]-a[2]*b[1],y=a[2]*b[0]-a[0]*b[2],z=a[0]*b[1]-a[1]*b[0];
    o[0]=x; o[1]=y; o[2]=z;
}
static int hwNorm(float *a) {
    float l=hwDot(a,a);
    if(!(l>1e-12f && l<1e12f)) return 0;
    l=1/sq(l);
    for(int i=0;i<3;i++) a[i]*=l;
    return 1;
}
static float hwDist(const float *a,const float *b) {
    float d[3]={a[0]-b[0],a[1]-b[1],a[2]-b[2]};
    return sq(hwDot(d,d));
}
/* How the glass maps its picture. The game's shader uses B = sign(w) * N x T.
   Learn how T and B relate to the texture axes and repeat that on new faces. */
static int hwBasis(const HwMesh *m,unsigned f,float scale,const float *up,float *n,int *winding,int *tangent,int *binormal) {
    const SwU16 *ix=m->ix+3*f;
    const HwSource *v[3]={m->v+ix[0],m->v+ix[1],m->v+ix[2]};
    float a[3],b[3],g[3],tu[3],tv[3],t[3]={0};
    float u1=v[1]->uv[0]-v[0]->uv[0],v1=v[1]->uv[1]-v[0]->uv[1],u2=v[2]->uv[0]-v[0]->uv[0],v2=v[2]->uv[1]-v[0]->uv[1];
    float det=(u1*v2-u2*v1)*256;
    n[0]=n[1]=n[2]=0;
    if(!(ab(det)>1e-6f)) return 0;
    for(int k=0;k<3;k++) {
        a[k]=(v[1]->p[k]-v[0]->p[k])*scale; b[k]=(v[2]->p[k]-v[0]->p[k])*scale;
        tu[k]=(a[k]*v2-b[k]*v1)*16/det; tv[k]=(b[k]*u1-a[k]*u2)*16/det;
        for(int j=0;j<3;j++) { n[k]+=v[j]->normal[k]-127.f; t[k]+=v[j]->tangent[k]-127.f; }
    }
    hwCross(a,b,g);
    if(!hwNorm(g) || !hwNorm(n) || !hwNorm(t)) return 0;
    float side=hwDot(g,n);
    if(ab(side)<.8f) return 0;
    *winding=side>0?1:-1;
    for(int k=0;k<3;k++) n[k]=g[k]**winding;
    float lu=sq(hwDot(tu,tu)),lv=sq(hwDot(tv,tv));
    /* An upright picture on a vertical wall. */
    if(ab(hwDot(n,up))>.03f || hwDot(tv,up)<.995f*lv || ab(hwDot(tu,up))>.05f*lu) return 0;
    *tangent=hwDot(t,tu)>0?1:-1;
    hwCross(n,t,g);
    *binormal=hwDot(g,tv)*v[0]->p[3]>0?1:-1;
    /* On the seam of two mirrored halves the vertices disagree: glass, but no teacher. */
    return v[0]->p[3]==v[1]->p[3] && v[0]->p[3]==v[2]->p[3] ? 1 : 2;
}
static void hwAxes(const float *n,const float *up,float *r) { hwCross(up,n,r); hwNorm(r); }
static int hwZoneOf(const HwMesh *m,unsigned f) {
    float q[3][2];
    const SwU16 *t=m->ix+3*f;
    for(int k=0;k<2;k++) {
        float c=0;
        for(int j=0;j<3;j++) c+=q[j][k]=m->v[t[j]].uv[k]*16;
        int s=swFloor(c*(1.f/3));
        for(int j=0;j<3;j++) q[j][k]-=s;
    }
    for(int z=0;z<hwSkin[m->skin].zones;z++) {
        const HwZone *g=hwSkin[m->skin].zone+z;
        int in=1;
        for(int j=0;j<3;j++) in&=q[j][0]>=g->u0 && q[j][0]<=g->u1 && q[j][1]>=g->v0 && q[j][1]<=g->v1;
        if(in) return z;
    }
    return -1;
}
/* Merge touching glass triangles on one plane into rectangles. Returns the
   number of rectangles kept in g, all of them block shutters of neighbours. */
static unsigned hwCollect(const HwMesh *m,float scale,const float *up,HwGlass *g,HwWhy *why) {
    unsigned n=0,kept=0;
    for(unsigned f=m->first;f<m->first+m->n;f++) {
        int z=hwZoneOf(m,f),w,t,b;
        if(z<0) continue;
        HwGlass c={{0},0,1e9f,-1e9f,1e9f,-1e9f,0,z,(int)f,hwSkin[m->skin].zone[z].open,0};
        float r[3],q[3][2];
        int basis=hwBasis(m,f,scale,up,c.n,&w,&t,&b);
        if(!basis) { why->slanted++; continue; }
        c.sure=basis==1;
        hwAxes(c.n,up,r);
        for(int j=0;j<3;j++) {
            float p[3];
            for(int k=0;k<3;k++) p[k]=m->v[m->ix[3*f+j]].p[k]*scale;
            q[j][0]=hwDot(p,r); q[j][1]=hwDot(p,up); c.d+=hwDot(p,c.n)*(1.f/3);
            if(q[j][0]<c.x0) c.x0=q[j][0];
            if(q[j][0]>c.x1) c.x1=q[j][0];
            if(q[j][1]<c.y0) c.y0=q[j][1];
            if(q[j][1]>c.y1) c.y1=q[j][1];
        }
        c.area=ab((q[1][0]-q[0][0])*(q[2][1]-q[0][1])-(q[1][1]-q[0][1])*(q[2][0]-q[0][0]))*.5f;
        /* Bars and mouldings also borrow slivers of the glass. */
        if(c.area<.004f || c.x1-c.x0<.06f || c.y1-c.y0<.06f) continue;
        if(n==HW_CELLS) { why->crowded++; return 0; }
        g[n++]=c;
    }
    for(int again=1;again;) {
        again=0;
        for(unsigned i=0;i<n;i++) for(unsigned j=i+1;j<n;j++) {
            HwGlass *a=g+i,*b=g+j;
            if(hwDot(a->n,b->n)<.9995f || ab(a->d-b->d)>.03f || a->open!=b->open ||
               a->x0>b->x1+.02f || b->x0>a->x1+.02f || a->y0>b->y1+.02f || b->y0>a->y1+.02f) continue;
            /* Glass that only meets at a corner is not one window. */
            float x=(a->x1<b->x1?a->x1:b->x1)-(a->x0>b->x0?a->x0:b->x0),y=(a->y1<b->y1?a->y1:b->y1)-(a->y0>b->y0?a->y0:b->y0);
            if(x<.05f && y<.05f) continue;
            if(b->sure>a->sure || (b->sure==a->sure && b->area>a->area)) { a->face=b->face; a->sure=b->sure; }
            if(b->x0<a->x0) a->x0=b->x0;
            if(b->x1>a->x1) a->x1=b->x1;
            if(b->y0<a->y0) a->y0=b->y0;
            if(b->y1>a->y1) a->y1=b->y1;
            a->area+=b->area;
            *b=g[--n]; j--; again=1;
        }
    }
    for(unsigned i=0;i<n;i++) if(g[i].area>=.03f) g[kept++]=g[i];
    /* Lights of one window behind a mullion or transom: equal sides, small gap.
       Paired lights of the game stand up to .40 m apart, windows from .59 m.
       The gap counts as glass, bars are looked for later. */
    for(int again=1;again;) {
        again=0;
        for(unsigned i=0;i<kept;i++) for(unsigned j=i+1;j<kept;j++) {
            HwGlass *a=g+i,*b=g+j;
            if(hwDot(a->n,b->n)<.9995f || ab(a->d-b->d)>.05f) continue;
            float gx=(a->x0>b->x0?a->x0:b->x0)-(a->x1<b->x1?a->x1:b->x1),gy=(a->y0>b->y0?a->y0:b->y0)-(a->y1<b->y1?a->y1:b->y1);
            int over=ab(a->x0-b->x0)<.06f && ab(a->x1-b->x1)<.06f && gy>-.02f && gy<.2f;
            int beside=ab(a->y0-b->y0)<.06f && ab(a->y1-b->y1)<.06f && gx>-.02f && gx<.42f;
            if(!over && !beside) continue;
            float gap=over?gy*(a->x1-a->x0):gx*(a->y1-a->y0);
            if(b->sure>a->sure || (b->sure==a->sure && b->area>a->area)) { a->face=b->face; a->sure=b->sure; a->d=b->d; }
            if(b->x0<a->x0) a->x0=b->x0;
            if(b->x1>a->x1) a->x1=b->x1;
            if(b->y0<a->y0) a->y0=b->y0;
            if(b->y1>a->y1) a->y1=b->y1;
            a->area+=b->area+(gap>0?gap:0); a->open&=b->open;
            *b=g[--kept]; j--; again=1;
        }
    }
    why->glass+=kept;
    return kept;
}
static unsigned hwWindows(const HwMesh *m,float scale,const float *up,const HwGlass *g,unsigned n,HwWindow *out,HwWhy *why) {
    unsigned count=0;
    for(unsigned i=0;i<n;i++) {
        const HwGlass *a=g+i;
        HwWindow w={0};
        w.w=a->x1-a->x0; w.h=a->y1-a->y0;
        float fill=a->area/(w.w*w.h);
        if(!(fill>.94f && fill<1.06f && a->sure)) { why->ragged++; continue; }
        /* Glass left directly above or below: only a part of a window. */
        int part=0;
        for(unsigned j=0;j<n;j++) if(j!=i && hwDot(a->n,g[j].n)>.99f && ab(a->d-g[j].d)<.15f &&
            g[j].x0<a->x1-.05f && g[j].x1>a->x0+.05f && g[j].y0<a->y1+.2f && g[j].y1>a->y0-.2f) part=1;
        if(part) { why->ragged++; continue; }
        if(!(w.w>=.3f && w.w<=2.4f && w.h>=.35f && w.h<=4)) { why->size++; continue; }
        if(!hwBasis(m,(unsigned)a->face,scale,up,w.n,&w.winding,&w.tangent,&w.binormal)) continue;
        hwAxes(w.n,up,w.r);
        memcpy(w.u,up,sizeof w.u);
        hwCross(w.r,w.u,w.n);           /* exactly square axes */
        for(int k=0;k<3;k++) w.o[k]=w.r[k]*(a->x0+a->x1)*.5f+w.u[k]*a->y0+w.n[k]*a->d;
        w.open=a->open; w.jamb=-1; w.skin=m->skin;
        if(count==HW_WINDOWS) { why->crowded++; break; }
        out[count++]=w;
    }
    return count;
}
/* Triangles around one window in its own axes: x right, y up, h out. */
typedef struct { float p[3][3],area; unsigned face; int bar; } HwTri;
typedef struct { HwTri t[HW_NEAR]; unsigned n; } HwNear;
static int hwGather(const HwMesh *in,float scale,const HwWindow *w,HwNear *s) {
    s->n=0;
    for(unsigned f=0;f<in->faces;f++) {
        HwTri t;
        float lo[3]={1e9f,1e9f,1e9f},hi[3]={-1e9f,-1e9f,-1e9f};
        for(int j=0;j<3;j++) {
            const HwSource *v=in->v+in->ix[3*f+j];
            float d[3];
            for(int k=0;k<3;k++) d[k]=v->p[k]*scale-w->o[k];
            t.p[j][0]=hwDot(d,w->r); t.p[j][1]=hwDot(d,w->u); t.p[j][2]=hwDot(d,w->n);
            for(int k=0;k<3;k++) { if(t.p[j][k]<lo[k]) lo[k]=t.p[j][k]; if(t.p[j][k]>hi[k]) hi[k]=t.p[j][k]; }
        }
        if(hi[0]<-w->w-.3f || lo[0]>w->w+.3f || hi[1]<-.4f || lo[1]>w->h+.4f ||
           hi[2]<-.04f || lo[2]>HW_FRONT) continue;
        t.area=(t.p[1][0]-t.p[0][0])*(t.p[2][1]-t.p[0][1])-(t.p[1][1]-t.p[0][1])*(t.p[2][0]-t.p[0][0]);
        if(ab(t.area)<1e-6f) continue;
        t.face=f; t.bar=0;
        if(s->n==HW_NEAR) return 0;
        s->t[s->n++]=t;
    }
    return 1;
}
/* Outermost surface in front of the glass at (x,y). Returns its place in s or -1. */
static int hwTop(const HwNear *s,float x,float y,float *h) {
    int best=-1;
    for(unsigned i=0;i<s->n;i++) {
        const HwTri *t=s->t+i;
        float k=1/t->area;
        float b=((x-t->p[0][0])*(t->p[2][1]-t->p[0][1])-(y-t->p[0][1])*(t->p[2][0]-t->p[0][0]))*k;
        float c=((t->p[1][0]-t->p[0][0])*(y-t->p[0][1])-(t->p[1][1]-t->p[0][1])*(x-t->p[0][0]))*k;
        if(b<-1e-4f || c<-1e-4f || b+c>1.0001f) continue;
        float z=t->p[0][2]+b*(t->p[1][2]-t->p[0][2])+c*(t->p[2][2]-t->p[0][2]);
        if(z>=-.04f && z<=HW_FRONT && (best<0 || z>*h)) { *h=z; best=(int)i; }
    }
    return best;
}
/* The same as a face of the house, -1 also where a grille is on top. */
static int hwSurface(const HwNear *s,float x,float y,float *h) {
    int i=hwTop(s,x,y,h);
    return i<0 || s->t[i].bar ? -1 : (int)s->t[i].face;
}
static void hwTone(const HwMesh *in,int face,HwTone *t) {
    const SwU16 *ix=in->ix+3*face;
    t->light=0;
    for(int j=0;j<3;j++) t->light+=in->v[ix[j]].light*(1.f/3);
    for(int k=0;k<4;k++) t->color[k]=(SwU8)((in->v[ix[0]].color[k]+in->v[ix[1]].color[k]+in->v[ix[2]].color[k]+1)/3);
}
static int hwGrow(float *lo,float *hi,float h,float flat) {
    float a=h<*lo?h:*lo,b=h>*hi?h:*hi;
    if(b-a>flat || b>HW_DEEP) return 0;
    *lo=a; *hi=b;
    return 1;
}
#define HW_STEP .03f
/* Widest supported strip beside the glass, starting at most 12 cm from it. */
static void hwLeaf(const HwMesh *in,const HwNear *s,HwWindow *w,int side,float room) {
    float sign=side?1.f:-1.f,start=0,lo=1e9f,hi=-1e9f,end=0,width=0;
    float limit=w->w*.5f,least=.18f*w->w;
    int face=-1;
    if(least<.14f) least=.14f;
    for(int c=0;;c++) {
        float out=.008f+c*HW_STEP,a=lo,b=hi;
        int ok=out<=room,first=-1;
        for(int j=0;j<12 && ok;j++) {
            float h=0;
            int f=hwSurface(s,sign*(w->w*.5f+out),.02f+j*(w->h-.04f)/11,&h);
            if(j==5) first=f;
            ok=f>=0 && hwGrow(&a,&b,h,HW_FRAME);
        }
        if(ok) {
            if(lo>hi) { start=out; face=first; }
            lo=a; hi=b; end=out;
            width=end-start;
            if(width>=limit) break;
            continue;
        }
        if(width>=least || out>room || out>.12f) break;
        /* An edge between the recess and the frame: try again behind it. */
        if(lo<=hi) c--;
        lo=1e9f; hi=-1e9f; width=0;
    }
    if(width<least || face<0) return;
    if(width>limit) width=limit;
    float x0=w->w*.5f+start,x1=x0+width;
    /* The samples may miss a narrow moulding. Its corners and a finer grid do not. */
    for(unsigned i=0;i<s->n;i++) for(int j=0;j<3;j++) {
        const float *p=s->t[i].p[j];
        if(sign*p[0]>x0 && sign*p[0]<x1 && p[1]>0 && p[1]<w->h && !hwGrow(&lo,&hi,p[2],HW_FRAME) && p[2]>hi) return;
    }
    for(int i=0;i<=12;i++) for(int j=0;j<=24;j++) {
        float h=0;
        if(hwSurface(s,sign*(x0+(x1-x0)*i/12),.01f+(w->h-.02f)*j/24,&h)<0 || !hwGrow(&lo,&hi,h,HW_FRAME)) return;
    }
    w->hinge[side]=sign*x0;
    w->leaf[side]=width;
    w->lo[side]=lo; w->hi[side]=hi;
    hwTone(in,face,w->tone+side);
}
/* Even rectangle of supporting surface. */
/* bare: refuse parts of a frame, which the game draws with the window atlas. */
static int hwEven(const HwMesh *in,const HwNear *s,float x0,float x1,float y0,float y1,float flat,int bare,float *lo,float *hi,HwTone *t) {
    int nx=2+(int)((x1-x0)/.1f),ny=2+(int)((y1-y0)/.1f);
    for(int c=0;c<=nx;c++) for(int j=0;j<=ny;j++) {
        float h=0;
        int f=hwSurface(s,x0+(x1-x0)*c/nx,y0+(y1-y0)*j/ny,&h);
        if(f<0 || (bare && (unsigned)f-in->first<in->n) || !hwGrow(lo,hi,h,flat)) return 0;
        if(c==nx/2 && j==ny/2) hwTone(in,f,t);
    }
    return 1;
}
/* A grille, balustrade or anything else standing in front of the glass. Mark
   it and whatever touches it, so that nothing is hung over its outer parts. */
static int hwBarred(HwNear *s,const HwWindow *w) {
    int any=0,hit[13][13],row[13]={0},col[13]={0},rows=0,cols=0;
    for(int j=0;j<=12;j++) for(int c=0;c<=12;c++) {
        float h=0;
        hit[j][c]=hwTop(s,w->w*(.92f*c/12-.46f),w->h*(.03f+.94f*j/12),&h);
        if(h<=.06f) hit[j][c]=-1;
        row[j]+=hit[j][c]>=0; col[c]+=hit[j][c]>=0;
    }
    /* A few rows or columns covered from end to end are transoms and mullions. */
    for(int i=0;i<=12;i++) { rows+=row[i]>=12; cols+=col[i]>=12; }
    for(int j=0;j<=12;j++) for(int c=0;c<=12;c++)
        if(hit[j][c]>=0 && !(row[j]>=12 && rows<=3) && !(col[c]>=12 && cols<=3)) any=s->t[hit[j][c]].bar=1;
    if(any) for(int ring=1;ring<=3;ring++) for(unsigned i=0;i<s->n;i++) if(s->t[i].bar==ring)
        for(unsigned j=0;j<s->n;j++) if(!s->t[j].bar) for(int k=0;k<9;k++) {
            const float *p=s->t[i].p[k/3],*q=s->t[j].p[k%3];
            if(ab(p[0]-q[0])<.002f && ab(p[1]-q[1])<.002f && ab(p[2]-q[2])<.002f) { s->t[j].bar=ring+1; break; }
        }
    return any;
}
/* Free width towards the nearest glass on the same wall, shared equally. */
static float hwRoom(const HwWindow *w,const HwGlass *g,unsigned n,int side) {
    float room=w->w*.5f+.2f,x=hwDot(w->o,w->r),y=hwDot(w->o,w->u),d=hwDot(w->o,w->n);
    for(unsigned i=0;i<n;i++) {
        if(hwDot(g[i].n,w->n)<.99f || ab(g[i].d-d)>.6f || g[i].y1<y-.2f || g[i].y0>y+w->h+.15f) continue;
        float gap=side?g[i].x0-x-w->w*.5f:x-w->w*.5f-g[i].x1;
        if(gap<-.01f) continue;
        gap=gap*.5f-.01f;
        if(gap<room) room=gap;
    }
    return room;
}
static unsigned hwMix(unsigned h) { h^=h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^h>>16; }
/* The picture may go on in the glass plane above or below. Straight sides: more
   lights of this window, take them in. Narrowing upwards: an arch, shutters end
   where it springs. Returns 1 for an arch, 2 for a larger window, or their sum;
   -1 when neither fits. */
static int hwGrown(const HwMesh *in,float scale,HwWindow *w,HwNear *s) {
    int arch=0,more=0,most=0;
    /* An arch already inside the rectangle: glass in the middle of the top, none
       in its corners. Go down to where both corners are glass. */
    for(int j=0;j<=(int)(w->h*25);j++) {
        float y=w->h-.03f-.02f*j,h[3]={1,1,1};
        for(int x=0;x<3;x++) if(hwTop(s,w->w*(.46f*(x-1)+(x==1?.06f:0)),y,h+x)<0) h[x]=1;
        int corners=(ab(h[0])<.015f)+(ab(h[2])<.015f);
        if(!j && (corners || ab(h[1])>.015f)) break;
        if(corners==2) { w->h=y; arch=1; break; }
    }
    const float spring=w->h;
    for(int side=0;side<2;side++) for(int turn=0;;turn++) {
        int end=0,wide=0;
        if(!turn) most=0;
        for(int j=1;j<=18 && j-end<=8;j++) {        /* 2 cm steps over bars of up to 14 cm */
            int c=0;
            for(int x=-2;x<=2;x++) {
                float h=1;
                int i=hwTop(s,w->w*(x?x*.23f:.06f),side?-.02f*j:w->h+.02f*j,&h);
                c+=i>=0 && s->t[i].face-in->first<in->n && ab(h)<.015f;
            }
            if(c>most) most=c;
            if(c) { end=j; wide=c>=3 && (side || c==most); }
        }
        if(end<6 && !more) break;                   /* a painted rim, not glass */
        if(!end) break;
        if(!wide) {
            if(side) return -1;
            arch=1; more=0; w->h=spring;            /* back to where the arch springs */
            if(turn && !hwGather(in,scale,w,s)) return -1;
            break;
        }
        if(turn==8 || w->h+.02f*end>4) return -1;
        w->h+=.02f*end;
        if(side) for(int k=0;k<3;k++) w->o[k]-=.02f*end*w->u[k];
        more=2;
        if(!hwGather(in,scale,w,s)) return -1;
    }
    return arch+more;
}
/* done, nd: windows of this house fitted before. place: world position of the glass, decides about flowers for good.
   Returns whether anything can be built. */
static int hwFit(const HwMesh *in,float scale,HwWindow *w,const HwGlass *g,unsigned n,const HwWindow *done,unsigned nd,const float *place,HwWhy *why) {
    static HwNear s;
    if(!hwGather(in,scale,w,&s)) { why->crowded++; return 0; }
    /* A loose casement has no wall around it, and it may move. */
    float wall;
    if(hwTop(&s,-w->w*.5f-.27f,w->h*.5f,&wall)<0 && hwTop(&s,w->w*.5f+.27f,w->h*.5f,&wall)<0) return 0;
    int grown=hwGrown(in,scale,w,&s);
    if(grown<0) { why->part++; return 0; }
    why->arch+=grown&1; why->group+=grown>>1;
    /* Each light of a group grows to the same window: keep the first. */
    for(unsigned i=0;i<nd;i++) {
        const HwWindow *v=done+i;
        float d[3]={w->o[0]-v->o[0],w->o[1]-v->o[1],w->o[2]-v->o[2]},y=hwDot(d,v->u);
        if(hwDot(v->n,w->n)>.99f && ab(hwDot(d,v->n))<.3f && ab(hwDot(d,v->r))<(w->w+v->w)*.5f-.05f && y<v->h-.05f && y+w->h>.05f) { why->twin++; return 0; }
    }
    float room[2]={hwRoom(w,g,n,0),hwRoom(w,g,n,1)},least=room[0]<room[1]?room[0]:room[1];
    w->barred=hwBarred(&s,w);
    why->barred+=w->barred;
    /* Bare wall around the glass: it has no modelled frame, so build one. */
    for(int c=0;c<4 && !w->barred && least>HW_JAMB+.16f;c++) {
        float a=w->w*.5f+.04f*c+.01f,b=a+HW_JAMB-.02f,lo=1e9f,hi=-1e9f;
        if(!hwEven(in,&s,-b,-a,.01f,w->h,.012f,1,&lo,&hi,w->tone+3) || !hwEven(in,&s,a,b,.01f,w->h,.012f,1,&lo,&hi,w->tone+3) ||
           !hwEven(in,&s,-b,b,w->h+.04f*c+.01f,w->h+.04f*c+.15f,.012f,1,&lo,&hi,w->tone+3)) continue;
        w->jamb=.04f*c; w->jlo=lo; w->jhi=hi;
        why->surround++;
        break;
    }
    if(w->open && w->h>=.6f) {
        for(int k=0;k<2;k++) hwLeaf(in,&s,w,k,room[k]);
        /* A single shutter looks like a mistake. Keep the pair equal. */
        w->leaf[0]=w->leaf[1]=w->leaf[0]<w->leaf[1]?w->leaf[0]:w->leaf[1];
        if(w->leaf[0]<=0) why->noleaf++;
        else if(w->jamb>=0) for(int k=0;k<2;k++) if(w->hi[k]<w->jhi+HW_JAMB_H) w->hi[k]=w->jhi+HW_JAMB_H;
    }
    w->left=w->right=0;
    for(int c=0;c<4 && !w->barred && w->right<=w->left;c++) for(int e=2;e>=0;e--) {
        float ext=e==2?HW_JAMB+.04f:e*.06f,x=w->w*.5f+ext-.008f,y=-.04f*c-.006f;
        if((e && least<ext) || (e==2 && w->jamb<0)) continue;
        w->slo=1e9f; w->shi=-1e9f;
        if(!hwEven(in,&s,-x,x,y-HW_SILL_H+.012f,y,HW_FLAT,0,&w->slo,&w->shi,w->tone+2)) continue;
        w->top=-.04f*c; w->left=-w->w*.5f-ext; w->right=w->w*.5f+ext;
        break;
    }
    if(w->right<=w->left) why->nosill++;
    else if(w->w>.5f) {
        /* Whole metres: the coarse copy of a house gets the same answer. */
        unsigned h=2166136261u;
        for(int k=0;k<3;k++) h=hwMix(h^(unsigned)swFloor(place[k]+.37f)*16777619u);
        if(!(h>>7&3)) { w->seed=h|1; why->boxes++; }
    }
    return w->leaf[0]>0 || w->right>w->left || w->jamb>=0;
}

/* Writer. Positions are SHORT4 with a common integer w, as in game meshes. */
typedef struct { HwVertex *v; unsigned quads,limit; float scale,step; int w; } HwOut;
static int hwRange(const HwWindow *w,unsigned n,float scale,HwOut *o) {
    float reach=0;
    for(unsigned i=0;i<n;i++) for(int k=0;k<3;k++) {
        float a=(ab(w[i].o[k])+w[i].w+w[i].h+1)/scale;
        if(a>reach) reach=a;
    }
    o->w=(int)(reach/(32767*HW_UNIT))+1;
    o->step=o->w*HW_UNIT; o->scale=scale;
    return o->w<=32767 && o->step*scale<=.003f;   /* 3 mm grid at worst */
}
static short hwRound(float x) { return (short)(x<0?x-.5f:x+.5f); }
/* Box face at c with edges a (texture u) and b (texture v) in window axes.
   Lengths collapse to the anchor: x and y by k, h by k. */
typedef struct { const HwWindow *w; const HwTone *tone; float x,y,h,kx,ky,kh; } HwPart;
static void hwQuad(HwOut *o,const HwPart *m,const float *c,const float *a,const float *b,const float *n,
                   float u0,float v0,float u1,float v1) {
    const HwWindow *w=m->w;
    if(o->quads>=o->limit) return;
    float nn[3],t[3],bb[3],g[3],e[3],anchor[3]={m->x,m->y,m->h},gain[3]={m->kx,m->ky,m->kh};
    HwVertex q={0};
    for(int k=0;k<3;k++) {
        nn[k]=n[0]*w->r[k]+n[1]*w->u[k]+n[2]*w->n[k];
        t[k]=(a[0]*w->r[k]+a[1]*w->u[k]+a[2]*w->n[k])*(u1>u0?w->tangent:-w->tangent);
        bb[k]=(b[0]*w->r[k]+b[1]*w->u[k]+b[2]*w->n[k])*(v1>v0?w->binormal:-w->binormal);
    }
    hwNorm(t);
    hwCross(nn,t,g);
    q.p[3]=(short)(hwDot(g,bb)>0?o->w:-o->w);
    for(int k=0;k<3;k++) {
        q.normal[k]=(SwU8)(nn[k]*127+127.5f); q.tangent[k]=(SwU8)(t[k]*127+127.5f);
    }
    q.normal[3]=q.tangent[3]=127;
    memset(q.light,(int)(m->tone->light*255+.5f),4);
    memcpy(q.color,m->tone->color,4);
    hwCross(a,b,e);
    /* The window axes are right-handed, see hwWindows. */
    int forward=(hwDot(e,n)>0)==(w->winding>0);
    static const SwU8 S[4]={0,1,1,0},T[4]={0,0,1,1};
    HwVertex *out=o->v+4*o->quads++;
    for(int i=0;i<4;i++) {
        int j=forward?i:3-i;
        float l[3];
        for(int k=0;k<3;k++) l[k]=anchor[k]+(c[k]+S[j]*a[k]+T[j]*b[k]-anchor[k])*gain[k];
        for(int k=0;k<3;k++)
            q.p[k]=hwRound((w->o[k]+l[0]*w->r[k]+l[1]*w->u[k]+l[2]*w->n[k])/(o->scale*o->step));
        q.uv[0]=hwRound((S[j]?u1:u0)*(32767.f/16)); q.uv[1]=hwRound((T[j]?v1:v0)*(32767.f/16));
        out[i]=q;
    }
}
/* sides: 1 -x, 2 +x, 4 bottom, 8 top. Front is always drawn, the back never.
   uv: atlas rectangle of the front, u0 at x0 and v0 at the top. */
static void hwBox(HwOut *o,const HwPart *m,float x0,float x1,float y0,float y1,float h0,float h1,
                  const float *uv,int sides) {
    float dx=x1-x0,dy=y1-y0,dh=h1-h0;
    float du=(uv[2]-uv[0])*(dh/dx),dv=(uv[3]-uv[1])*(dh/dy);
    if(ab(du)>ab(uv[2]-uv[0])) du=uv[2]-uv[0];
    if(ab(dv)>ab(uv[3]-uv[1])) dv=uv[3]-uv[1];
#define V3(a,b,c) (const float[3]){a,b,c}
    hwQuad(o,m,V3(x0,y1,h1),V3(dx,0,0),V3(0,-dy,0),V3(0,0,1),uv[0],uv[1],uv[2],uv[3]);
    if(sides&1) hwQuad(o,m,V3(x0,y1,h0),V3(0,0,dh),V3(0,-dy,0),V3(-1,0,0),uv[0],uv[1],uv[0]+du,uv[3]);
    if(sides&2) hwQuad(o,m,V3(x1,y1,h1),V3(0,0,-dh),V3(0,-dy,0),V3(1,0,0),uv[2]-du,uv[1],uv[2],uv[3]);
    if(sides&4) hwQuad(o,m,V3(x0,y0,h1),V3(dx,0,0),V3(0,0,-dh),V3(0,-1,0),uv[0],uv[3]-dv,uv[2],uv[3]);
    if(sides&8) hwQuad(o,m,V3(x0,y1,h0),V3(dx,0,0),V3(0,0,dh),V3(0,1,0),uv[0],uv[1],uv[2],uv[1]+dv);
#undef V3
}
/* Slats stand out by tilt metres. At 0 they form the flat field below them. */
static void hwSlats(HwOut *o,const HwPart *m,float x0,float x1,float y0,float y1,float h,const float *uv,float tilt) {
    int n=(int)((y1-y0)/.05f+.5f);
    if(n<3) n=3;
    if(n>16) n=16;
    if(o->quads+2*n>o->limit) tilt=0;
#define V3(a,b,c) (const float[3]){a,b,c}
    if(!(tilt>0)) { hwQuad(o,m,V3(x0,y1,h),V3(x1-x0,0,0),V3(0,y0-y1,0),V3(0,0,1),uv[0],uv[1],uv[2],uv[3]); return; }
    float dy=(y1-y0)/n,dv=(uv[3]-uv[1])/n,l=1/sq(dy*dy+4*tilt*tilt);
    for(int i=0;i<n;i++) {
        float y=y1-i*dy,v=uv[1]+i*dv;
        hwQuad(o,m,V3(x0,y,h-tilt),V3(x1-x0,0,0),V3(0,-dy,2*tilt),V3(0,2*tilt*l,dy*l),uv[0],v,uv[2],v+dv);
        hwQuad(o,m,V3(x0,y-dy,h+tilt),V3(x1-x0,0,0),V3(0,0,-2*tilt),V3(0,-1,0),uv[0],v+dv*.8f,uv[2],v+dv);
    }
#undef V3
}
#define HW_QUADS 82              /* most per window without slats: 50 leaves, 5 sill, 13 surround, 14 box */
#define HW_SLATS 124             /* more for a window with slats */
#define HW_PLANTS 120            /* and for plants, in a draw of their own */
/* k: 0 nothing, 1 full size, near: the same for slats. Leaves unfold from the
   hinge, the rest grows out of the wall, so there is no jump at either end. */
static void hwEmit(HwOut *o,const HwWindow *w,float k,float near_) {
    const HwSkin *skin=hwSkin+w->skin;
    const float *stone=skin->stone,*post=skin->post;
    if(!(k>0)) return;
    if(w->leaf[0]>0) for(int side=0;side<2;side++) {
        HwPart m={w,w->tone+side,w->hinge[side],0,w->lo[side],k,1,k};
        const float *A=skin->a,*B=skin->b;
        const int rows=skin->rows;
        float x[4],y[8],back=w->hi[side]-.004f,front=w->hi[side]+HW_LEAF,field=front-.014f;
        for(int i=0;i<4;i++) x[i]=w->hinge[side]+(side?1.f:-1.f)*w->leaf[side]*(A[i]-A[0])/(A[3]-A[0]);
        for(int i=0;i<=rows;i++) y[i]=.015f+(w->h-.025f)*(B[i]-B[0])/(B[rows]-B[0]);
        for(int i=0;i<3;i++) {
            int l=side?i:i+1,r=side?i+1:i;     /* ascending x on both sides */
            for(int j=0;j<rows;j++) {
                int stile=i!=1;
                if(stile && j) continue;
                float uv[4]={HW_U(A[l]),HW_V(B[stile?rows:j+1]),HW_U(A[r]),HW_V(B[stile?0:j])};
                if(!stile && j&1) hwSlats(o,&m,x[l],x[r],y[j],y[j+1],field,uv,skin->louvre?.012f*near_:0);
                else hwBox(o,&m,x[l],x[r],y[stile?0:j],y[stile?rows:j+1],back,front,uv,stile?15:12);
            }
        }
    }
    float base=w->right>w->left?w->top:0;
    if(w->jamb>=0) {
        HwPart m={w,w->tone+3,0,0,w->jlo,1,1,k};
        float a=w->w*.5f+w->jamb,h=w->h+w->jamb,back=w->jlo-.005f;
        hwBox(o,&m,-a-HW_JAMB,-a,base,h,back,w->jhi+HW_JAMB_H,post,3);
        hwBox(o,&m,a,a+HW_JAMB,base,h,back,w->jhi+HW_JAMB_H,post,3);
        hwBox(o,&m,-a-HW_JAMB-.03f,a+HW_JAMB+.03f,h,h+.14f,back,w->jhi+HW_JAMB_H+.02f,stone,15);
    }
    if(w->right>w->left) {
        HwPart m={w,w->tone+2,0,w->top,w->slo,1,k,k};
        hwBox(o,&m,w->left,w->right,w->top-HW_SILL_H,w->top,w->slo-.005f,w->shi+HW_SILL,stone,15);
    }
    if(w->seed) {
        /* Planks from the shutter's stile, two boards high, open at the top. */
        const float *board=skin->board;
        HwPart m={w,w->tone+2,0,w->top,w->shi,1,k,k};
        float a=w->w*.4f<.55f?w->w*.4f:.55f,y=w->top+.002f;
        hwBox(o,&m,-a,a,y,y+.065f,w->shi,w->shi+HW_BOX-.006f,board,3);
        hwBox(o,&m,-a-.008f,a+.008f,y+.069f,y+.14f,w->shi,w->shi+HW_BOX,board,15);
    }
}
static float hwRand(unsigned *s) { *s=hwMix(*s+0x9e3779b9u); return (*s>>8)*(1.f/16777216); }
/* Leaves and blossoms of plain cloth, coloured by vertices. Two-sided. */
static void hwPlant(HwOut *o,const HwWindow *w,float k) {
    if(!(k>0) || !w->seed) return;
    static const unsigned bloom[3]={0xffd83018u,0xffe06a80u,0xfff0d8b0u};
    unsigned s=w->seed;
    HwTone tone=w->tone[2];
    float a=w->w*.4f<.55f?w->w*.4f:.55f,top=w->top+.13f;
    unsigned petal=bloom[s>>11&1?0:s>>12&1?1:2];
    HwPart m={w,&tone,0,w->top,w->shi,1,k,k};
    for(int i=0;i<60;i++) {
        /* 40 leaves, then 10 blossoms of two crossed petals. */
        static float x,y,h;
        int flower=i>=40,second=flower && i&1;
        if(!second) {
            x=(a-.05f)*(2*hwRand(&s)-1); h=w->shi+.02f+(HW_BOX-.02f)*hwRand(&s);
            y=top+(flower?.07f+.1f*hwRand(&s):.09f*hwRand(&s)-.03f);
        }
        float c=1-2*hwRand(&s),out=hwRand(&s),len=flower?.06f:.10f+.05f*hwRand(&s),wide=flower?.032f:.045f+.02f*hwRand(&s);
        /* Leaves rise and bend towards the street, petals face it. */
        float t[3]={c,flower?(second?-c:1-ab(c)):1.1f-ab(c)*.7f-.9f*out*out,flower?.1f:.9f*out},b[3],n[3];
        float face[3]={-.3f*c,flower?.35f:-.5f,1};
        hwNorm(t); hwCross(face,t,b);
        if(!hwNorm(b)) continue;
        hwCross(t,b,n);
        if(n[2]<0) for(int j=0;j<3;j++) n[j]=-n[j];
        unsigned col=petal;
        if(!flower) {
            float q=.5f+.5f*hwRand(&s);
            col=0xff000000u|(unsigned)(0x86*q)<<16|(unsigned)(0xa8*q)<<8|(unsigned)(0x48*q);
        }
        memcpy(tone.color,&col,4);
        /* A rhombus from its lower point: long diagonal t, short one b. */
        float p[3],u[3],v[3],back[3]={-n[0],-n[1],-n[2]},low=0;
        for(int j=0;j<3;j++) {
            u[j]=(t[j]*len+b[j]*wide)*.5f; v[j]=(t[j]*len-b[j]*wide)*.5f;
            p[j]=(j==0?x:j==1?y:h)-(flower?t[j]*len*.5f:0);
        }
        if(u[2]<low) low=u[2];
        if(v[2]<low) low=v[2];
        if(u[2]+v[2]<low) low=u[2]+v[2];
        if(p[2]+low<w->shi+.004f) p[2]=w->shi+.004f-low;    /* never into the wall */
        float r=.05f+.2f*hwRand(&s);
        hwQuad(o,&m,p,u,v,n,r,r,r+.06f,r+.06f);
        hwQuad(o,&m,p,u,v,back,r,r,r+.06f,r+.06f);
    }
}
#endif
