/* Compile twice. Each real wfBuild must agree bit-for-bit with the copy
   exposing source indices and pre-quantization ellipse parameters. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "waft_math.h"

typedef struct { int id; float cx,cy,radius,rx,ry,xx,xy,yy; } Point;
typedef struct { float color[8]; Point point[wfQuads]; WfVertex v[6*wfQuads]; } Batch;
static Point points[wfQuads];
#include "trace.inc"

#ifdef CONTROL
#define SAMPLE control
#else
#define SAMPLE actual
int control(Batch *,int,int,int,float,unsigned);
#endif

int SAMPLE(Batch *out,int fire,int w,int h,float depth,unsigned ms) {
    WfView view={{1,0,0,0,0,1,0,1,0},.8f,.45f,1.f/w,1.f/h};
    float eye[]={2,6-depth,1};
    WfSource p={{.18f,-.2f,depth},{1,fire?.48f:.61f,fire?.17f:.24f},
                fire?1.06f:.82f,wfNight(.9f,0,0),0,0,fire,{0},0};
    WfSource rank[wfMax+1]={0};
    wfWorld(&p,&view,eye);
    assert(wfOffer(rank,&view,p,NULL,0));
    unsigned age[wfMax];
    float gain[wfMax];
    wfEnvelope(rank,NULL,0,NULL,16,age,gain);
    assert(gain[0]==1);
    int n=wfBuild(&view,rank,0,ms,out->v,out->color);
    WfVertex trace[6*wfQuads];
    float c[8];
    assert(n>0 && n<=6*wfQuads && n%6==0);
    assert(wfTrace(&view,rank,0,ms,trace,c)==n);
    assert(!memcmp(c,out->color,sizeof c) && !memcmp(trace,out->v,n*sizeof *trace));
    memcpy(out->point,points,(n/6)*sizeof *points);
    return n/6;
}

#ifndef CONTROL
typedef struct {
    int count,changed,partial,stretched;
    double area[2],energy[2],peak_area_ratio,err;
} Stats;
static Stats stats[3]; /* smoke, round motes, elongated hot embers */
static double max_center,max_aspect,max_vertex_energy;

/* Ellipse transform maps the unit disk to screen pixels. For open depth
   the shader's radial falloff has disk mean (1/3+1/4)/2 = 7/24. This is
   continuous pre-blend energy, not a count of illuminated pixels. */
static double area(Point p,int w,int h) {
    return 3.141592653589793*(p.rx*w*.5)*(p.ry*h*.5)*
           ((double)p.xx*p.yy-(double)p.xy*p.xy);
}

typedef struct { double a,b,c,d,area,aspect,x,y; } Shape;
static Shape measured(const WfVertex *v,int w,int h) {
    Shape s={0};
    s.a=((double)v[1].x-v[0].x)*w*.25;
    s.b=((double)v[0].x-v[2].x)*w*.25;
    s.c=((double)v[1].y-v[0].y)*h*.25;
    s.d=((double)v[0].y-v[2].y)*h*.25;
    s.x=((double)v[1].x+v[2].x)*w*.25;
    s.y=((double)v[1].y+v[2].y)*h*.25;
    double det=s.a*s.d-s.b*s.c;
    assert(det>0);
    s.area=3.141592653589793*det;
    /* Squared largest singular value divided by determinant. */
    double trace=s.a*s.a+s.b*s.b+s.c*s.c+s.d*s.d;
    s.aspect=(trace+sqrt(fmax(0,trace*trace-4*det*det)))/(2*det);
    return s;
}

