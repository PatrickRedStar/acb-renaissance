/* CPU orthographic scan of the actual swFace triangles on a synthetic plane.
   Usage: front_angles gfx_hd 3|4. Units are mm. Each ray is registered to
   the same point on the flat wall while the viewing angle changes. There
   is no lighting, pixel filter, game camera, collision or other geometry. */
#include "profile_grid.h"
#ifdef NDEBUG
#error "This test and its fixture require assertions."
#endif

enum { RAYS=4096, LINES=33, STEPS=32, BINS=16001, MAXSEG=2*SW_MAXF };
typedef struct { double x,h; } Point;
typedef struct { Point a,b; } Segment;
static Segment line[MAXSEG];
static double hit[RAYS],prev[RAYS];
static int faces[RAYS];

/* Intersect the expanded triangles at a fixed Y. Canonical edge order
   makes the same shared endpoint bit-identical in both adjacent faces. */
static int section(double y) {
    int count=0;
    for(int q=0;q<plan.indices;q+=3) {
        Point side[2]; int n=0;
        for(int j=0;j<3;j++) {
            const SwVertex *a=vertices+indices[q+j],*b=vertices+indices[q+(j+1)%3];
            if((a->p[1]>y)==(b->p[1]>y)) continue;
            if(a->p[1]>b->p[1]) { const SwVertex *v=a; a=b; b=v; }
            double t=(y-a->p[1])/((double)b->p[1]-a->p[1]);
            assert(n<2 && t>=0 && t<=1);
            side[n++]=(Point){1000*((1-t)*a->p[0]+t*b->p[0]),
                              -1000*((1-t)*a->delta[2]+t*b->delta[2])};
        }
        if(!n) continue;
        assert(n==2 && count<MAXSEG);
        int i=side[1].x<side[0].x;
        if(side[0].x!=side[1].x) line[count++]=(Segment){side[i],side[1-i]};
    }
    return count;
}

/* A point x,h projects to q=x-h*tan(theta) on the original wall.
   Cull back faces, use half-open spans, and choose the closest hit, i.e.
   the largest height. Two front hits mean one hides another on that ray. */
