/* Analytic motion. Only source selection and gain use short history.
   Camera space has +Z forward. World space has +Z up. */
#ifndef WAFT_AMOUNT
#define WAFT_AMOUNT 1.0f
#endif
enum { wfMax = 3, wfHaze = 7, wfDust = 30, wfQuads = wfHaze + wfDust };
typedef struct { float xyz[3], rgb[3], size, gain, score, phase; int fire; float world[3],priority; } WfSource;
typedef struct { float x,y,z,power,u,v; } WfVertex;
typedef struct { float m[9], tx,ty, wx,hy; } WfView;

static float wfAbs(float x) { return x < 0 ? -x : x; }
static float wfClip(float x) { return x > 0 ? (x < 1 ? x : 1) : 0; }
static float wfSmooth(float x) { x=wfClip(x); return x*x*(3-2*x); }
static float wfFrac(float x) { return x-(float)(int)x; } /* positive arguments only */
static float wfWave(float t) {
    float x=4*wfFrac(t)-2;
    return x*(2-wfAbs(x));
}
static float wfSeed(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
    x *= 0x846ca68bu; x ^= x >> 16;
    return (x & 65535u)*(1.f/65536);
}

/* A recently observed main sky prevents a missing sun query from
   turning midday into night. Ease back to the indoor lamp signal when
   leaving the sky behind. The reflected sky is never an input. */
static float wfNight(float night,int age,float tod) {
    if(age<0 || age>36 || !(tod>=0 && tod<=1)) return night;
    float hr=tod*24;
    float day=wfSmooth((hr-5.6f)/2.6f)*(1-wfSmooth((hr-18.6f)/3.f));
    return night*(1-day*(1-wfSmooth((age-2.f)/34.f)));
}
static float wfPhase(const float *w) {
    float q=w[0]*.183f+w[1]*.207f+w[2]*.115f;
    if(!(q>-1.e6f && q<1.e6f)) return 0;
    /* Use signed phase so opposite sides of a street do not mirror. */
    float f=q-(float)(int)q;
    return f<0 ? 1.f+f:f;
}
static void wfWorld(WfSource *p,const WfView *v,const float *eye) {
    for(int j=0;j<3;j++)
        p->world[j]=eye[j]+v->m[j]*p->xyz[0]+v->m[j+3]*p->xyz[1]+v->m[j+6]*p->xyz[2];
    p->phase=wfPhase(p->world);
}
static int wfStronger(const WfSource *a,const WfSource *b) {
    if(a->priority!=b->priority) return a->priority>b->priority;
    if(a->fire!=b->fire) return a->fire>b->fire;
    for(int j=0;j<3;j++) if(a->world[j]!=b->world[j]) return a->world[j]<b->world[j];
    return 0;
}
/* Matches use the same world-space radius as the priority bonus. Gain
   history goes to the nearest match, never to another type or draw index. */
static int wfMatch(const WfSource *p,const WfSource *previous,int n,unsigned used) {
    float best=.09f;
    int match=-1;
    for(int i=0;i<n;i++) if(p->fire==previous[i].fire && !(used&(1u<<i))) {
        float d2=0;
        for(int j=0;j<3;j++) {
            float t=p->world[j]-previous[i].world[j]; d2+=t*t;
        }
        if(d2<best) { best=d2; match=i; }
    }
    return match;
}
#define WF_BONUS 1.12f
static int wfOffer(WfSource *rank,const WfView *v,WfSource p,const WfSource *previous,int n) {
    float z=p.xyz[2];
    if (!(p.gain>.001f && z>1.65f && z<19.f && p.size>0 && p.size<4 &&
          wfAbs(p.xyz[0])<z*v->tx && wfAbs(p.xyz[1])<z*v->ty)) return 0;
    float x=wfAbs(p.xyz[0]/(z*v->tx)), y=wfAbs(p.xyz[1]/(z*v->ty));
    p.gain *= wfSmooth((z-1.65f)*.7f)*wfSmooth((19-z)*.15f)
              * wfSmooth((1-x)*9)*wfSmooth((1-y)*9);
    if (!(p.gain>.001f)) return 0;
    p.score=p.gain*(1-.18f*(x*x+y*y))/(z+2);
    /* A small advantage only in the ranking. The fade in wfBuild still
       compares unmodified scores, including at a four-way tie. */
    p.priority=p.score;
    if(wfMatch(&p,previous,n,0)>=0) p.priority*=WF_BONUS;
    for (int i=0;i<=wfMax;i++) if (wfStronger(&p,rank+i)) {
        for (int j=wfMax;j>i;j--) rank[j]=rank[j-1];
        rank[i]=p;
        break;
    }
    return 1;
}

