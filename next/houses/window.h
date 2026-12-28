/* Shutters and sills for windows of the R_Windows_01A atlas (469065ea).
   Portable CPU part: no D3D, heap or global state. Needs stone_mesh.h, ab(), sq().
   A window is accepted only when same-affine triangles cover the whole glass
   rectangle in UV. Everything built must rest on triangles of the same draw,
   because other draws (doors, walls, grilles) are not visible from here. */
#ifndef HOUSE_WINDOW_H
#define HOUSE_WINDOW_H
#define HW_KEY 0x469065eau
#define HW_WINDOWS 16
#define HW_PIECES 48
#define HW_NEAR 256
#define HW_QUADS 47              /* 21 per leaf, 5 per sill */
#define HW_UNIT 3.81481368e-6f   /* c4.x of the game's vertex shader */
#define HW_LEAF .045f            /* projection from the supporting surface, metres */
#define HW_SILL .09f
#define HW_SILL_H .08f
#define HW_FLAT .05f             /* allowed unevenness under one detail */
#define HW_DEEP .35f             /* deepest accepted window recess */

/* Glass rectangle in atlas pixels of a 2576x1288 view. mate: which u edge is
   the middle of the window, 0 none, 1 right, -1 left. open: may get shutters. */
typedef struct { float u0,v0,u1,v1; int mate,open; } HwZone;
#define HW_U(x) ((x)*(1.f/2576))
#define HW_V(y) ((y)*(1.f/1288))
#define HW_ZONE(a,b,c,d,m,o) {HW_U(a),HW_V(b),HW_U(c),HW_V(d),m,o}
static const HwZone hwZone[]={
    HW_ZONE( 322,335, 526, 965, 1,1),   /* barred half */
    HW_ZONE( 526,335, 728, 965,-1,0),   /* closed louvre half */
    HW_ZONE( 920,405,1120,1110, 1,1),   /* leaded glass, left half */
    HW_ZONE(1120,405,1320,1110,-1,1),   /* leaded glass, right half */
    HW_ZONE(1655, 85,1895, 318, 0,1),   /* square lattice */
    HW_ZONE(1585,490,1965,1050, 0,1),   /* bottle glass */
    HW_ZONE(2118,775,2395,1215, 0,0),   /* already has closed shutters */
    HW_ZONE( 980, 33,1118, 210, 1,1)    /* small barred half */
};
enum { HW_ZONES=sizeof(hwZone)/sizeof(*hwZone) };