static int cast(int n,double left,double width,double slope,int flat) {
    double step=width/RAYS;
    memset(faces,0,sizeof faces);
    for(int i=0;i<n;i++) {
        Point a=line[i].a,b=line[i].b;
        if(flat) a.h=b.h=0;
        double lo=(a.x-slope*a.h-left)/step-.5,hi=(b.x-slope*b.h-left)/step-.5;
        if(!(hi>lo)) continue;
        int first=(int)ceil(lo),end=(int)ceil(hi);
        if(first<0) first=0;
        if(end>RAYS) end=RAYS;
        for(int j=first;j<end;j++) {
            double h=a.h+(b.h-a.h)*((j-lo)/(hi-lo));
            if(!faces[j]++ || h>hit[j]) hit[j]=h;
        }
    }
    int hidden=0;
    for(int i=0;i<RAYS;i++) {
        assert(faces[i]>0 && isfinite(hit[i]));
        if(flat) assert(faces[i]==1 && hit[i]==0);
        hidden+=faces[i]>1;
    }
    return hidden;
}
static void check_occlusion(void) {
    /* A triangular ridge hides precisely 1/8 of this test plane at 45 deg.
       The nearer flank at q=.75 is 1.35 mm high, not the flat floor. */
    for(int i=0;i<4;i++) line[i]=(Segment){{i,i==2?1.5:0},{i+1,i==1?1.5:0}};
    for(int sign=-1;sign<=1;sign+=2) {
        assert(cast(4,0,4,sign,1)==0);
        assert(cast(4,0,4,sign,0)==RAYS/8);
        int j=3*RAYS/16;
        if(sign<0) j=RAYS-1-j;
        assert(faces[j]==2 && fabs(hit[j]-1.35)<.001);
    }
}
typedef struct {
    unsigned n,over1,bins[BINS];
    double sum,peak;
} Stats;
static void add(Stats *s,double value) {
    assert(value>=0 && value<16);
    s->bins[(int)lround(value*1000)]++;
    s->n++; s->sum+=value; s->over1+=value>1;
    if(value>s->peak) s->peak=value;
}
static double p99(const Stats *s) {
    unsigned rank=(s->n*99+99)/100;
    for(int i=0;i<BINS;i++) {
        if(s->bins[i]>=rank) return i*.001;
        rank-=s->bins[i];
    }
    abort();
}
static void sweep(int sign,int mm,int vertical,int trim,int raw) {
    static Stats shift,motion;
    memset(&shift,0,sizeof shift); memset(&motion,0,sizeof motion);
    double left=plan.lo[0]*1000.,width=plan.hi[0]*1000.-left;
    const double deg=acos(-1.)/180.;
    unsigned center=0,occ=0;
    for(int row=0;row<LINES;row++) {
        double y=plan.lo[1]+(row+.431)/LINES*((double)plan.hi[1]-plan.lo[1]);
        int n=section(y);
        assert(n>0 && cast(n,left,width,sign*tan(70*deg),1)==0);
        for(int i=0;i<=STEPS;i++) {
            double slope=sign*tan((66+.25*i)*deg);
            unsigned hidden=cast(n,left,width,slope,0);
            occ+=hidden;
            if(i==STEPS/2) center+=hidden;
            for(int j=0;j<RAYS;j++) {
                assert(hit[j]>=0 && hit[j]<=mm+.0001);
                double dx=hit[j]*slope; /* x minus flat ray intersection q */
                if(i==STEPS/2) add(&shift,fabs(dx));
                if(i) add(&motion,fabs(dx-prev[j]));
                prev[j]=dx;
            }
        }
    }
    assert(shift.n==LINES*RAYS && motion.n==LINES*RAYS*STEPS && shift.sum>0 && motion.sum>0);
    assert(!occ && motion.over1==0 && motion.peak<(raw?1.:trim?.4:.5));
    assert(shift.sum/shift.n>mm*(trim?.29:.40) && shift.over1>shift.n/4);
    printf("{\"direction\":\"%c\",\"raw_control\":%d,\"mm\":%d,\"angle_deg\":%d,\"faces\":%u,\"triangles\":%d,\"rays\":%u,"
           "\"flat_shift_mm\":0,\"flat_occluded\":0,\"occluded\":%u,"
           "\"wall_mean_mm\":%.6f,\"wall_p99_mm\":%.3f,\"wall_peak_mm\":%.6f,"
           "\"wall_over_1mm\":%u,\"projected_mean_mm\":%.6f,\"from_deg\":%d,\"to_deg\":%d,\"steps\":%d,"
           "\"path_occluded\":%u,\"changes\":%u,\"step_mean_mm\":%.6f,"
           "\"step_p99_mm\":%.3f,\"step_peak_mm\":%.6f,\"over_1mm\":%u}\n",
           vertical?'V':'U',raw,mm,70*sign,mesh.faces,plan.indices/3,shift.n,center,
           shift.sum/shift.n,p99(&shift),shift.peak,shift.over1,cos(70*deg)*shift.sum/shift.n,
           sign*66,sign*74,STEPS,occ,motion.n,motion.sum/motion.n,p99(&motion),
           motion.peak,motion.over1);
}
static void study(const char *dir,int mm,int trim,int color,int raw) {
    unsigned key=trim?0xc28cbda0u:0x5df42f6cu;
    int kind=swClass(trim?0xa1afe833u:0xa6ad4fdbu,key);
    assert(kind>=0 && swMat[kind].form==SW_CORNICE && swMat[kind].height==.004f);
    if(raw) raw_map(dir,key); else load(dir,key);
    if(!trim) chart(23,12); /* 552 faces. Keep all four outer edges intact. */
    else if(color) chart(9,7);
    else chart(19,4);
    assert(mesh.faces==(!trim?552u:color?126u:152u) && !plan.courses && !plan.trim && !plan.panels);
    assert(swDist2(&plan,mesh.v[0].p)==0);
    swPrepareTilt(&mesh,&plan,gradient);
    for(int i=0;i<(int)mesh.faces;i++)
        assert(swFace(&mesh,&plan,map,i,mm*.001f,vertices+plan.vpf*i,indices+plan.ipf*i)==0);
    for(int i=0;i<plan.vertices;i++)
        assert(!vertices[i].delta[0] && !vertices[i].delta[1]);
    for(int i=0;i<plan.indices;i++) assert(indices[i]<plan.vertices);
    sweep(-1,mm,0,trim,raw); sweep(1,mm,0,trim,raw);
    if(trim) {
        /* Reuse the horizontal ray caster along the second chart axis. */
        for(int i=0;i<plan.vertices;i++){
            float *p=vertices[i].p, x=p[0]; p[0]=p[1]; p[1]=x;
        }
        float l=plan.lo[0],h=plan.hi[0];
        plan.lo[0]=plan.lo[1]; plan.hi[0]=plan.hi[1];
        plan.lo[1]=l; plan.hi[1]=h;
        sweep(-1,mm,1,1,raw); sweep(1,mm,1,1,raw);
    }
}
int main(int argc,char **argv) {
    int trim=argc==4 && !strcmp(argv[3],"rtrim");
    if((argc!=3 && !trim) || (strcmp(argv[2],"3") && strcmp(argv[2],"4"))) return 64;
    int mm=argv[2][0]-'0';
    check_occlusion();
    if(!trim) study(argv[1],mm,0,0,0);
    else for(int color=0;color<=1;color++) {
        study(argv[1],mm,1,color,1);
        study(argv[1],mm,1,color,0);
    }
    return 0;
}
