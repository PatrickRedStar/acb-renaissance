/* Portable CPU part. No D3D, filesystem, heap or global game state.
   Input positions are decoded in model units. UV is the raw normalized
   coordinate read by VS (before multiplication by 16). */
#ifndef STONE_MESH_H
#define STONE_MESH_H
#define SW_FACES 28
#define SW_LIMIT 2048
#define SW_MAXF 768
#define SW_DIV 48
#define SW_VPF ((SW_DIV+1)*(SW_DIV+2)/2)
#define SW_IPF (3*SW_DIV*SW_DIV)
#define SW_NV (SW_FACES*SW_VPF)
#define SW_NI (SW_FACES*SW_IPF)
#define SW_SIDE 256
typedef unsigned char SwU8;
typedef unsigned short SwU16;
typedef struct {
    float p[4], uv[2], light;
    SwU8 normal[4], tangent[4];
    float delta[3];
    SwU8 color[4];
} SwVertex;
typedef char SwCheck[sizeof(SwVertex)==52 && SW_NV<65536 && sizeof(SwU16)==2 ? 1 : -1];
typedef struct {
    SwVertex v[SW_LIMIT];
    SwU16 ix[SW_MAXF*3];
    unsigned count, faces;
} SwInput;
typedef struct {
    SwU8 border[SW_MAXF]; /* Bit j corresponds to the edge opposite corner j. */
    float lo[3], hi[3];
    int div,vpf,ipf,vertices,indices;
} SwPlan;
static float swUnit(float t) { return t>0 ? (t<1 ? t : 1) : 0; }
static float swEase(float t) { t=swUnit(t); return t*t*(3-2*t); }
static int swFloor(float x) { int i=(int)x; return i-(x<(float)i); }
static int swLarger(int a,int b) { return a>b ? a:b; }
static float swMap(const SwU8 *h,float u,float v) {
    float x=u*(16*SW_SIDE)-.5f,y=v*(16*SW_SIDE)-.5f;
    int a=swFloor(x),b=swFloor(y);
    x-=a; y-=b;
    unsigned l=(unsigned)a&255,r=(unsigned)(a+1)&255;
    unsigned t=((unsigned)b&255)*256,bt=((unsigned)(b+1)&255)*256;
    float h0=h[t+l]+x*((int)h[t+r]-h[t+l]);
    float h1=h[bt+l]+x*((int)h[bt+r]-h[bt+l]);
    return (h0+y*(h1-h0))*(1.f/255.f);
}
/* Reject malformed, very large and non-manifold input. Duplicated UV
   islands are treated as separate patches and pinned on both sides. */
/* Shared by the render-thread-only, nonrecursive builder and its tests.
   At most 2304 unique edges, with a bounded open-addressed table. */
