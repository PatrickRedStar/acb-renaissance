/* Indexed pavement and a strip of grass. No game assets or device. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../next/paving/rp_road.h"

enum { N=4, SIDE=N*SW_DIV+1 };
static SwInput src;
static RpRoad road;
static SwU8 map[SW_SIDE*SW_SIDE];
static RpRoadVertex dst[SW_NV];
static SwU16 idx[SW_NI];
static int first[SIDE*SIDE];

static void grid(int sign) {
    memset(&src,0,sizeof src);
    for(int y=0;y<=N;y++) for(int x=0;x<=N;x++) {
        SwVertex *v=&src.v[src.count++];
        v->p[0]=x*.25f; v->p[1]=y*.25f; v->p[3]=(float)sign;
        v->uv[0]=x/128.f; v->uv[1]=y/128.f; v->light=.6f;
        v->normal[0]=v->normal[1]=127; v->normal[2]=254;
        v->normal[3]=(SwU8)(2*x+y+(x==N?80:0));
        v->tangent[0]=254; v->tangent[1]=v->tangent[2]=127;
        v->tangent[3]=(SwU8)(255-13*x);
        for(int k=0;k<4;k++) v->color[k]=(SwU8)(50*k+3*x+5*y);
        if(x==N || y==N) continue;
        int a=y*(N+1)+x, b=a+1, c=a+N+1;
        SwU16 tri[]={a,b,c,b,c+1,c};
        memcpy(src.ix+3*src.faces,tri,sizeof tri);
        src.faces+=2;
    }
}
static int plan(float u,float v) { return rpRoadPlan(&src,&road,u,v,.75f,-.125f); }

static void verify(float amp,int sign) {
    grid(sign);
    assert(plan(1,1));
    const SwPlan *m=&road.mesh;
    const int d=m->div, span=N*d;
    assert(d>=2 && d<=SW_DIV && m->vertices<=SW_NV && m->indices<=SW_NI);
    memset(first,0,sizeof first);
    int raised=0, seams=0, joins=0, interior=0;
    for(int f=0;f<(int)src.faces;f++) {
        int base=f*m->vpf, flat=(f/2)%N==N-1;
        assert(!!road.flat[f]==flat);
        int n=rpRoadFace(&src,&road,map,f,amp,dst+base,idx+f*m->ipf);
        assert(n>=0 && n<=m->vpf && (!flat || !n));
        raised+=n;
        for(int j=base;j<base+m->vpf;j++) {
            const RpRoadVertex *v=dst+j;
            assert(isfinite(v->p[0]) && isfinite(v->p[1]));
            int u=(int)lroundf(v->p[0]*d*.5f), w=(int)lroundf(v->p[1]*d*.5f);
            assert(u>=0 && u<=span && w>=0 && w<=span);
            float x=(float)u/d, y=(float)w/d;
            assert(fabsf(v->p[0]-2*x)<2e-6f && fabsf(v->p[1]-2*y)<2e-6f);
            assert(v->p[3]==sign*32767.f && fabsf(v->light-.6f)<1e-6f);
            assert(fabsf(v->uv[0]-x/128)<1e-7f && fabsf(v->uv[1]-y/128)<1e-7f);
            float nw=2*x+y+80*fmaxf(0,x-(N-1));
            assert(fabsf(v->normal[3]-nw)<6e-5f && fabsf(v->tangent[3]-(255-13*x))<6e-5f);
            for(int k=0;k<4;k++) assert(fabsf(v->color[k]-(50*k+3*x+5*y)/255)<1e-6f);
            assert(v->p[2]>=0 && v->p[2]<=amp*8+1e-6f);
            if(!u || !w || w==span || u>=(N-1)*d) assert(v->p[2]==0);
            int *seen=first+w*SIDE+u;
            if(*seen) {
                assert(!memcmp(v,dst+*seen-1,sizeof *v));
                seams++;
                joins+=u==(N-1)*d;
                interior+=v->p[2]>0 && u<(N-1)*d;
            } else *seen=j+1;
        }
        for(int j=f*m->ipf;j<(f+1)*m->ipf;j++)
            assert(idx[j]>=base && idx[j]<base+m->vpf);
    }
    assert(seams==m->vertices-(span+1)*(span+1) && joins>=span+1);
    assert(amp>0 ? raised>0 && interior>0 : !raised && !interior);
}

int main(void) {
    (void)swFace; (void)swDist2;
    map[0]=255;
    rpRoadSmooth(map);
    assert(map[0]==36 && map[1]==24 && map[255]==24 && map[255*256]==24 && !map[3]);
    for(int i=0;i<SW_SIDE*SW_SIDE;i++) map[i]=(SwU8)(170+(i%SW_SIDE)/3);
    verify(.016f,1); verify(0,-1);
    grid(1);
    assert(plan(-1,.375f) && !plan(63,1));
    assert(!rpRoadPlan(&src,&road,1,1,-.01f,0));
    assert(!rpRoadPlan(&src,&road,1,1,.75f,.25f));
    assert(!rpRoadPlan(&src,&road,1,1,0,NAN));
    assert(plan(1,1));
    assert(rpRoadFace(&src,&road,map,0,NAN,dst,idx)<0);
    assert(rpRoadFace(&src,&road,map,src.faces,.01f,dst,idx)<0);
    assert(!plan(0,1) && !plan(1,0) && !plan(NAN,1) && !plan(1,NAN));
    src.ix[0]=(SwU16)src.count; assert(!plan(1,1));
    grid(1); memset(src.v[7].tangent,127,3); assert(!plan(1,1));
    grid(1); for(unsigned i=0;i<src.count;i++) src.v[i].normal[3]=90;
    assert(!plan(1,1));
    puts("PASS pavement seams, coverage, W interpolation and input guards");
    return 0;
}
