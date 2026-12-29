/* Synthetic houses with atlas windows. No game geometry is used or claimed. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
#include "../next/surfaces/stone_mesh.h"
#include "../next/houses/window.h"
enum { MOST=HW_WINDOWS*(HW_QUADS+HW_SLATS+HW_PLANTS) };
static HwMesh in;
static HwGlass glass[HW_CELLS];
static HwWindow win[HW_WINDOWS];
static HwWhy why;
static HwVertex out[MOST*4],last[MOST*4];
static float unit;            /* metres per model unit */
static int flip;              /* source winding */

static void reset(float scale,int winding) { memset(&in,0,sizeof in); unit=scale; flip=winding; }
/* Wall is the XZ plane, outward -Y. x right, z up, h out, metres; UV in atlas pixels. */
static void quad(float x0,float x1,float z0,float z1,float h,float u0,float v0,float u1,float v1) {
    unsigned a=in.count;
    for(int i=0;i<4;i++) {
        HwSource *v=in.v+in.count++;
        int s=i==1||i==2,t=i>1;
        float p[3]={s?x1:x0,-h,t?z1:z0},right=u1>u0?1:-1;
        for(int k=0;k<3;k++) v->p[k]=p[k]/unit;
        v->uv[0]=(s?u1:u0)/(2576.f*16); v->uv[1]=(t?v1:v0)/(1288.f*16);
        SwU8 n[4]={127,0,127,127},g[4]={(SwU8)(127+127*right),127,127,127};
        memcpy(v->normal,n,4); memcpy(v->tangent,g,4);
        /* N x T is up for a tangent to the right, like the picture. Turned over with it, as in the game. */
        v->p[3]=v1>v0?right:-right;
        v->light=.5f; memset(v->color,200,4);
    }
    const SwU16 q[2][6]={{0,1,2,0,2,3},{0,2,1,0,3,2}};
    for(int i=0;i<6;i++) in.ix[in.faces*3+i]=(SwU16)(a+q[flip][i]);
    in.faces+=2;
}
static void pane(float x0,float x1,float z0,float z1,float h) { quad(x0,x1,z0,z1,h,1590,500,1960,1040); }
static void solid(float x0,float x1,float z0,float z1,float h) { quad(x0,x1,z0,z1,h,1400,1240,1500,1280); }
static void glazed(void) { in.n=in.faces; }       /* everything after it is another material */
static unsigned find(void) {
    const float up[3]={0,0,1};
    memset(&why,0,sizeof why);
    unsigned n=hwCollect(&in,unit,up,glass,&why),m=hwWindows(&in,unit,up,glass,n,win,&why),k=0;
    for(unsigned i=0;i<m;i++) {
        HwWindow w=win[i];
        if(hwFit(&in,unit,&w,glass,n,win,k,w.o,&why)) win[k++]=w;
    }
    return k;
}
static unsigned emit(unsigned n,float k,float close,HwOut *o,unsigned *plants) {
    memset(o,0,sizeof *o);
    o->v=out; o->limit=MOST;
    assert(hwRange(win,n,unit,o));
    for(unsigned i=0;i<n;i++) hwEmit(o,win+i,k,close);
    unsigned q=o->quads;
    assert(q<=n*(HW_QUADS+(close>0?HW_SLATS:0)));
    for(unsigned i=0;i<n;i++) hwPlant(o,win+i,k);
    *plants=o->quads-q;
    assert(*plants<=n*HW_PLANTS);
    return q;
}
static void check(unsigned n,float k,float close,float support) {
    HwOut o;
    unsigned plants,solids=emit(n,k,close,&o,&plants);
    for(unsigned f=0;f<o.quads;f++) {
        HwVertex *v=out+4*f;
        float p[4][3],a[3],b[3],g[3],n_[3],t[3],e[3],tu[3],tv[3];
        for(int i=0;i<4;i++) {
            for(int j=0;j<3;j++) p[i][j]=v[i].p[j]*fabsf(v[i].p[3]*HW_UNIT)*unit;
            assert(-p[i][1]<=support+(f<solids?HW_OUT+HW_LEAF+.03f:.25f)+.004f && -p[i][1]>=-.05f);
        }
        for(int j=0;j<3;j++) { n_[j]=(v->normal[j]-127)/127.f; t[j]=(v->tangent[j]-127)/127.f; }
        assert(fabsf(hwDot(n_,t))<.03f && hwDot(n_,n_)>.97f && hwDot(t,t)>.97f);
        if(k<1) continue;
        for(int j=0;j<3;j++) { a[j]=p[1][j]-p[0][j]; b[j]=p[2][j]-p[0][j]; }
        hwCross(a,b,g); hwNorm(g);
        assert(hwDot(g,n_)*(flip?-1:1)>.9f);
        if(f>=solids) continue;
        /* Shader basis against the real texture axes. */
        float u1=v[1].uv[0]-v[0].uv[0],v1=v[1].uv[1]-v[0].uv[1],u2=v[2].uv[0]-v[0].uv[0],v2=v[2].uv[1]-v[0].uv[1];
        float det=u1*v2-u2*v1;
        assert(det!=0);
        for(int j=0;j<3;j++) { tu[j]=(a[j]*v2-b[j]*v1)/det; tv[j]=(b[j]*u1-a[j]*u2)/det; }
        hwCross(n_,t,e); hwNorm(tu); hwNorm(tv);
        assert(hwDot(tu,t)>.97f && hwDot(tv,e)*(v->p[3]>0?1:-1)>.97f);
    }
    /* Shutters keep the glass free; only the flower box may stand before it. */
    for(unsigned i=0;i<n;i++) for(unsigned j=0;j<solids*4;j++) {
        float x=out[j].p[0]*o.step*unit-win[i].o[0],z=out[j].p[2]*o.step*unit-win[i].o[2];
        assert(!(fabsf(x)<win[i].w*.5f-.012f && z>(win[i].seed?.15f:.005f) && z<win[i].h-.005f));
    }
}
/* No vertex may jump between neighbouring sizes. */
static void smooth(int slats) {
    HwOut o;
    unsigned plants,before=0;
    for(int k=1;k<=64;k++) {
        emit(1,slats?1:k/64.f,slats?k/64.f:0,&o,&plants);
        if(k>1) {
            assert(o.quads==before);
            for(unsigned i=0;i<o.quads*4;i++) for(int j=0;j<3;j++) assert(abs(out[i].p[j]-last[i].p[j])*o.step*unit<.03f);
        }
        before=o.quads; memcpy(last,out,sizeof last);
    }
    emit(1,0,0,&o,&plants); assert(!o.quads);
}
int main(void) {
    int cases=0;
    /* Three meshes of two materials in one index buffer. */
    static const SwU16 ix[]={0,1,2, 0,2,3, 4,5,6, 4,6,7,  0,1,2, 2,1,3, 4,5,6, 7,8,9,  0,1,2, 3,4,5};
    unsigned from,to,count;
    assert(hwSpan(ix,10,6,1,&from,&to,&count) && from==4 && to==8 && count==10);
    assert(hwSpan(ix,10,4,2,&from,&to,&count) && from==4 && to==8 && count==10);
    assert(hwSpan(ix,10,2,2,&from,&to,&count) && from==0 && to==4 && count==8);
    assert(!hwSpan(ix+3,9,1,2,&from,&to,&count) && !hwSpan(ix,10,9,2,&from,&to,&count));
    for(int turn=0;turn<2;turn++) for(int s=0;s<3;s++) {
        const float scales[3]={1,.25f,3.9f};
        /* Glass in a bare wall: shutters only. */
        reset(scales[s],turn); pane(2.5f,3.5f,5,6.4f,0); glazed(); solid(0,6,3,8,-.02f);
        assert(find()==1 && win->leaf[0]>.4f && win->leaf[0]==win->leaf[1]);
        assert(fabsf(win->w-1)<.01f && fabsf(win->h-1.4f)<.01f && fabsf(win->o[0]-3)<.01f && win->n[1]<-.99f && win->u[2]>.99f);
        /* Hinged at the glass, 5 to 15 degrees open. */
        for(int i=0;i<2;i++) assert(fabsf(win->hinge[i])<.52f && win->sn[i]>=.087f && win->sn[i]<=.26f && win->sn[i]*win->leaf[i]<=HW_OUT+.001f);
        for(int k=0;k<=64;k+=4) check(1,k/64.f,0,0);
        for(int k=0;k<=64;k+=16) check(1,1,k/64.f,0);
        smooth(0); smooth(1);
        cases++;
    }
    /* A window on bare wall, without a sill, never gets a box. */
    reset(1,0); pane(-.5f,.5f,4,5.4f,0); glazed(); solid(-3,3,0,7,-.02f);
    for(int k=0;k<16;k++) { assert(find()==1 && !win->seed); for(unsigned i=0;i<in.count;i++) in.v[i].p[0]+=1; }
    cases++;
    /* The plain atlas: two lights behind a stone mullion get one pair of board shutters. */
    reset(1,0); in.skin=1;
    for(int i=0;i<2;i++) quad(-.6f+.75f*i,-.15f+.75f*i,2,3.2f,0,HW_M(1405),HW_M(180),HW_M(1545),HW_M(370));
    glazed(); solid(-3,3,0,5,-.02f); solid(-.15f,.15f,1.9f,3.3f,.1f);
    assert(find()==1 && fabsf(win->w-1.2f)<.01f && win->leaf[0]>.5f && !why.barred && win->skin==1);
    check(1,1,1,0); cases++;
    /* Shutters hang over the sides of a modelled frame; its sill and lintel stay
       clear. The sill keeps its front edge, a flower box stands behind that. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f);
    solid(-.65f,-.5f,1.9f,3.6f,.1f); solid(.5f,.65f,1.9f,3.6f,.1f); solid(-.5f,.5f,3.4f,3.6f,.1f); solid(-.7f,.7f,1.8f,1.95f,.25f);
    for(int k=0;k<8;k++) {                          /* some whole metres have flowers, some not */
        find();
        assert(win->leaf[0]>.4f && fabsf(win->hinge[0])<.52f && fabsf(win->hinge[1])<.52f && win->foot>=0 && win->head<=1.4f);
        if(win->seed) break;
        for(unsigned i=0;i<in.count;i++) in.v[i].p[0]+=1;
    }
    assert(win->seed && fabsf(win->top+.05f)<.01f && win->back+win->depth<=.25f-HW_EDGE+.001f && win->depth>=HW_BOX_MIN);
    { HwOut o; unsigned plants,q=emit(1,1,1,&o,&plants);
      assert(plants>40);
      /* Leaves and petals of every kind in the light of the wall, and with the cloth's .6 not brighter than wood, .27. */
      HwWindow keep=*win; memset(win->tone[2].color,255,4);
      for(unsigned k=0;k<48;k++) {
          HwOut e; unsigned r,b; win->seed=k<<11|k<<4|1; b=emit(1,1,1,&e,&r);
          for(unsigned i=b*4;i<e.quads*4;i++) {
              const SwU8 *c=out[i].color;         /* blue, green, red */
              assert(out[i].light[0]==(int)(win->tone[2].light*255+.5f) && (.21f*c[2]+.72f*c[1]+.07f*c[0])*.6f/255<=.27f);
          }
      }
      *win=keep; emit(1,1,1,&o,&plants);
      { static HwVertex lit[HW_VERTS]; memcpy(lit,out,o.quads*4*sizeof*out);      /* a wall half as bright: so are the plants */
        for(int j=0;j<3;j++) win->tone[2].color[j]/=2;
        HwOut e; unsigned r; assert(emit(1,1,1,&e,&r)==q && r==plants);
        for(unsigned i=q*4;i<o.quads*4;i++) for(int j=0;j<3;j++) assert(abs(out[i].color[j]*2-lit[i].color[j])<=2);
        memcpy(out,lit,o.quads*4*sizeof*out); }
      for(unsigned i=0;i<o.quads*4;i++) {
          float x=fabsf(out[i].p[0]*o.step-win->o[0]),z=out[i].p[2]*o.step,h=-out[i].p[1]*o.step;
          if(x>.505f) assert(z>=2-.004f && z<=3.4f+.004f);
          else assert(h<=.25f-(i<q*4?HW_EDGE:HW_EDGE*.4f)+.004f && z>=1.95f-.012f);     /* nothing on the face of the sill */
      } }
    cases++;
    /* A shallow sill gets no box. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f); solid(-.7f,.7f,1.8f,1.95f,.1f);
    assert(find()==1 && !win->seed && why.noseat==1); cases++;
    /* A stone beside the lower part: shorter leaves above it, still a pair. */
    solid(.6f,.9f,2.1f,2.3f,.06f);
    assert(find()==1 && win->leaf[0]>.4f && win->leaf[0]==win->leaf[1] && win->foot>.3f && win->foot<.4f && win->head>1.3f); check(1,1,1,.1f); cases++;
    /* A cornice end further out: narrower leaves. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f); solid(.85f,1.2f,2.6f,2.8f,.06f);
    assert(find()==1 && win->leaf[0]>.25f && win->leaf[0]<.36f && win->leaf[0]==win->leaf[1] && win->head>1.3f && win->foot<.1f); check(1,1,1,0); cases++;
    /* A string course right across leaves too little height. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f);
    solid(-3,3,2.65f,2.75f,.08f);
    assert(!find() || !win->leaf[0]); cases++;
    /* A grille in front of the glass: no box, shutters only beside it. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f); solid(-.8f,.8f,1.9f,3.5f,.2f);
    assert(find()==1 && why.barred==1 && !win->seed && fabsf(win->hinge[0])>=.8f && fabsf(win->hinge[1])>=.8f); cases++;
    /* Two mirrored halves and a transom make one window. */
    reset(1,0);
    for(int i=0;i<2;i++) { quad(-.5f,0,2+i*.8f,2.7f+i*.8f,0,1590,500,1770,760); quad(0,.5f,2+i*.8f,2.7f+i*.8f,0,1770,500,1590,760); }
    glazed(); solid(-3,3,0,5,-.02f);
    assert(find()==1 && fabsf(win->w-1)<.01f && fabsf(win->h-1.5f)<.01f); check(1,1,1,0); cases++;
    /* Closed shutters in the picture get no second pair. */
    reset(1,0); quad(-.5f,.5f,2,3.4f,0,530,340,720,1180); glazed(); solid(-3,3,0,5,-.02f);
    assert(!find() && !why.noleaf && !why.ragged && !why.slanted);
    /* Neighbours share the pier. */
    reset(1,0); pane(-1.5f,-.5f,2,3.4f,0); pane(.5f,1.5f,2,3.4f,0); glazed(); solid(-4,4,0,5,-.02f);
    assert(find()==2);
    for(int i=0;i<2;i++) for(int k=0;k<2;k++) assert(!win[i].leaf[k] || fabsf(win[i].hinge[k])+win[i].leaf[k]<=.5f+.5f);
    check(2,1,1,0); cases++;
    /* Unknown lights above of the same width belong to the window. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); quad(-.5f,.5f,3.45f,4,0,1400,1240,1500,1280); glazed(); solid(-3,3,0,5,-.02f);
    assert(find()==1 && why.group==1 && fabsf(win->h-2)<.03f && win->leaf[0]>.4f); check(1,1,1,0); cases++;
    /* An arch above: shutters end where it springs. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0);
    for(int i=0;i<5;i++) { float x=.5f*sqrtf(1-(i+1)*(i+1)/36.f); quad(-x,x,3.4f+.08f*i,3.48f+.08f*i,0,1400,1240,1500,1280); }
    glazed(); solid(-3,3,0,5,-.02f);
    assert(find()==1 && why.arch==1 && fabsf(win->h-1.4f)<.02f && win->leaf[0]>.4f); check(1,1,1,0); cases++;
    /* A stone transom right across is no grille. Its ends stay clear: leaves hang outside the frame. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-3,3,0,5,-.02f); solid(-.5f,.5f,2.95f,3.05f,.1f);
    solid(-.65f,-.5f,1.9f,3.5f,.1f); solid(.5f,.65f,1.9f,3.5f,.1f);
    assert(find()==1 && !why.barred && win->leaf[0]>.4f && fabsf(win->hinge[0])>=.65f && fabsf(win->hinge[1])>=.65f); cases++;
    /* The atlas keeps arched windows upside down. */
    reset(1,0); quad(-.5f,.5f,2,3.4f,0,1590,1040,1960,500); glazed(); solid(-3,3,0,5,-.02f);
    assert(find()==1 && win->leaf[0]>.4f); check(1,1,1,0); cases++;
    /* The round window of the plain atlas is a fan: a slice as thin as a frame strip is glass there. */
    reset(1,0); in.skin=1; quad(-.3f,.3f,2,3.2f,0,1535,728,1570,1084); glazed(); solid(-3,3,0,5,-.02f);
    assert(find()==1 && win->leaf[0]>.2f); in.skin=0; cases++;
    /* Refusals: half a pane, leaning wall, rim of the glass borrowed by a frame, loose casement. */
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); in.faces--; glazed(); assert(!find() && why.ragged);
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); for(unsigned i=0;i<in.count;i++) in.v[i].p[1]+=.3f*in.v[i].p[2];
    assert(!find() && why.slanted);
    reset(1,0); quad(-.5f,.5f,2,3.4f,0,1590,500,1960,530); glazed(); assert(!find() && !why.glass);
    reset(1,0); pane(-.5f,.5f,2,3.4f,0); glazed(); solid(-.6f,.6f,1.8f,3.6f,-.02f); assert(!find());
    printf("house window: %d built cases, 5 refusals\n",cases);
}
