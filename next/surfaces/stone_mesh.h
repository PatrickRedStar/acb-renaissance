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
#define SW_TILE_LIP .035f   /* metres, see SwPlan.lip */
typedef unsigned char SwU8;
typedef unsigned short SwU16;
/* Filter only the private elevation field. Periodic [1 2 1] in both
   axes, four rows of scratch, no per-vertex kernel or extra texture. */
static inline void swTrimRow(SwU16 *dst,const SwU8 *src) {
    for (int x=0;x<SW_SIDE;x++)
        dst[x]=src[(x+SW_SIDE-1)%SW_SIDE]+2*src[x]+src[(x+1)%SW_SIDE];
}
static inline void swPrepareMap(unsigned key,SwU8 *map) {
    int tile=key==0xfc1f7b74u;
    if (!tile && key!=0xc28cbda0u) return;
    SwU16 first[SW_SIDE], row[3][SW_SIDE];
    swTrimRow(first,map);
    swTrimRow(row[2],map+(SW_SIDE-1)*SW_SIDE);
    for (int y=0;y<SW_SIDE;y++) {
        SwU16 *a=y==1?first:row[(y+2)%3], *b=y?row[y%3]:first;
        SwU16 *c=y+1==SW_SIDE?first:row[(y+1)%3];
        if (y+1<SW_SIDE) swTrimRow(c,map+(y+1)*SW_SIDE);
        if(!tile){
            for(int x=0;x<SW_SIDE;x++)
                map[y*SW_SIDE+x]=(SwU8)((a[x]+2*b[x]+c[x]+8)>>4);
            continue;
        }
        /* Four 64-texel courses in the roof height field. Round the
           leading shoulder toward level 220 and recess the seat under
           the next tile. Keep the four samples either side of a joint
           and any deep valleys unchanged. Tilt reads this same field. */
        int t=y&63;
        if(t<=3 || t>=60)continue;
        int nose=10-__builtin_abs(t-12),tail=27-__builtin_abs(t-33);
        int lift=nose>0 ? (18*nose*(20-nose)+50)/100 : 0;
        int tuck=tail>0 ? (24*tail*(54-tail)+364)/729 : 0;
        int ramp=t<32?t-3:60-t;
        if(ramp>4)ramp=4;
        for(int x=0;x<SW_SIDE;x++){
            int mean=(a[x]+2*b[x]+c[x]+8)>>4;
            int k=y*SW_SIDE+x,h=map[k];
            int weight=h<96?0:h>160?256:(h-96)*4;
            int room=mean>=156 ? 220-mean : 64;
            int adjust=mean+(lift*room+32)/64-tuck-h;
            int beta=weight*ramp;
            int result=h+(adjust*beta+(adjust<0?-512:512))/1024;
            map[k]=(SwU8)(result<0 ? 0 : result>255 ? 255 : result);
        }
    }
}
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
typedef struct { float uv[4]; } SwGrad;
typedef struct {
    SwU8 border[SW_MAXF]; /* Bit j corresponds to the edge opposite corner j. */
    SwU8 pinned[SW_MAXF]; /* Incident to an open edge anywhere in the fan. */
    SwU8 exposed[SW_MAXF]; /* Geometric edge, independently of split UVs. */
    unsigned *overhang;
    int courses,panels,trim,cornice;
    const SwGrad *grad;
    unsigned *tilts;
    /* Two-layer materials: UV scale of the first layer and the affine
       second-layer share mix[0]*W+mix[1], W being the normal's fourth byte. */
    float scale[2],mix[2];
    int layered;
    /* Length in model units which bounds the tile lip: a face of at least
       four of it, a shift of 16/35. 0 follows the relief height. */
    float lip;
    /* Highest rise at each input vertex. A face climbs to full height within
       two rows of a pinned edge. On a bevel two centimetres wide that stood
       up as a steep fin, so the climb is held to 45 degrees. */
    float room[SW_LIMIT];
    float lo[3], hi[3];
    int div,vpf,ipf,vertices,indices;
} SwPlan;
static float swUnit(float t) { return t>0 ? (t<1 ? t : 1) : 0; }
static float swEase(float t) { t=swUnit(t); return t*t*(3-2*t); }
static int swFloor(float x) { int i=(int)x; return i-(x<(float)i); }
static int swLarger(int a,int b) { return a>b ? a:b; }
#include "stone_clay.h"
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
static float swRoot(float x) {
    if(!(x>0)) return 0;
#if defined(_WIN32) && defined(__i386__)
    __asm__("fsqrt" : "+t"(x));
    return x;
#else
    return __builtin_sqrtf(x);
#endif
}
static int swPlan(const SwInput *in, SwPlan *p) {
    static struct SwEdge { unsigned key; int id; } edges[8192];
    p->courses=p->panels=p->trim=p->cornice=p->layered=0;
    p->scale[0]=p->scale[1]=1; p->mix[0]=p->mix[1]=0;
    p->lip=0;
    p->grad=0;
    p->tilts=0;
    p->overhang=0;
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
    /* Pin only true open, split or UV boundaries. Pinning every original
       vertex, including internal ones, dents a continuous tile at each
       corner of the original low-poly mesh. Propagate through the fan
       so two faces on opposite sides still share identical edge heights. */
    static SwU8 boundary[SW_LIMIT];
    for(unsigned i=0;i<in->count;i++) boundary[i]=0;
    for(unsigned f=0;f<in->faces;f++) for(int j=0;j<3;j++)
        if(p->border[f] & (7u^(1u<<j))) boundary[in->ix[3*f+j]]=1;
    for(unsigned f=0;f<in->faces;f++) {
        unsigned mask=0;
        for(int j=0;j<3;j++) mask|=(unsigned)boundary[in->ix[3*f+j]]<<j;
        p->pinned[f]=(SwU8)mask;
    }
    for(unsigned i=0;i<in->count;i++) p->room[i]=1e6f;
    for(unsigned f=0;f<in->faces;f++) {
        const SwU16 *t=in->ix+3*f;
        for(int j=0;j<3;j++) if((p->border[f]|p->pinned[f])>>j&1) {
            const float *a=in->v[t[j]].p,*b=in->v[t[(j+1)%3]].p,*c=in->v[t[(j+2)%3]].p;
            float ll=0,hh=0,bc=0;
            for(int k=0;k<3;k++) { float x=c[k]-b[k],y=a[k]-b[k]; ll+=x*x; hh+=y*y; bc+=x*y; }
            float r=swRoot(hh-bc*bc/ll)*2/p->div;
            for(int k=0;k<3;k++) if(r<p->room[t[k]]) p->room[t[k]]=r;
        }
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
/* Door atlas: the central half of the 256px height field lies near
   0.55..0.69. Keep grooves flat, raise panels over a smooth shoulder,
   then flatten the highest relief. Never add a lip at an open edge. */
static float swPanel(float h) { return swEase((h-.56f)/.22f); }
/* A shallow shoulder separates two rounded bevels. Keep both caps and
   use the same zero-slope joins in displacement and lighting samples. */
static float swPanelSteps(float h) {
    if(h<.635f) return .40f*swEase((h-.56f)/.075f);
    if(h<.695f) return .40f+.10f*swEase((h-.635f)/.060f);
    return .50f+.50f*swEase((h-.695f)/.085f);
}
/* On straight trims most of the field lies within a few levels of
   0.58. Keep those broad planes still. Two soft steps pick out the
   shoulder and narrower crown. The 1:8 ornamental strip uses a gentler
   single ramp to avoid turning the carving into a row of sharp ridges. */
static float swTrim(float h,int narrow) {
    if(narrow) return swEase((h-.56f)/.31f);
    return .57f*swEase((h-.59f)/.085f)+.43f*swEase((h-.685f)/.115f);
}
/* The central band of the castle cornice is lower than Trim01/02.
   One continuous profile lifts the broad bevel without cutting a
   second narrow ridge into the top of the moulding. */
static float swCastle(float h) { return swEase((h-.535f)/.22f); }
/* Only for the verified tiled material. Four courses in the height
   field, a pronounced low point near the last sample of each quarter.
   A tile starts proud of the seam and loses height under the next row. */
static float swCourse(float h,float v) {
    float x=v*64.f;
    float phase=x-swFloor(x);
    float edge=swEase(phase*16.f)*(1.f-swEase((phase-.12f)*1.17f));
    float stone=swEase((h-.50f)*2.f);
    float crown=swEase((h-.23f)*2.1f);
    return swUnit(.77f*stone+.23f*crown*edge);
}
/* A near-horizontal edge in UV with increasing V toward the interior.
   Guard against atlas pieces, diagonal cuts, thin slivers and folds.
   The initial tessellation stays inside the face. The separate projection
   below also requires a position-only test for adjacent faces. */
static int swLipEdge(const SwInput *in,const SwPlan *p,int f,float reach) {
    if((!p->courses && !p->cornice) || !p->border[f] || p->div<8) return -1;
    const SwU16 *t=in->ix+3*f;
    int match=-1;
    for(int q=0;q<3;q++) if((p->border[f]>>q)&1) {
        const SwVertex *a=&in->v[t[q]],*b=&in->v[t[(q+1)%3]],*c=&in->v[t[(q+2)%3]];
        float u=b->uv[0]-c->uv[0],v=b->uv[1]-c->uv[1];
        float inward=a->uv[1]-.5f*(b->uv[1]+c->uv[1]);
        if(u*u<1.e-6f || v*v>.003f*u*u || v*v>1.e-6f ||
           inward<.00075f || inward*64.f>.2f*p->div) continue;
        if(p->cornice) {
            /* The upper edge of this one atlas, within one field sample.
               Do not treat a cut at a quarter of the chart as a tile. */
            float start=16.f*b->uv[1], end=16.f*c->uv[1];
            float offset=swFloor(start+.5f);
            start-=offset; end-=offset;
            if(start*start>1.f/65536 || end*end>1.f/65536 ||
               inward*4096.f>2.25f*p->div || u*u>.0625f*.0625f) continue;
        } else {
            float phase=32.f*(b->uv[1]+c->uv[1]);
            phase-=swFloor(phase);
            if(phase>.20f && phase<.96f) continue;
        }
        float length=0,altitude=0,project=0;
        for(int l=0;l<3;l++) {
            float x=c->p[l]-b->p[l],y=a->p[l]-b->p[l];
            length+=x*x; altitude+=y*y; project+=x*y;
        }
        if(length<16*reach*reach || project<-.05f*length || project>1.05f*length ||
           altitude*length-project*project<16*reach*reach*length) continue;
        if(match>=0) return -1;
        match=q;
    }
    return match;
}
static float swMix(float x,float y,float z,float i,float j,float k,float inv) {
    return (x*i+y*j+z*k)*inv;
}
/* Look one row into the moulding on either side of the proposed nose.
   Both must carry a raised band. Never derive support from a colour edge
   or borrow the first sample of the neighbouring chart across the wrap. */
static float swCorniceSupport(const SwVertex *a,const SwVertex *b,const SwVertex *c,
                              const SwU8 *map,const float *bary,int edge,float inv) {
    float lower=1.f;
    for(int s=1;s<=2;s++) {
        float w[3]={bary[0],bary[1],bary[2]};
        w[edge]++; w[(edge+s)%3]--;
        float u=swMix(a->uv[0],b->uv[0],c->uv[0],w[0],w[1],w[2],inv);
        float v=swMix(a->uv[1],b->uv[1],c->uv[1],w[0],w[1],w[2],inv);
        float row=v*16.f;
        if(row-swFloor(row+.5f)<.5f/SW_SIDE) return 0;
        float h=swMap(map,u,v);
        if(h<lower) lower=h;
    }
    return swEase((lower-.62f)/.19f);
}
/* How much of the first layer remains where both alphas are equal. */
static float swCover(const SwPlan *p,float w) {
    return p->layered ? 1-swUnit(p->mix[0]*w*(1.f/255)+p->mix[1]) : 1;
}
/* Mean height component of the normals, row is the third world row. */
static inline float swUpward(const SwInput *in,const float *row,float scale) {
    float sum=0;
    for(unsigned i=0;i<in->count;i++) for(int k=0;k<3;k++)
        sum+=row[k]*((int)in->v[i].normal[k]-127);
    return sum/(127*scale*in->count);
}
/* Half the RMS distance between neighbouring vertices, in texels of the
   height field. A wide wall has more texels than vertices. Without this
   filter single vertices would drop into joints and raise random spikes. */
static inline int swSoftRadius(const SwInput *in,const SwPlan *p) {
    float sum=0;
    for(unsigned i=0;i<3*in->faces;i++) {
        const float *a=in->v[in->ix[i]].uv,*b=in->v[in->ix[i%3==2 ? i-2 : i+1]].uv;
        float u=(a[0]-b[0])*p->scale[0],v=(a[1]-b[1])*p->scale[1];
        sum+=u*u+v*v;
    }
    float texel=(16.f*SW_SIDE)/p->div,limit=sum/(3*in->faces)*texel*texel;
    int r=0;
    while(r<SW_SIDE/8 && 4*(r+1)*(r+1)<=limit) r++;
    return r;
}
/* Periodic box filter of 2r+1 texels in both axes. One radius per mesh, so
   neighbouring faces still read identical heights on their shared edge. */
static inline void swSoften(SwU8 *map,int r) {
    SwU8 line[SW_SIDE];
    for(int dir=0;dir<2;dir++) for(int i=0;i<SW_SIDE;i++) {
        SwU8 *m=map+(dir ? i : i*SW_SIDE);
        int step=dir ? SW_SIDE : 1,sum=0,n=2*r+1;
        for(int x=0;x<SW_SIDE;x++) line[x]=m[x*step];
        for(int x=-r;x<=r;x++) sum+=line[x&(SW_SIDE-1)];
        for(int x=0;x<SW_SIDE;x++) {
            m[x*step]=(SwU8)((sum+r)/n);
            sum+=line[(x+r+1)&(SW_SIDE-1)]-line[(x-r)&(SW_SIDE-1)];
        }
    }
}
static float swShape(const SwPlan *p,float h,float v) {
    return p->courses==SW_CLAY_PROFILE ? h : p->courses ? swCourse(h,v) :
           p->panels==2 ? swPanelSteps(h) :
           p->panels ? swPanel(h) :
           p->trim==3 ? swCastle(h) :
           p->trim ? swTrim(h,p->trim==2) : swEase((h-.50f)*2.f);
}
#include "stone_tilt.h"
/* The old edge is the underside anchor. Only the supported first inner
   row can project beyond it. Use the orthogonal projection in model space
   so mirroring UVs or rotating the object cannot reverse the return. */
static int swEavesVector(const SwInput *in,const SwPlan *p,int f,int edge,
                         float reach,float *dir,float *inset) {
    if(!p->overhang || edge<0 || !(p->exposed[f]&(1<<edge)))return 0;
    const SwU16 *t=in->ix+3*f;
    const SwVertex *a=&in->v[t[edge]],*b=&in->v[t[(edge+1)%3]],*c=&in->v[t[(edge+2)%3]];
    float along[3],side[3],ll=0,proj=0,hh=0;
    for(int k=0;k<3;k++){
        along[k]=c->p[k]-b->p[k];side[k]=b->p[k]-a->p[k];
        ll+=along[k]*along[k];proj+=side[k]*along[k];
    }
    if(!(ll>=16.f*reach*reach && ll>1.e-12f))return 0;
    for(int k=0;k<3;k++){dir[k]=side[k]-along[k]*(proj/ll);hh+=dir[k]*dir[k];}
    if(!(hh>=16.f*reach*reach && hh>1.e-12f))return 0;
    /* A hard corner or split with normals running along the surface
       could fold across itself. Keep just the existing relief there. */
    for(int i=0;i<3;i++){
        float u=0,v=0;
        const SwU8 *n=in->v[t[i]].normal;
        for(int k=0;k<3;k++) {
            u+=(n[k]-127)*dir[k];
            v+=(n[k]-127)*along[k];
        }
        if(u*u>144.f*hh || v*v>144.f*ll)return 0;
        if(i) {
            float pair=0;
            for(int k=0;k<3;k++)pair+=(n[k]-127)*(in->v[t[0]].normal[k]-127);
            if(pair<13500)return 0;
        }
    }
    hh=swRoot(hh);
    *inset=hh*(.125f/p->div);
    if(!(*inset<.26f*reach))return 0;
    for(int k=0;k<3;k++)dir[k]/=hh;
    return 1;
}
/* Row y contains D+1-y vertices. Both sides of a shared edge evaluate
   the same two weighted endpoints, including identical feature fading. */
static int swFace(const SwInput *in,const SwPlan *p,const SwU8 *map,
                   int f,float amp,SwVertex *out,SwU16 *idx) {
    const SwU16 *ix=in->ix+3*f;
    const SwVertex *a=in->v+ix[0],*b=in->v+ix[1],*c=in->v+ix[2];
    float inv=1.f/p->div,room[3];
    /* Tiles, the castle cornice and cornices bring their own edge profile. */
    for(int j=0;j<3;j++) room[j]=p->courses || p->cornice || p->trim==3 || p->room[ix[j]]>amp ? amp : p->room[ix[j]];
    int row=f*p->vpf, border=p->border[f], pinned=p->pinned[f];
    float reach=p->lip>0 ? p->lip : amp;
    int edge=swLipEdge(in,p,f,reach),raised=0;
    float outward[3]={0},inset=0;
    int project=swEavesVector(in,p,f,edge,reach,outward,&inset);
    if(p->cornice && !project) edge=-1;
    for(int y=0;y<=p->div;y++) {
        int len=p->div-y;
        for(int x=0;x<=len;x++,out++) {
            int i=len-x,j=x,k=y;
            float bary[3]={(float)i,(float)j,(float)k};
            int lip=edge>=0 && i>=1 && j>=1 && k>=1 && bary[edge]==1.f &&
                    bary[(edge+1)%3]>=2.f && bary[(edge+2)%3]>=2.f;
            float support=0;
            if(lip && p->cornice) {
                support=swCorniceSupport(a,b,c,map,bary,edge,inv);
                /* Ignore vanishing shifts smaller than a thousandth of
                   a lattice step. At world scale they can round backwards. */
                lip=support>.0012f;
            }
            if(lip) {
                /* Steepen the return in the first interior strip.
                   Resample every attribute at the new barycentrics.
                   The undeformed surface still maps to the original UVs. */
                float shift=p->cornice ? .875f*support : .875f;
                bary[edge]-=shift;
                bary[(edge+1)%3]+=.5f*shift;
                bary[(edge+2)%3]+=.5f*shift;
            }
#define SW_BLEND(field) swMix(a->field,b->field,c->field,bary[0],bary[1],bary[2],inv)
            for(int u=0;u<3;u++) out->p[u]=SW_BLEND(p[u]);
            out->p[3]=a->p[3];
            for(int u=0;u<2;u++) out->uv[u]=SW_BLEND(uv[u]);
            out->light=SW_BLEND(light);
            for(int u=0;u<4;u++) {
                out->color[u]=(SwU8)(SW_BLEND(color[u])+.5f);
                out->normal[u]=(SwU8)(SW_BLEND(normal[u])+.5f);
                out->tangent[u]=(SwU8)(SW_BLEND(tangent[u])+.5f);
            }
            int ramp=p->div-swLarger((pinned&1)?i:0,swLarger((pinned&2)?j:0,(pinned&4)?k:0));
            if((border&1) && i<ramp) ramp=i;
            if((border&2) && j<ramp) ramp=j;
            if((border&4) && k<ramp) ramp=k;
            float h=swMap(map,out->uv[0]*p->scale[0],out->uv[1]*p->scale[1]);
            /* Keep the original surface at mortar level, including seams. */
            float shape=swShape(p,h,out->uv[1]),falloff=swEase(.5f*ramp);
            float rise=shape*falloff*swCover(p,SW_BLEND(normal[3]));
            float tall=swMix(room[0],room[1],room[2],bary[0],bary[1],bary[2],inv);
            if(p->grad) swTilt(p,map,ix,bary,inv,tall*falloff,out);
            if(lip && p->cornice) {
                /* The anchored strip turns back to the original boundary.
                   Fade its height with the same support as the footprint. */
                float nose=.76f*support;
                if(rise<nose) rise=nose;
                raised+=rise>.12f;
            } else if(lip) {
                /* Read ten texels into this course. Preserve the dark gaps
                   between neighbouring tiles, including at the rolled end. */
                float inner=swMap(map,out->uv[0],out->uv[1]+10.f/4096.f);
                float rim=p->courses==SW_CLAY_PROFILE ? .76f*swEase((inner-.04f)*1.6f) : .76f*swEase((inner-.33f)*1.9f);
                if(rim>rise) rise=rim;
                /* Keep a dark channel open. Two vertices one strip back
                   support this lip. Bound its rise over the lower one to
                   avoid a thin, isolated fin along the cut. */
                for(int s=1;s<=2;s++) {
                    int w[3]={i,j,k};
                    int side=(edge+s)%3;
                    w[edge]++; w[side]--;
                    float u=swMix(a->uv[0],b->uv[0],c->uv[0],w[0],w[1],w[2],inv);
                    float v=swMix(a->uv[1],b->uv[1],c->uv[1],w[0],w[1],w[2],inv);
                    float support=swShape(p,swMap(map,u,v),v);
                    if(w[side]==1 && (border & (1<<side))) support*=.5f;
                    if(rise>support+.12f) rise=support+.12f;
                }
                raised+=rise>.12f;
            }
            float d=rise*tall*(1.f/127);
            for(int u=0;u<3;u++) out->delta[u]=(SW_BLEND(normal[u])-127)*d;
            if(project && lip && rise>.12f) {
                /* As the load factor changes the shader scales this vector
                   and the lift together. Hold the original seam and keep
                   the taper inside both ends of a triangle. */
                float l=bary[(edge+1)%3],r=bary[(edge+2)%3];
                float edgeFade=swEase(((l<r?l:r)-1.4f)*.48f);
                float target=p->cornice ? amp*.94f*edgeFade*support :
                                          reach*(16.f/35.f)*edgeFade*swEase((rise-.12f)*2.f);
                float component=0;
                for(int u=0;u<3;u++)component+=out->delta[u]*outward[u];
                float extra=target-component;
                if(extra>0){
                    for(int u=0;u<3;u++)out->delta[u]+=outward[u]*extra;
                    float anchor=p->cornice ? inset*(8.f*bary[edge]) : inset;
                    if(target>anchor+.001f*reach)(*p->overhang)++;
                }
            }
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
    return raised;
}
#endif
