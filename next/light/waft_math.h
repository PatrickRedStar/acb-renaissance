/* Analytic motion. No frame history or per-frame randomness.
   Camera space has +Z forward. World space has +Z up. */
#ifndef WAFT_AMOUNT
#define WAFT_AMOUNT 1.0f
#endif
enum { wfMax = 3, wfHaze = 7, wfDust = 30, wfQuads = wfHaze + wfDust };
typedef struct { float xyz[3], rgb[3], size, gain, score, phase; int fire; } WfSource;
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

/* Preserve a runner-up so a source at the draw limit fades before leaving
   the active set. This avoids switching equally bright lamps on and off. */
static void wfOffer(WfSource *rank, const WfView *v, WfSource p) {
    float z=p.xyz[2];
    if (!(p.gain>.001f && z>1.65f && z<19.f && p.size>0 && p.size<4 &&
          wfAbs(p.xyz[0])<z*v->tx && wfAbs(p.xyz[1])<z*v->ty)) return;
    float x=wfAbs(p.xyz[0]/(z*v->tx)), y=wfAbs(p.xyz[1]/(z*v->ty));
    p.gain *= wfSmooth((z-1.65f)*.7f)*wfSmooth((19-z)*.15f)
              * wfSmooth((1-x)*9)*wfSmooth((1-y)*9);
    if (!(p.gain>.001f)) return;
    p.score=p.gain*(1-.18f*(x*x+y*y))/(z+2);
    for (int i=0;i<=wfMax;i++) if (p.score>rank[i].score) {
        for (int j=wfMax;j>i;j--) rank[j]=rank[j-1];
        rank[i]=p;
        break;
    }
}

static int wfBuild(const WfView *v,const WfSource *p,float cut,unsigned ms,
                   WfVertex *out,float *constant) {
    float z=p->xyz[2], strength=wfClip(WAFT_AMOUNT*.5f)*2*p->gain;
    if (cut>0) strength *= wfSmooth((p->score-cut)*4/cut);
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
        unsigned k=i*17u+(p->fire?731u:59u);
        float u=wfSeed(k), a=wfSeed(k+1), b=wfSeed(k+2);
        float phase=p->phase+u;
        float life=wfFrac(phase+tick*((p->fire?48:13)+(int)(a*(p->fire?30:15))));
        float fade=wfSmooth(life*5)*wfSmooth((1-life)*3.2f);
        float drift=wfWave(tick*19+phase), curl=wfWave(tick*27+phase+.25f);
        float lateral=(mist?.16f:.79f)*p->size*(.32f+.68f*b);
        float wx=lateral*wfWave(tick*9+a)+(.04f+.13f*life)*drift;
        float wy=lateral*wfWave(tick*9+a+.25f)+(.03f+.08f*life)*curl;
        float wz=p->fire ? (.02f+1.00f*life)*p->size :
                 (.24f-1.43f*life)*p->size;
        if (!mist) wz+=.4f*(u-.5f);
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
            radius=pp*(.004f+.009f*b);
            float base=1.75f;
            power=(.13f+.24f*a)*fade*(.76f+.24f*wfWave(tick*43+u));
            if (radius<base) { power*=radius*radius/(base*base); radius=base; }
            if (radius>4) radius=4;
        }
        float cx=x/(v->tx*d)-v->wx, cy=y/(v->ty*d)+v->hy;
        float rx=radius*2*v->wx, ry=radius*2*v->hy;
        if (!(wfAbs(cx)<1+rx && wfAbs(cy)<1+ry && power>.0005f)) continue;
        static const signed char tile[6][2]={{-1,1},{1,1},{-1,-1},{-1,-1},{1,1},{1,-1}};
        for (int j=0;j<6;j++) {
            float s=tile[j][0], t=tile[j][1];
            WfVertex q={cx+rx*s,cy+ry*t,d,power,s,t};
            out[vertices++]=q;
        }
    }
    return vertices;
}
