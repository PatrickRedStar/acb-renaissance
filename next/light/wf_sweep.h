/* Optional exposure compensation for moving, bright motes. Include after
   waft_math.h. One small history per renderer, never a texture readback.
   Keys refer to the original procedural particles, not their culled slots. */
#ifndef WF_SWEEP_H
#define WF_SWEEP_H
typedef struct { float x,y,z,p; } WfCentre;
typedef struct { WfCentre point[wfQuads]; } WfTrace;
typedef struct {
    WfTrace trace[2][wfMax];
    WfSource source[wfMax];
    unsigned used,side;
    int previous;
} WfExposure;

static void wfSweepOpen(WfExposure *e,const WfSource *last,int n,unsigned dt) {
    e->side^=1u;
    e->used=0;
    e->previous=dt>=3 && dt<=50 && n>0 && n<=wfMax ? n:0;
    for(int i=0;i<e->previous;i++) e->source[i]=last[i];
}

/* Extend the footprint only along the screen velocity. The determinant
   of I + k*d*d' is 1 + k*dot(d,d). Divide intensity by that exact ratio.
   Long streaks already have some exposure compensation from wfBuild.
   A discontinuity in power, depth, time, identity or motion never creates
   a trail across the screen. No previous positions are rendered. */
static int wfSweepOne(WfVertex *v,WfCentre p,WfCentre old,const WfView *view) {
    if(!(p.p*old.p>0 && wfAbs(p.p)>.008f && wfAbs(old.z-p.z)<.45f)) return 0;
    float dx=.5f*(p.x-old.x)/view->wx,dy=.5f*(p.y-old.y)/view->hy;
    float len=dx*dx+dy*dy;
    if(!(len>.01f && len<1600.f)) return 0;
    float ax=.25f*(v[1].x-v[0].x)/view->wx,ay=.25f*(v[1].y-v[0].y)/view->hy;
    float bx=.25f*(v[0].x-v[2].x)/view->wx,by=.25f*(v[0].y-v[2].y)/view->hy;
    float a=dx*ax+dy*ay,b=dx*bx+dy*by;
    float r2=(a*a+b*b)/len;
    if(!(r2>=1 && r2<100)) return 0;
    float blend=wfSmooth((wfAbs(p.p)-.008f)*32.f)*wfSmooth((1600.f-len)/900.f);
    float extra=.78f*blend*len/(len+3.4f*r2);
    if(!(extra>.001f)) return 0;
    float k=extra/len, inv=1.f/(1.f+extra);
    for(int j=0;j<6;j++){
        float along=k*(dx*(v[j].x-p.x)/view->wx + dy*(v[j].y-p.y)/view->hy);
        v[j].x+=along*dx*view->wx;
        v[j].y+=along*dy*view->hy;
        v[j].power*=inv;
    }
    return 1;
}

static int wfSweepQuads(WfExposure *e,int slot,const WfSource *s,const WfView *view,
                        WfVertex *v,int count,const unsigned char *ids) {
    if(slot<0 || slot>=wfMax || count<0 || count>6*wfQuads || count%6 ||
       !(view->wx>0 && view->hy>0)) return 0;
    WfTrace *next=&e->trace[e->side][slot];
    for(int i=0;i<wfQuads;i++) next->point[i].p=0;
    int prior=wfMatch(s,e->source,e->previous,e->used),changed=0;
    if(prior>=0) e->used|=1u<<prior;
    for(int j=0;j<count;j+=6){
        int id=ids[j/6];
        if(id<wfHaze || id>=wfQuads) continue;
        WfVertex *q=v+j;
        WfCentre p={.5f*(q[1].x+q[2].x),.5f*(q[1].y+q[2].y),q[0].z,q[0].power};
        next->point[id]=p;
        if(prior>=0) changed+=wfSweepOne(q,p,e->trace[e->side^1u][prior].point[id],view);
    }
    return changed;
}
#endif