typedef struct {
    float o[3],tu[3],tv[3];      /* metres: p = o + u*tu + v*tv */
    float n[3];
    float corner[4][3];          /* u0v0 u1v0 u1v1 u0v1 */
    int zone,winding,tangent,binormal,used;
} HwPiece;
typedef struct { float light; SwU8 color[4]; } HwTone;
typedef struct {
    float o[3],r[3],u[3],n[3];   /* bottom centre of the glass in metres, unit axes */
    float w,h;
    int winding,tangent,binormal,open;
    float hinge[2],leaf[2],lo[2],hi[2];     /* 0 left, 1 right; leaf 0 = none */
    float top,left,right,slo,shi;           /* sill, right<=left = none */
    HwTone tone[3];
} HwWindow;
typedef struct {
    unsigned seen,partial,overlap,shape,lonely,size,crowded,noleaf,nosill;
} HwWhy;
typedef struct { short p[4]; SwU8 normal[4],tangent[4]; short uv[2]; SwU8 light[4],color[4]; } HwVertex;
typedef char HwCheck[sizeof(HwVertex)==28 ? 1 : -1];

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
/* Texture coordinates of a face moved to the unit tile of its centre. */
static void hwUV(const SwInput *in,unsigned f,float q[3][2]) {
    const SwU16 *t=in->ix+3*f;
    for(int k=0;k<2;k++) {
        float c=0;
        for(int j=0;j<3;j++) c+=q[j][k]=in->v[t[j]].uv[k]*16;
        int s=swFloor(c*(1.f/3));
        for(int j=0;j<3;j++) q[j][k]-=s;
    }
}
/* Area of a triangle inside a UV rectangle. */
static float hwClip(float q[3][2],const HwZone *z) {
    const float edge[4]={z->u0,z->u1,z->v0,z->v1};
    float a[8][2],b[8][2],area=0;
    int n=3;
    memcpy(a,q,sizeof(float)*6);
    for(int e=0;e<4;e++) {
        int axis=e>>1,m=0;
        float s=e&1?-1.f:1.f;
        for(int i=0;i<n;i++) {
            float *p=a[i],*r=a[(i+1)%n],dp=s*(p[axis]-edge[e]),dr=s*(r[axis]-edge[e]);
            if(dp>=0) { b[m][0]=p[0]; b[m++][1]=p[1]; }
            if((dp<0)!=(dr<0)) {
                float t=dp/(dp-dr);
                b[m][0]=p[0]+t*(r[0]-p[0]); b[m++][1]=p[1]+t*(r[1]-p[1]);
            }
        }
        n=m;
        if(n<3) return 0;
        memcpy(a,b,sizeof(float)*2*n);
    }
    for(int i=1;i+1<n;i++) area+=(a[i][0]-a[0][0])*(a[i+1][1]-a[0][1])-(a[i][1]-a[0][1])*(a[i+1][0]-a[0][0]);
    return ab(area)*.5f;
}
static void hwAt(const HwPiece *p,float u,float v,float *o) {
    for(int k=0;k<3;k++) o[k]=p->o[k]+u*p->tu[k]+v*p->tv[k];
}
static int hwAffine(const SwInput *in,unsigned f,float scale,HwPiece *p) {
    float q[3][2],a[3],b[3],g[3],n[3]={0},t[3]={0};
    const SwU16 *ix=in->ix+3*f;
    const SwVertex *v[3]={in->v+ix[0],in->v+ix[1],in->v+ix[2]};
    hwUV(in,f,q);
    float u1=q[1][0]-q[0][0],v1=q[1][1]-q[0][1],u2=q[2][0]-q[0][0],v2=q[2][1]-q[0][1];
    float det=u1*v2-u2*v1;
    if(!(ab(det)>1e-6f) || v[0]->p[3]!=v[1]->p[3] || v[0]->p[3]!=v[2]->p[3]) return 0;
    for(int k=0;k<3;k++) {
        a[k]=(v[1]->p[k]-v[0]->p[k])*scale; b[k]=(v[2]->p[k]-v[0]->p[k])*scale;
        p->tu[k]=(a[k]*v2-b[k]*v1)/det; p->tv[k]=(b[k]*u1-a[k]*u2)/det;
        p->o[k]=v[0]->p[k]*scale-q[0][0]*p->tu[k]-q[0][1]*p->tv[k];
        for(int j=0;j<3;j++) { n[k]+=v[j]->normal[k]-127.f; t[k]+=v[j]->tangent[k]-127.f; }
    }
    hwCross(a,b,g);
    if(!hwNorm(g) || !hwNorm(n) || !hwNorm(t)) return 0;
    float side=hwDot(g,n);
    if(ab(side)<.8f) return 0;
    p->winding=side>0?1:-1;
    for(int k=0;k<3;k++) p->n[k]=g[k]*p->winding;
    /* The game's shader uses B = sign(w) * N x T. Learn how this mesh relates
       T and B to the texture axes and repeat that on the new faces. */
    p->tangent=hwDot(t,p->tu)>0?1:-1;
    hwCross(p->n,t,g);
    p->binormal=hwDot(g,p->tv)*v[0]->p[3]>0?1:-1;
    return 1;
}
/* down: unit world down in model space. */
static unsigned hwPieces(const SwInput *in,float scale,const float *down,HwPiece *out,HwWhy *why) {
    static float part[SW_MAXF];
    unsigned count=0;
    for(int z=0;z<HW_ZONES;z++) {
        const HwZone *g=hwZone+z;
        float whole=(g->u1-g->u0)*(g->v1-g->v0),q[3][2];
        for(unsigned f=0;f<in->faces;f++) { hwUV(in,f,q); part[f]=hwClip(q,g); }
        for(;;) {
            int seed=-1;
            for(unsigned f=0;f<in->faces;f++)
                if(part[f]>.02f*whole && (seed<0 || part[f]>part[seed])) seed=(int)f;
            if(seed<0) break;
            HwPiece p={0};
            if(!hwAffine(in,(unsigned)seed,scale,&p)) { part[seed]=0; why->shape++; continue; }
            float sum=0;
            for(unsigned f=0;f<in->faces;f++) if(part[f]>0) {
                hwUV(in,f,q);
                int same=1;
                for(int j=0;j<3 && same;j++) {
                    float a[3],b[3];
                    const SwVertex *v=in->v+in->ix[3*f+j];
                    hwAt(&p,q[j][0],q[j][1],a);
                    for(int k=0;k<3;k++) b[k]=v->p[k]*scale;
                    same=hwDist(a,b)<.015f;
                }
                if(same) { sum+=part[f]; part[f]=0; }
            }
            part[seed]=0;
            why->seen++;
            if(sum<.97f*whole) { why->partial++; continue; }
            if(sum>1.03f*whole) { why->overlap++; continue; }
            float lu=sq(hwDot(p.tu,p.tu)),lv=sq(hwDot(p.tv,p.tv));
            if(hwDot(p.tv,down)<.995f*lv || ab(hwDot(p.tu,p.tv))>.02f*lu*lv || ab(hwDot(p.n,down))>.05f) {
                why->shape++; continue;
            }
            if(count==HW_PIECES) { why->crowded++; return count; }
            p.zone=z;
            hwAt(&p,g->u0,g->v0,p.corner[0]); hwAt(&p,g->u1,g->v0,p.corner[1]);
            hwAt(&p,g->u1,g->v1,p.corner[2]); hwAt(&p,g->u0,g->v1,p.corner[3]);
            out[count++]=p;
        }
    }
    return count;
}
/* A half needs its neighbour across the middle edge. */
static int hwMates(const HwPiece *a,const HwPiece *b) {
    const HwZone *x=hwZone+a->zone,*y=hwZone+b->zone;
    if(!x->mate || !y->mate || hwDot(a->n,b->n)<.999f) return 0;
    const float *a0=a->corner[x->mate>0?1:0],*a1=a->corner[x->mate>0?2:3];
    const float *b0=b->corner[y->mate>0?1:0],*b1=b->corner[y->mate>0?2:3];
    return hwDist(a0,b0)<.02f && hwDist(a1,b1)<.02f &&
        hwDot(a->tu,b->tu)*x->mate*y->mate<0;
}
static unsigned hwWindows(HwPiece *p,unsigned n,HwWindow *out,HwWhy *why) {
    unsigned count=0;
    for(unsigned i=0;i<n;i++) {
        HwPiece *a=p+i,*b=0;
        if(a->used) continue;
        a->used=1;
        if(hwZone[a->zone].mate) {
            for(unsigned j=i+1;j<n;j++) if(!p[j].used && hwMates(a,p+j)) { b=p+j; break; }
            if(!b) { why->lonely++; continue; }
            b->used=1;
        }
        HwWindow w={0};
        memcpy(w.n,a->n,sizeof w.n);
        for(int k=0;k<3;k++) w.u[k]=-a->tv[k];
        hwNorm(w.u);
        hwCross(w.u,w.n,w.r);
        hwNorm(w.r);
        /* Bottom corners of one full piece, or the outer ones of two halves. */
        const float *l=a->corner[3],*r=a->corner[2],*top=a->corner[0];
        if(b) {
            l=a->corner[hwZone[a->zone].mate>0?3:2];
            top=a->corner[hwZone[a->zone].mate>0?0:1];
            r=b->corner[hwZone[b->zone].mate>0?3:2];
        }
        for(int k=0;k<3;k++) w.o[k]=(l[k]+r[k])*.5f;
        w.w=hwDist(l,r); w.h=hwDist(l,top);
        w.winding=a->winding; w.tangent=a->tangent; w.binormal=a->binormal;
        w.open=hwZone[a->zone].open && (!b || hwZone[b->zone].open);
        if(!(w.w>=.3f && w.w<=2.4f && w.h>=.35f && w.h<=4)) { why->size++; continue; }
        if(count==HW_WINDOWS) { why->crowded++; break; }
        out[count++]=w;
    }
    return count;
}
/* Triangles around one window in its own axes: x right, y up, h out. */
typedef struct { float p[3][3],area; unsigned face; } HwTri;
typedef struct { HwTri t[HW_NEAR]; unsigned n; } HwNear;
static int hwGather(const SwInput *in,float scale,const HwWindow *w,HwNear *s) {
    s->n=0;
    for(unsigned f=0;f<in->faces;f++) {
        HwTri t;
        float lo[3]={1e9f,1e9f,1e9f},hi[3]={-1e9f,-1e9f,-1e9f};
        for(int j=0;j<3;j++) {
            const SwVertex *v=in->v+in->ix[3*f+j];
            float d[3];
            for(int k=0;k<3;k++) d[k]=v->p[k]*scale-w->o[k];
            t.p[j][0]=hwDot(d,w->r); t.p[j][1]=hwDot(d,w->u); t.p[j][2]=hwDot(d,w->n);
            for(int k=0;k<3;k++) { if(t.p[j][k]<lo[k]) lo[k]=t.p[j][k]; if(t.p[j][k]>hi[k]) hi[k]=t.p[j][k]; }
        }
        if(hi[0]<-w->w-.3f || lo[0]>w->w+.3f || hi[1]<-.4f || lo[1]>w->h ||
           hi[2]<-.04f || lo[2]>.6f) continue;
        t.area=(t.p[1][0]-t.p[0][0])*(t.p[2][1]-t.p[0][1])-(t.p[1][1]-t.p[0][1])*(t.p[2][0]-t.p[0][0]);
        if(ab(t.area)<1e-6f) continue;
        t.face=f;
        if(s->n==HW_NEAR) return 0;
        s->t[s->n++]=t;
    }
    return 1;
}
/* Outermost surface in front of the glass at (x,y). Returns its face or -1. */
static int hwSurface(const HwNear *s,float x,float y,float *h) {
    int best=-1;
    for(unsigned i=0;i<s->n;i++) {
        const HwTri *t=s->t+i;
        float k=1/t->area;
        float b=((x-t->p[0][0])*(t->p[2][1]-t->p[0][1])-(y-t->p[0][1])*(t->p[2][0]-t->p[0][0]))*k;
        float c=((t->p[1][0]-t->p[0][0])*(y-t->p[0][1])-(t->p[1][1]-t->p[0][1])*(x-t->p[0][0]))*k;
        if(b<-1e-4f || c<-1e-4f || b+c>1.0001f) continue;
        float z=t->p[0][2]+b*(t->p[1][2]-t->p[0][2])+c*(t->p[2][2]-t->p[0][2]);
        if(z>=-.04f && z<=.6f && (best<0 || z>*h)) { *h=z; best=(int)t->face; }
    }
    return best;
}
static void hwTone(const SwInput *in,int face,HwTone *t) {
    const SwU16 *ix=in->ix+3*face;
    t->light=0;
    for(int j=0;j<3;j++) t->light+=in->v[ix[j]].light*(1.f/3);
    for(int k=0;k<4;k++) t->color[k]=(SwU8)((in->v[ix[0]].color[k]+in->v[ix[1]].color[k]+in->v[ix[2]].color[k]+1)/3);
}
static int hwGrow(float *lo,float *hi,float h) {
    float a=h<*lo?h:*lo,b=h>*hi?h:*hi;
    if(b-a>HW_FLAT || b>HW_DEEP) return 0;
    *lo=a; *hi=b;
    return 1;
}
#define HW_STEP .03f
/* Widest even strip beside the glass, starting at most 12 cm from it. */
static void hwLeaf(const SwInput *in,const HwNear *s,HwWindow *w,int side,float room) {
    float sign=side?1.f:-1.f,start=0,lo=1e9f,hi=-1e9f,end=0,width=0;
    float limit=w->w*.5f,least=.18f*w->w;
    int face=-1;
    if(least<.14f) least=.14f;
    for(int c=0;;c++) {
        float out=.008f+c*HW_STEP,a=lo,b=hi;
        int ok=out<=room,first=-1;
        for(int j=0;j<8 && ok;j++) {
            float h=0;
            int f=hwSurface(s,sign*(w->w*.5f+out),.02f+j*(w->h-.04f)/7,&h);
            if(j==4) first=f;
            ok=f>=0 && hwGrow(&a,&b,h);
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
    w->hinge[side]=sign*(w->w*.5f+start);
    w->leaf[side]=width<limit?width:limit;
    w->lo[side]=lo; w->hi[side]=hi;
    hwTone(in,face,w->tone+side);
}
static int hwShelf(const SwInput *in,const HwNear *s,const HwWindow *w,float top,float ext,float *lo,float *hi,HwTone *t) {
    *lo=1e9f; *hi=-1e9f;
    for(int c=0;c<=10;c++) for(int j=0;j<3;j++) {
        float h=0,x=(w->w*.5f+ext-.008f)*(c*.2f-1);
        int f=hwSurface(s,x,top-.006f-j*(HW_SILL_H-.012f)*.5f,&h);
        if(f<0 || !hwGrow(lo,hi,h)) return 0;
        if(c==5 && j==1) hwTone(in,f,t);
    }
    return 1;
}
/* Free width towards the nearest glass on the same wall, shared equally. */
static float hwRoom(const HwWindow *w,const HwPiece *p,unsigned n,int side) {
    float room=w->w*.5f+.2f;
    for(unsigned i=0;i<n;i++) {
        float lo[2]={1e9f,1e9f},hi[2]={-1e9f,-1e9f},h=0;
        for(int j=0;j<4;j++) {
            float d[3];
            for(int k=0;k<3;k++) d[k]=p[i].corner[j][k]-w->o[k];
            float q[2]={hwDot(d,w->r)*(side?1.f:-1.f),hwDot(d,w->u)};
            h=hwDot(d,w->n);
            for(int k=0;k<2;k++) { if(q[k]<lo[k]) lo[k]=q[k]; if(q[k]>hi[k]) hi[k]=q[k]; }
        }
        if(ab(h)>.6f || hi[1]<-.2f || lo[1]>w->h || hi[0]<=w->w*.5f+.01f) continue;
        float gap=(lo[0]-w->w*.5f)*.5f-.01f;
        if(gap<room) room=gap;
    }
    return room;
}
/* Returns whether anything can be built. */
static int hwFit(const SwInput *in,float scale,HwWindow *w,const HwPiece *p,unsigned n,HwWhy *why) {
    static HwNear s;
    if(!hwGather(in,scale,w,&s)) { why->crowded++; return 0; }
    float room[2]={hwRoom(w,p,n,0),hwRoom(w,p,n,1)};
    if(w->open) {
        for(int k=0;k<2;k++) hwLeaf(in,&s,w,k,room[k]);
        /* A single shutter looks like a mistake. Keep the pair equal. */
        float least=w->leaf[0]<w->leaf[1]?w->leaf[0]:w->leaf[1];
        w->leaf[0]=w->leaf[1]=least;
        if(least<=0) why->noleaf++;
    }
    w->left=w->right=0;
    for(int c=0;c<4 && w->right<=w->left;c++) for(int e=1;e>=0;e--) {
        float ext=e?.06f:0;
        if(e && (room[0]<ext || room[1]<ext)) continue;
        if(!hwShelf(in,&s,w,-.04f*c,ext,&w->slo,&w->shi,w->tone+2)) continue;
        w->top=-.04f*c; w->left=-w->w*.5f-ext; w->right=w->w*.5f+ext;
        break;
    }
    if(w->right<=w->left) why->nosill++;
    return w->leaf[0]>0 || w->right>w->left;
}

/* Writer. Positions are SHORT4 with a common integer w, as in game meshes. */
typedef struct { HwVertex *v; unsigned quads; float scale,step; int w; } HwOut;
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
    /* r x u = n in window axes only if r,u,n are right-handed, which hwWindows ensures. */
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
/* k: 0 nothing, 1 full size. Leaves unfold from the hinge, the sill grows from
   its top edge out of the wall, so there is no jump at either end. */
static void hwEmit(HwOut *o,const HwWindow *w,float k) {
    if(!(k>0)) return;
    if(w->leaf[0]>0) for(int side=0;side<2;side++) {
        HwPart m={w,w->tone+side,w->hinge[side],0,w->lo[side],k,1,k};
        /* Atlas shutter: stiles, rails and two louvre fields. a runs from the hinge. */
        static const float A[4]={2,34,188,218},B[6]={1238,1203,1040,985,697,648};
        float x[4],y[6],back=w->lo[side]-.005f,front=w->hi[side]+HW_LEAF,field=front-.018f;
        for(int i=0;i<4;i++) x[i]=w->hinge[side]+(side?1.f:-1.f)*w->leaf[side]*(A[i]-A[0])/(A[3]-A[0]);
        for(int i=0;i<6;i++) y[i]=.015f+(w->h-.025f)*(B[i]-B[0])/(B[5]-B[0]);
        for(int i=0;i<3;i++) {
            int l=side?i:i+1,r=side?i+1:i;     /* ascending x on both sides */
            for(int j=0;j<5;j++) {
                int stile=i!=1,rail=j==0 || j==2 || j==4;
                if(stile && j) continue;
                float uv[4]={HW_U(A[l]),HW_V(B[stile?5:j+1]),HW_U(A[r]),HW_V(B[stile?0:j])};
                hwBox(o,&m,x[l],x[r],y[stile?0:j],y[stile?5:j+1],back,stile || rail?front:field,uv,
                      stile?15:rail?12:0);
            }
        }
    }
    if(w->right>w->left) {
        HwPart m={w,w->tone+2,0,w->top,w->slo,1,k,k};
        static const float uv[4]={HW_U(330),HW_V(262),HW_U(720),HW_V(312)};    /* plain lintel stone */
        hwBox(o,&m,w->left,w->right,w->top-HW_SILL_H,w->top,w->slo-.005f,w->shi+HW_SILL,uv,15);
    }
}
#endif