/* Preserve the selected set. When a challenger is already brighter, let
   the weakest incumbent fade over its remaining priority advantage. Fade
   in an actual replacement for 100 ms. Never submit the lost source again.
   The small floor keeps a just-visible incumbent eligible for its bonus. */
enum { wfRise=100 };
static void wfEnvelope(const WfSource *rank,const WfSource *last,int n,
                       const unsigned *oldAge,unsigned dt,unsigned *age,float *gain) {
    for(int i=0;i<wfMax;i++) { age[i]=wfRise; gain[i]=1; }
    const WfSource *cut=rank+wfMax,*weak=cut-1;
    if(n!=wfMax || !(cut->score>0)) return;
    if(rank[0].score==cut->score && rank[1].score==cut->score && weak->score==cut->score) return;
    int match[wfMax],retained=0;
    unsigned used=0;
    for(int i=0;i<wfMax;i++) {
        match[i]=wfMatch(rank+i,last,n,used);
        if(match[i]>=0) { used|=1u<<match[i]; retained++; }
    }
    if(retained<wfMax-1) return;
    int displaced=wfMatch(cut,last,n,used)>=0;
    for(int i=0;i<wfMax;i++) {
        if(match[i]<0) {
            if(displaced) age[i]=0;
        } else {
            unsigned elapsed=oldAge[match[i]]+dt;
            if(elapsed<wfRise) age[i]=elapsed;
        }
        gain[i]=(1+63*(age[i]*(1.f/wfRise)))*(1.f/64);
    }
    if(retained==wfMax && cut->score>weak->score) {
        float margin=(cut->score-weak->score)/((WF_BONUS-1)*weak->score);
        gain[wfMax-1]*=1-(63.f/64)*wfSmooth(margin);
    }
}

