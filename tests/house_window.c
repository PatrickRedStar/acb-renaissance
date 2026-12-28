/* Synthetic walls with atlas windows. No game geometry is used or claimed. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
#include "../next/surfaces/stone_mesh.h"
#include "../next/houses/window.h"
static SwInput in;
static HwPiece piece[HW_PIECES];
static HwWindow win[HW_WINDOWS];
static HwWhy why;
static HwVertex out[HW_WINDOWS*HW_QUADS*4];
static float unit;            /* metres per model unit */
static int flip;              /* source winding */

static void reset(float scale,int winding) { memset(&in,0,sizeof in); unit=scale; flip=winding; }
/* Wall is the XZ plane, outward -Y. x right, z up, h out, all in metres. */
static void quad(float x0,float x1,float z0,float z1,float h,float u0,float v0,float u1,float v1) {
    unsigned a=in.count;
    for(int i=0;i<4;i++) {
        SwVertex *v=in.v+in.count++;
        int s=i==1||i==2,t=i>1;
        float p[3]={s?x1:x0,-h,t?z1:z0};
        for(int k=0;k<3;k++) v->p[k]=p[k]/unit;
        v->uv[0]=(s?u1:u0)/(2576.f*16); v->uv[1]=(t?v1:v0)/(1288.f*16);
        float right=u1>u0?1:-1;
        SwU8 n[4]={127,0,127,127},g[4]={(SwU8)(127+127*right),127,127,127};
        memcpy(v->normal,n,4); memcpy(v->tangent,g,4);
        /* The game's binormal points against v, that is up: sign(w)*(N x T).z > 0. */
        v->p[3]=right;
        v->light=.5f; memset(v->color,200,4);
    }
    const SwU16 q[2][6]={{0,1,2,0,2,3},{0,2,1,0,3,2}};
    for(int i=0;i<6;i++) in.ix[in.faces*3+i]=(SwU16)(a+q[flip][i]);
    in.faces+=2;
}
static unsigned find(void) {
    float down[3]={0,0,-1};
    memset(&why,0,sizeof why);
    unsigned n=hwPieces(&in,unit,down,piece,&why),m=hwWindows(piece,n,win,&why),k=0;
    for(unsigned i=0;i<m;i++) {
        HwWindow w=win[i];
        if(hwFit(&in,unit,&w,piece,n,&why)) win[k++]=w;
    }
    return k;
}
/* The square lattice with its stone surround, 400 px = 2 m. */
static void lattice(float x,float z,float h) {
    quad(x-.98f,x+.98f,z-1.3f,z+.8f,h,1579,423,1971,3);
}
static void check(const HwWindow *w,unsigned n,float k,float support) {
    HwOut o={0};
    o.v=out;
    assert(hwRange(w,n,unit,&o));
    for(unsigned i=0;i<n;i++) hwEmit(&o,w+i,k);
    assert(o.quads<=n*HW_QUADS);
    for(unsigned f=0;f<o.quads;f++) {
        HwVertex *v=out+4*f;
        float p[4][3],e[3],g[3],n_[3],t[3],bb[3],tu[3]={0},tv[3]={0};
        for(int i=0;i<4;i++) {
            for(int j=0;j<3;j++) p[i][j]=v[i].p[j]*fabsf(v[i].p[3]*HW_UNIT)*unit;
            assert(-p[i][1]<=support+.12f+.004f && -p[i][1]>=-.05f);
            for(int j=0;j<2;j++) assert(v[i].uv[j]>=0 && v[i].uv[j]<=2048);
        }
        for(int j=0;j<3;j++) { n_[j]=(v->normal[j]-127)/127.f; t[j]=(v->tangent[j]-127)/127.f; }
        assert(fabsf(hwDot(n_,t))<.02f && hwDot(n_,n_)>.97f && hwDot(t,t)>.97f);
        if(k<1) continue;
        float a[3],b[3];
        for(int j=0;j<3;j++) { a[j]=p[1][j]-p[0][j]; b[j]=p[2][j]-p[0][j]; }
        hwCross(a,b,g); hwNorm(g);
        assert(hwDot(g,n_)*(flip?1:-1)<-.98f || hwDot(g,n_)*(flip?-1:1)>.98f);
        /* Shader basis against the real texture axes. */
        float u1=v[1].uv[0]-v[0].uv[0],v1=v[1].uv[1]-v[0].uv[1],u2=v[2].uv[0]-v[0].uv[0],v2=v[2].uv[1]-v[0].uv[1];
        float det=u1*v2-u2*v1;
        assert(det!=0);
        for(int j=0;j<3;j++) { tu[j]=(a[j]*v2-b[j]*v1)/det; tv[j]=(b[j]*u1-a[j]*u2)/det; }
        hwCross(n_,t,e);
        for(int j=0;j<3;j++) bb[j]=e[j]*(v->p[3]>0?1:-1);
        hwNorm(tu); hwNorm(tv);
        assert(hwDot(tu,t)>.97f && hwDot(tv,bb)<-.97f);
    }
    /* Nothing may stand in front of the glass, apart from the 5 mm rounding. */
    for(unsigned i=0;i<n;i++) for(unsigned j=0;j<o.quads*4;j++) {
        float x=out[j].p[0]*o.step*unit-w[i].o[0],z=out[j].p[2]*o.step*unit-w[i].o[2];
        assert(!(fabsf(x)<w[i].w*.5f-.005f && z>.005f && z<w[i].h-.005f));
    }
}
int main(void) {
    int cases=0;
    for(int turn=0;turn<2;turn++) for(int s=0;s<3;s++) {
        const float scales[3]={1,.25f,3.9f};
        /* Flat window. */
        reset(scales[s],turn); lattice(3,5,.0f);
        assert(find()==1 && win->leaf[0]>.14f && win->leaf[0]==win->leaf[1] && win->right>win->left);
        assert(fabsf(win->w-1.2f)<.01f && fabsf(win->h-1.165f)<.01f);
        assert(fabsf(win->o[0]-2.98f)<.02f);
        assert(win->n[1]<-.99f && win->u[2]>.99f);
        for(int k=0;k<=64;k++) check(win,1,k/64.f,0);
        /* Size grows continuously: no vertex moves more than its share. */
        HwOut o={0}; static HwVertex last[HW_QUADS*4];
        for(int k=1;k<=64;k++) {
            memset(&o,0,sizeof o); o.v=out; assert(hwRange(win,1,unit,&o)); hwEmit(&o,win,k/64.f);
            if(k>1) for(unsigned i=0;i<o.quads*4;i++) for(int j=0;j<3;j++)
                assert(abs(out[i].p[j]-last[i].p[j])*o.step*unit<.03f);
            memcpy(last,out,sizeof last);
        }
        memset(&o,0,sizeof o); o.v=out; hwRange(win,1,unit,&o); hwEmit(&o,win,0); assert(!o.quads);
        cases++;
    }
    /* Missing half of the glass, tilted wall, upside-down image. */
    reset(1,0); lattice(0,3,0); in.faces--; assert(!find() && why.partial);
    reset(1,0); lattice(0,3,0);
    for(unsigned i=0;i<in.count;i++) in.v[i].p[1]+=.3f*in.v[i].p[2];
    assert(!find() && why.shape);
    reset(1,0); quad(-1,1,2,4,0,1579,3,1971,423); assert(!find() && why.shape);
    /* Glass alone: nothing to rest on, so nothing is added. */
    reset(1,0); quad(-.6f,.6f,2,3.2f,0,1655,318,1895,85); assert(!find() && why.noleaf && why.nosill);
    /* Recessed glass with a proud frame around it. */
    reset(1,0);
    quad(-.6f,.6f,2,3.165f,0,1655,318,1895,85);
    quad(-1.2f,-.6f,1.6f,3.4f,.15f,1,300,50,1); quad(.6f,1.2f,1.6f,3.4f,.15f,1,300,50,1);
    quad(-.6f,.6f,1.6f,2,.15f,1,300,50,250);
    assert(find()==1 && win->leaf[0]>.4f && fabsf(win->lo[0]-.15f)<.002f && fabsf(win->shi-.15f)<.002f);
    check(win,1,1,.15f); cases++;
    /* A bulge under one leaf removes the pair, the sill stays. */
    quad(-.75f,-.65f,2.4f,2.6f,.4f,1,300,50,250);
    assert(find()==1 && !win->leaf[0] && !win->leaf[1] && win->right>win->left); cases++;
    /* Mirrored halves of the barred window; a lone half is refused. */
    reset(1,0);
    quad(-.8f,0,1,5,0,240,1080,526,270); assert(!find() && why.lonely);
    quad(0,.8f,1,5,0,526,1080,240,270);
    assert(find()==1 && fabsf(win->w-2*.8f*204/286)<.01f && win->leaf[0]>.14f);
    /* Halves differ in handedness: only the first one's basis is used. */
    check(win,1,1,0); cases++;
    /* Closed shutters in the picture: sill only. */
    reset(1,0); quad(-1,1,2,4.5f,0,2070,1255,2440,720);
    assert(find()==1 && !win->leaf[0] && win->right>win->left); check(win,1,1,0); cases++;
    /* Two neighbours: leaves share the pier and never reach the other glass. */
    reset(1,0); quad(-3,3,1,5,-.001f,1,300,50,1); lattice(-.75f,3,0); lattice(.75f,3,0);
    assert(find()==2);
    check(win,2,1,0);
    for(int i=0;i<2;i++) for(int k=0;k<2;k++)
        assert(win[i].leaf[k]==0 || fabsf(win[i].hinge[k])+win[i].leaf[k]<=.6f+.151f);
    cases++;
    /* Largest supported input: a wall of many small faces around 16 windows. */
    reset(1,0);
    for(int i=0;i<16;i++) lattice(3.f*i,3,0);
    while(in.faces<766) quad(in.faces*.05f,in.faces*.05f+.04f,8,8.1f,0,1,300,50,250);
    clock_t t=clock(); int found=0;
    for(int i=0;i<20;i++) found=(int)find();
    assert(found==16); check(win,16,1,0); cases++;
    printf("house window: %d built cases, 5 refusals, 766 faces %.2f ms total\n",cases,
           (double)(clock()-t)*1000/CLOCKS_PER_SEC/20);
}