static void pair(const Batch *a,const Batch *b,int i,int w,int h,int fire) {
    Point p=a->point[i],q=b->point[i];
    const WfVertex *v=a->v+6*i,*u=b->v+6*i;
    assert(p.id==q.id && p.cx==q.cx && p.cy==q.cy && p.radius==q.radius);
    assert(p.xx==q.xx && p.xy==q.xy && p.yy==q.yy);
    int kind=p.id<wfHaze ? 0 : fire && (p.id-wfHaze)%3==0 ? 2 : 1;
    Stats *s=stats+kind;
    float before=fabsf(v->power),after=fabsf(u->power);
    assert(before>.0005f && after>0 && after<=before);
    assert((v->power<0)==(kind==2) && (u->power<0)==(kind==2));
    /* Heat mixes the ember palette only while unsaturated. */
    assert(wfClip(-128*v->power)==wfClip(-128*u->power));
    float spread=1;
    if(kind && p.radius<POINT_BASE && before>.012f)
        spread+=wfSmooth((before-.012f)*25)*(POINT_BASE/p.radius-1);
    assert(q.rx==p.rx*spread && q.ry==p.ry*spread);
    assert(after==before/(spread*spread));
    for(int k=0;k<6;k++){
        assert(v[k].z==u[k].z && v[k].u==u[k].u && v[k].v==u[k].v);
        assert(v[k].power==v->power && u[k].power==u->power);
        /* No viewport clipping in this fixture. */
        assert(fabsf(u[k].x)<1 && fabsf(u[k].y)<1);
    }
    Shape x=measured(v,w,h),y=measured(u,w,h);
    double center=hypot(x.x-y.x,x.y-y.y);
    max_center=fmax(max_center,center);
    max_aspect=fmax(max_aspect,fabs(y.aspect-x.aspect));
    assert(center<.0002 && fabs(y.aspect-x.aspect)<.0002 && y.aspect<2.8002);
    assert(fabs(y.a-spread*x.a)<.0002 && fabs(y.d-spread*x.d)<.0002);
    assert(fabs(y.b-spread*x.b)<.0002 && fabs(y.c-spread*x.c)<.0002);
    double old=area(p,w,h),now=area(q,w,h),ratio=now/old;
    assert(old>0 && ratio>=1 && fabs(ratio-(double)spread*spread)<.000001);
    assert(fabs(x.area/old-1)<.0002 && fabs(y.area/now-1)<.0002);
    double error=fabs(now*after/(old*before)-1);
    double raster=fabs(y.area*after/(x.area*before)-1);
    assert(error<.000001 && raster<.0002);
    max_vertex_energy=fmax(max_vertex_energy,raster);
    s->count++;
    s->area[0]+=old; s->area[1]+=now;
    s->energy[0]+=old*before*(7./24); s->energy[1]+=now*after*(7./24);
    s->err=fmax(s->err,error); s->peak_area_ratio=fmax(s->peak_area_ratio,ratio);
    if(spread==1) assert(!memcmp(v,u,6*sizeof *v));
    if(y.area>x.area*1.0001 && after<before){
        s->changed++;
        s->partial+=before<.052f;
        s->stretched+=x.aspect>1.1;
    }
}

int main(void) {
    const int heights[]={720,1080,1440,2160};
    const float depths[]={3.5f,5,7,10,14,18};
    const unsigned times[]={0,16,33,241,509,1201,3059,8481,33013,71021,131070,131071};
    int cases=0,culled=0;
    for(int fire=0;fire<=1;fire++)
    for(size_t j=0;j<sizeof heights/sizeof *heights;j++)
    for(size_t d=0;d<sizeof depths/sizeof *depths;d++)
    for(size_t t=0;t<sizeof times/sizeof *times;t++){
        int h=heights[j],w=h*16/9;
        Batch a,b;
        int n=control(&a,fire,w,h,depths[d],times[t]);
        assert(n==actual(&b,fire,w,h,depths[d],times[t]));
        assert(!memcmp(a.color,b.color,sizeof a.color));
        for(int i=0;i<n;i++) pair(&a,&b,i,w,h,fire);
        cases++; culled+=wfQuads-n;
    }
    assert(culled>0 && stats[0].count && !stats[0].changed);
    assert(stats[1].changed && stats[2].changed && stats[2].partial && stats[2].stretched);
    printf("{\"footprint\":%.5g,\"cases\":%d,\"culled_each\":%d,\"cull_differences\":0,"
           "\"max_center_px\":%.8g,\"max_aspect_delta\":%.8g,\"max_vertex_energy_rel\":%.8g",
           POINT_BASE,cases,culled,max_center,max_aspect,max_vertex_energy);
    const char *names[]={"haze","dust","embers"};
    for(int i=0;i<3;i++){
        Stats s=stats[i];
        assert(fabs(s.energy[1]/s.energy[0]-1)<.000001);
        printf(",\"%s\":{\"emitted\":%d,\"changed\":%d,\"partial\":%d,\"stretched_changed\":%d,"
               "\"area_px2\":[%.10g,%.10g],\"max_area_ratio\":%.8g,"
               "\"energy\":[%.12g,%.12g],\"max_energy_rel\":%.8g}",
               names[i],s.count,s.changed,s.partial,s.stretched,s.area[0],s.area[1],
               s.peak_area_ratio,s.energy[0],s.energy[1],s.err);
    }
    puts("}");
    return 0;
}
#endif