static int wfBuild(const WfView *v,const WfSource *p,float cut,unsigned ms,
                   WfVertex *out,float *constant) {
    float z=p->xyz[2], strength=wfClip(WAFT_AMOUNT*.5f)*2*p->gain;
    /* Equal scores must never turn off all sources. */
    if (cut>0) strength *= .42f+.58f*wfSmooth((p->score-cut)*4/cut);
    if (!(strength>.001f && z>1.65f && z<19.f)) return 0;
    constant[0]=.5f+.5f*p->xyz[0]/(z*v->tx);
    constant[1]=.5f-.5f*p->xyz[1]/(z*v->ty);
    float probe=.05f+.045f*p->size;
    constant[2]=.5f*probe/(z*v->tx); constant[3]=.5f*probe/(z*v->ty);
    for (int i=0;i<3;i++) constant[4+i]=wfClip(p->rgb[i])*strength;
    constant[7]=z;
    /* All rates are integral cycles per 131.072 s, including the slow
       horizontal drift, so wrapping the integer clock does not jump. */
    float tick=(ms&131071u)/131072.f;
    int vertices=0;
    for (int i=0;i<wfQuads;i++) {
        int mist=i<wfHaze;
        int ember=p->fire && !mist && (i-wfHaze)%3==0;
        unsigned k=i*17u+(p->fire?731u:59u);
        float u=wfSeed(k), a=wfSeed(k+1), b=wfSeed(k+2);
        float phase=p->phase+u;
        int rate=(p->fire?48:13)+(int)(a*(p->fire?30:15));
        if(ember) rate=81+(int)(a*66);
        float life=wfFrac(phase+tick*rate);
        float fade=wfSmooth(life*5)*wfSmooth((1-life)*3.2f);
        float drift=wfWave(tick*19+phase), curl=wfWave(tick*27+phase+.25f);
        float lateral=(mist?.16f:.79f)*p->size*(.32f+.68f*b);
        float wx=lateral*wfWave(tick*9+a)+(.04f+.13f*life)*drift;
        float wy=lateral*wfWave(tick*9+a+.25f)+(.03f+.08f*life)*curl;
        float wz=p->fire ? (.02f+1.00f*life)*p->size :
                 (.24f-1.43f*life)*p->size;
        if (!mist) wz+=.4f*(u-.5f);
        float vx=0,vy=0,vz=0;
        if(ember) {
            /* Rise with the hot column and slow down with height.
               The derivative is in world units/second and does not
               include motion of the viewer. */
            float ax=.68f*(a-.5f),ay=.60f*(b-.5f);
            float wind=.15f*wfWave(tick*9+p->phase);
            float slope=1.84f-1.24f*life;
            wx=p->size*(ax*life+wind*life*life);
            wy=p->size*(ay*life+.073f*life*life);
            wz=p->size*(.025f+life*(1.84f-.62f*life));
            float speed=p->size*(rate/131.072f);
            float q=4*wfFrac(tick*9+p->phase)-2;
            float driftRate=.15f*(8-8*wfAbs(q))*(9.f/131.072f);
            vx=speed*(ax+2*wind*life)+p->size*life*life*driftRate;
            vy=speed*(ay+.146f*life);
            vz=speed*slope;
        }
        float x=p->xyz[0]+wx*v->m[0]+wy*v->m[1]+wz*v->m[2];
        float y=p->xyz[1]+wx*v->m[3]+wy*v->m[4]+wz*v->m[5];
        float d=p->xyz[2]+wx*v->m[6]+wy*v->m[7]+wz*v->m[8];
        if (!(d>.65f && d<23)) continue;
        float pp=.5f/(v->hy*v->ty*d);
        float radius, power;
        if (mist) {
            radius=pp*(.115f+.18f*life)*p->size;
            float cap=.034f/v->hy;
            if (radius>cap) radius=cap;
            power=(p->fire?.062f:.042f)*fade*(1-.48f*life);
        } else {
            radius=pp*(ember?.0045f+.004f*b:.004f+.009f*b);
            float base=1.75f;
            power=(.13f+.24f*a)*fade*(.76f+.24f*wfWave(tick*43+u));
            if (radius<base) { power*=radius*radius/(base*base); radius=base; }
            if (radius>4) radius=4;
        }
        float cx=x/(v->tx*d)-v->wx, cy=y/(v->ty*d)+v->hy;
        float rx=radius*2*v->wx, ry=radius*2*v->hy;
        float xx=1,xy=0,yy=1;
        if(ember){
            /* Rank-one stretch in screen pixels. Perspective-correct
               direction, bounded 2.8:1 aspect and finite at zero speed. */
            float dz=vx*v->m[6]+vy*v->m[7]+vz*v->m[8];
            float dx=vx*v->m[0]+vy*v->m[1]+vz*v->m[2]-x*dz/d;
            float dy=vx*v->m[3]+vy*v->m[4]+vz*v->m[5]-y*dz/d;
            float sx=dx*(.006f/(v->wx*v->tx*d*radius)),sy=dy*(.012f*pp/radius);
            float norm=sx*sx+sy*sy, k=1.8f/(1+norm);
            xx+=k*sx*sx; xy=k*sx*sy; yy+=k*sy*sy;
            power*=1.16f/(1+k*norm);
        }
        if (!(wfAbs(cx)<1+rx*(xx+wfAbs(xy)) && wfAbs(cy)<1+ry*(yy+wfAbs(xy)) && power>.0005f)) continue;
        /* POINT_FILTER_BEGIN */
        /* Widen bright subpixel cores only after culling and streak shaping.
           Scale both axes equally and divide amplitude by the area ratio.
           A 1.75 px point at the cutoff still saturates the ember heat
           term after expansion. Faint dust and the haze are unchanged. */
        const float footprint=2.10f;
        if (!mist && radius<footprint && power>.012f) {
            float amount=wfSmooth((power-.012f)*25.f);
            float spread=1.f+amount*(footprint/radius-1.f);
            rx*=spread;
            ry*=spread;
            power/=spread*spread;
        }
        /* POINT_FILTER_END */
        static const signed char tile[6][2]={{-1,1},{1,1},{-1,-1},{-1,-1},{1,1},{1,-1}};
        for (int j=0;j<6;j++) {
            float s=tile[j][0], t=tile[j][1];
            WfVertex q={cx+rx*(xx*s+xy*t),cy+ry*(xy*s+yy*t),d,ember?-power:power,s,t};
            out[vertices++]=q;
        }
    }
    return vertices;
}
