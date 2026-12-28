#ifndef RP_ROAD_FADE_H
#define RP_ROAD_FADE_H

/* One zeroed state per ready mesh placement. Reset when its identity changes.
   Each distinct observed frame advances at most one step, even across wrap. */
typedef struct {
    unsigned frame, steps, seen;
    float weight;
} RpRoadFade;

static float rpRoadSmooth01(float t) {
    return t*t*(3.f-2.f*t);
}

static float rpRoadWeight(RpRoadFade *state,unsigned frame,float distance) {
    if(!state) return 0.f;
    int safe=distance>=0.f && distance<12.f; /* also rejects NaN and infinities */
    unsigned gap=frame-state->frame;
    /* A second valid pass cannot advance the ramp or change placement.
       An unsafe query always returns zero, even on a duplicate, without
       invalidating an earlier pass of that same frame. */
    if(state->seen && gap==0) return safe ? state->weight : 0.f;
    state->frame=frame;
    if(!safe || state->seen!=1 || gap>4) {
        state->seen=safe ? 1u : 2u;  /* resume from rest after an unsafe frame */
        state->steps=0;
        state->weight=0.f;
        return 0.f;
    }
    if(state->steps<32) state->steps++;
    float nearWeight=distance<=4.f ? 1.f : distance>=10.f ? 0.f :
                     rpRoadSmooth01((10.f-distance)/6.f);
    float goal=nearWeight*rpRoadSmooth01(state->steps*(1.f/32.f));
    /* Residual relief may decay between 10 and 12 after a camera jump.
       Hard safety cuts and long gaps take priority over the rate limit. */
    float previous=state->weight;
    if(goal>previous+.05f) goal=previous+.05f;
    if(goal<previous-.05f) goal=previous-.05f;
    state->weight=goal;
    return goal;
}
/* The placement still passed the full near and clip tests. If the
   surface already faded to native before the safety boundary, continuous
   observations there may preserve readiness, never non-zero geometry.
   A jump while raised or a missing placement still resets the history. */
static float rpRoadVisibleWeight(RpRoadFade *s,unsigned frame,float distance) {
    if(s && s->seen==1 && s->steps==32 && s->weight==0 && frame-s->frame<=4 &&
       distance>=12.f && distance<14.f) {
        s->frame=frame;
        return 0.f;
    }
    return rpRoadWeight(s,frame,distance);
}
#endif
