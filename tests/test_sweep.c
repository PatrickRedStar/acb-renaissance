/* Synthetic visible particles only. Coordinates below are in screen pixels. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../next/light/waft_math.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include "../next/light/wf_sweep.h"

static const WfView view = {.wx=1.f/1920, .hy=1.f/1080};
static const WfSource sources[2] = {{.fire=1}, {.fire=1, .world={2,0,0}}};

static void quad(WfVertex *v,float x,float y,float power) {
    static const int tile[6][2]={{-1,1},{1,1},{-1,-1},{-1,-1},{1,1},{1,-1}};
    for(int i=0;i<6;i++) {
        float u=tile[i][0], t=tile[i][1];
        v[i]=(WfVertex){2*view.wx*(x+2*u),2*view.hy*(y+3*t),4,power,u,t};
    }
}

static double energy(const WfVertex *v) {
    double sum=0;
    for(int i=0;i<6;i+=3) {
        const WfVertex *q=v+i;
        double ax=(q[1].x-q->x)/view.wx, ay=(q[1].y-q->y)/view.hy;
        double bx=(q[2].x-q->x)/view.wx, by=(q[2].y-q->y)/view.hy;
        sum+=fabs(ax*by-ay*bx)*q->power/8;
    }
    return sum;
}

static void verify(const WfVertex *v,float x,float y,float power,float dx,float dy) {
    WfVertex before[6];
    quad(before,x,y,power);
    double ratio=power/v->power;
    assert(isfinite(ratio) && ratio>1);
    assert(fabs(energy(before)-energy(v))<fabs(energy(before))*1e-4);
    double sx=0,sy=0;
    for(int i=0;i<6;i++) {
        assert(v[i].z==before[i].z && v[i].u==before[i].u && v[i].v==before[i].v);
        assert(v[i].power==v[0].power);
        double a=v[i].x/(2*view.wx)-x, b=v[i].y/(2*view.hy)-y;
        double u=2*v[i].u,t=3*v[i].v;
        assert(fabs((a-u)*dy-(b-t)*dx)<1e-3);
        assert(fabs(a*dx+b*dy-ratio*(u*dx+t*dy))<1e-3);
        sx+=a; sy+=b;
    }
    assert(fabs(sx)+fabs(sy)<1e-4);
}

static void gates(unsigned dt,unsigned char id,float power,float dx,float dz,int expect) {
    WfExposure e={0};
    WfVertex v[6],copy[6];
    wfSweepOpen(&e,NULL,0,16);
    quad(v,0,0,.1f);
    assert(!wfSweepQuads(&e,0,sources,&view,v,6,&id));
    wfSweepOpen(&e,sources,1,dt);
    quad(v,dx,0,power);
    for(int i=0;i<6;i++) v[i].z+=dz;
    memcpy(copy,v,sizeof v);
    assert(wfSweepQuads(&e,0,sources,&view,v,6,&id)==expect);
    if(expect) verify(v,dx,0,power,dx,0);
    else assert(!memcmp(copy,v,sizeof v));
}

int main(void) {
    WfExposure e={0};
    WfVertex v[12];
    const unsigned char ids[]={wfHaze,wfQuads-1};
    wfSweepOpen(&e,NULL,0,16);
    quad(v,-80,0,-.1f);
    quad(v+6,10,20,-.1f);
    assert(!wfSweepQuads(&e,0,sources,&view,v,12,ids));
    quad(v,-70,0,-.1f);
    assert(!wfSweepQuads(&e,1,sources+1,&view,v,6,ids+1));
    /* Reverse lamp order. The first particle of lamp A is now culled. */
    wfSweepOpen(&e,sources,2,16);
    quad(v,-70,-8,-.1f);
    assert(wfSweepQuads(&e,0,sources+1,&view,v,6,ids+1)==1);
    verify(v,-70,-8,-.1f,0,-8);
    quad(v,16,12,-.1f);
    assert(wfSweepQuads(&e,1,sources,&view,v,6,ids+1)==1);
    verify(v,16,12,-.1f,6,-8);
    assert(!wfSweepQuads(&e,2,sources,&view,v,6,ids+1)); /* already used */

    WfSource reversed[]={sources[1],sources[0]};
    wfSweepOpen(&e,reversed,2,16);
    assert(!wfSweepQuads(&e,0,sources,&view,NULL,0,NULL));
    wfSweepOpen(&e,sources,1,16);
    quad(v,20,12,-.1f);
    assert(!wfSweepQuads(&e,0,sources,&view,v,6,ids+1)); /* missing last frame */
    wfSweepOpen(&e,sources,1,16);
    quad(v,23,12,-.1f);
    assert(wfSweepQuads(&e,0,sources,&view,v,6,ids+1)==1);

    gates(3,wfHaze,.1f,7,0,1);
    gates(50,wfHaze,.1f,7,0,1);
    gates(2,wfHaze,.1f,7,0,0);
    gates(51,wfHaze,.1f,7,0,0);
    gates(16,wfHaze-1,.1f,7,0,0);
    gates(16,wfQuads,.1f,7,0,0);
    gates(16,wfHaze,.002f,7,0,0);
    gates(16,wfHaze,-.1f,7,0,0);
    gates(16,wfHaze,.1f,0,0,0);
    gates(16,wfHaze,.1f,60,0,0);
    gates(16,wfHaze,.1f,7,1,0);
    puts("sweep: direction, centre, energy, UV, depth, keys, history and gates OK");
    return 0;
}