static int swResolution(unsigned faces,SwPlan *p) {
    if(!faces || faces>SW_MAXF) return 0;
    int d=SW_DIV;
    while(d>2 && (faces*(d+1)*(d+2)/2>SW_NV || faces*3*d*d>SW_NI)) d--;
    p->div=d; p->vpf=(d+1)*(d+2)/2; p->ipf=3*d*d;
    p->vertices=faces*p->vpf; p->indices=faces*p->ipf;
    return p->vertices<=SW_NV && p->indices<=SW_NI;
}
static int swPlan(const SwInput *in, SwPlan *p) {
    static struct SwEdge { unsigned key; int id; } edges[8192];
    if(!swResolution(in->faces,p)) return 0;
    for(int q=0;q<8192;q++) edges[q].key=0;
    if (in->count<3 || in->count>SW_LIMIT) return 0;
    for (int j=0;j<3;j++) { p->lo[j]=1e6f; p->hi[j]=-1e6f; }
    for (int f=0;f<(int)in->faces;f++) {
        const SwU16 *ii=in->ix+3*f;
        p->border[f]=7;
        for(int j=0;j<3;j++) {
            if(ii[j]>=in->count || ii[j]==ii[(j+1)%3]) return 0;
            const SwVertex *v=&in->v[ii[j]];
            if (!(v->p[3]==1 || v->p[3]==-1) || !(v->light>=0 && v->light<=1)) return 0;
            for(int k=0;k<2;k++) if (!(v->uv[k]>=-1 && v->uv[k]<=1)) return 0;
            float norm=0;
            for(int k=0;k<3;k++) {
                float x=v->p[k],n=(float)v->normal[k]-127;
                if (!(x>=-1024 && x<=1024)) return 0;
                if(x<p->lo[k]) p->lo[k]=x;
                if(x>p->hi[k]) p->hi[k]=x;
                norm+=n*n;
            }
            if(norm<14000 || norm>18500) return 0;
            SwU16 a=ii[(j+1)%3],b=ii[(j+2)%3];
            if(a>=in->count || b>=in->count || a==b) return 0;
            unsigned key=(a<b?(unsigned)a*SW_LIMIT+b:(unsigned)b*SW_LIMIT+a)+1;
            unsigned q=(key*2654435761u)>>19;
            int attempts=0;
            while(edges[q].key && edges[q].key!=key) {
                if(++attempts>96) return 0;
                q=(q+1)&8191;
            }
            if(!edges[q].key) { edges[q].key=key; edges[q].id=f*3+j; }
            else {
                int id=edges[q].id;
                if(id<0) return 0;
                int g=id/3,k=id%3;
                if(in->ix[3*g+(k+1)%3]!=b || in->ix[3*g+(k+2)%3]!=a) return 0;
                p->border[g]&=(SwU8)~(1u<<k);
                p->border[f]&=(SwU8)~(1u<<j);
                edges[q].id=-1;
            }
        }
        const SwVertex *a=&in->v[ii[0]],*b=&in->v[ii[1]],*c=&in->v[ii[2]];
        if (a->p[3]!=b->p[3] || a->p[3]!=c->p[3]) return 0;
        float ab[3],ac[3],area=0;
        for(int j=0;j<3;j++) { ab[j]=b->p[j]-a->p[j]; ac[j]=c->p[j]-a->p[j]; }
        for(int j=0;j<3;j++) {
            int k=(j+1)%3;
            float cross=ab[j]*ac[k]-ac[j]*ab[k];
            area+=cross*cross;
        }
        if(!(area>1e-12f)) return 0;
    }
    return 1;
}
static float swDist2(const SwPlan *p,const float *eye) {
    float d=0;
    for (int j=0;j<3;j++) {
        if(!(eye[j]>=-1e5f && eye[j]<=1e5f)) return 1e12f;
        float t=eye[j]<p->lo[j]?p->lo[j]-eye[j]:eye[j]>p->hi[j]?eye[j]-p->hi[j]:0;
        d+=t*t;
    }
    return d;
}
static float swMix(float x,float y,float z,int i,int j,int k,float inv) {
    return (x*i+y*j+z*k)*inv;
}
/* Row y contains D+1-y vertices. Both sides of a shared edge evaluate
   the same two weighted endpoints, including identical feature fading. */
static void swFace(const SwInput *in,const SwPlan *p,const SwU8 *map,
                   int f,float amp,SwVertex *out,SwU16 *idx) {
    const SwU16 *ix=in->ix+3*f;
    const SwVertex *a=in->v+ix[0],*b=in->v+ix[1],*c=in->v+ix[2];
    float inv=1.f/p->div;
    int row=f*p->vpf, border=p->border[f];
    for(int y=0;y<=p->div;y++) {
        int len=p->div-y;
        for(int x=0;x<=len;x++,out++) {
            int i=len-x,j=x,k=y;
#define SW_BLEND(field) swMix(a->field,b->field,c->field,i,j,k,inv)
            for(int u=0;u<3;u++) out->p[u]=SW_BLEND(p[u]);
            out->p[3]=a->p[3];
            for(int u=0;u<2;u++) out->uv[u]=SW_BLEND(uv[u]);
            out->light=SW_BLEND(light);
            for(int u=0;u<4;u++) {
                out->color[u]=(SwU8)(SW_BLEND(color[u])+.5f);
                out->normal[u]=(SwU8)(SW_BLEND(normal[u])+.5f);
                out->tangent[u]=(SwU8)(SW_BLEND(tangent[u])+.5f);
            }
            int ramp=p->div-swLarger(i,swLarger(j,k));
            if((border&1) && i<ramp) ramp=i;
            if((border&2) && j<ramp) ramp=j;
            if((border&4) && k<ramp) ramp=k;
            float h=swMap(map,out->uv[0],out->uv[1]);
            /* Keep the original surface at mortar level, including seams. */
            float d=swEase((h-.50f)*2.f)*amp*swEase(.5f*ramp)*(1.f/127);
            for(int u=0;u<3;u++) out->delta[u]=(SW_BLEND(normal[u])-127)*d;
#undef SW_BLEND
            if(x<len) {
                int q=row+x;
                *idx++=(SwU16)q; *idx++=(SwU16)(q+1); *idx++=(SwU16)(q+len+1);
                if(x+1<len) {
                    *idx++=(SwU16)(q+1); *idx++=(SwU16)(q+len+2); *idx++=(SwU16)(q+len+1);
                }
            }
        }
        row+=len+1;
    }
}
#endif
