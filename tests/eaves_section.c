/* Intersect the actual swFace triangles. The model's X points up the
   slope, -Y spans the roof, and +Z is the relief above the flat strip.
   Test dimensions and UV coverage match the 216-face courses.c specimen. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_rim.h"
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"line %d: %s\n",__LINE__,#c); exit(1); } } while(0)
enum { NX=12, NY=9, CUTS=100 };
static SwInput src;
static SwPlan plan;
static SwVertex vertices[2][SW_NV];
static SwU16 indices[2][SW_NI];
static SwGrad gradient[SW_LIMIT];
static SwU8 map[SW_SIDE*SW_SIDE];
static unsigned projected;

static void specimen(void) {
    for(int y=0;y<=NY;y++) for(int x=0;x<=NX;x++) {
        SwVertex *v=src.v+src.count++;
        v->p[0]=1.5f*y/NY;
        v->p[1]=-3.5f*((float)x/NX);
        v->p[3]=1;
        v->uv[0]=((float)x/NX)/16;
        v->uv[1]=v->p[0]/16*(.4375f/1.5f);
        v->normal[0]=v->normal[1]=127; v->normal[2]=254;
        v->tangent[0]=v->tangent[2]=127;
        v->light=.25f+.5f*v->p[0];
        memset(v->color,255,4);
    }
    for(int y=0;y<NY;y++) for(int x=0;x<NX;x++) {
        int a=y*(NX+1)+x,b=a+NX+1;
        SwU16 list[6]={a,a+1,b,b,a+1,b+1};
        memcpy(src.ix+3*src.faces,list,sizeof list);
        src.faces+=2;
    }
    CHECK(swPlan(&src,&plan) && plan.div==16 && src.faces==216);
    CHECK(swDist2(&plan,(float[]){0,0,0})==0);
    plan.courses=1;
    swRimBoundaries(&src,plan.exposed);
    swPrepareTilt(&src,&plan,gradient);
    int edges=0;
    for(int f=0;f<(int)src.faces;f++) {
        int q=swLipEdge(&src,&plan,f,.035f);
        edges+=q>=0 && (plan.exposed[f]&(1<<q))!=0;
    }
    CHECK(edges==NX);
}
static void heightmap(const char *name) {
    if(!name) {
        for(int i=0;i<SW_SIDE*SW_SIDE;i++)
            map[i]=(i%32<6) ? 18 : (i%32<17 ? 194 : 244);
        return;
    }
    unsigned h[5];
    FILE *f=fopen(name,"rb");
    CHECK(f && sizeof(h)==20 && fread(h,4,5,f)==5 && h[0]==0x31304448 &&
          h[1]==1024 && h[2]==1024 && h[3]==50 && h[4]==11);
    CHECK(!fseek(f,0,SEEK_END) && ftell(f)==1398121);
    CHECK(!fseek(f,20+1024*1024+512*512,SEEK_SET));
    CHECK(fread(map,1,sizeof map,f)==sizeof map && !fclose(f));
}
static double point(const SwVertex *v,int axis) {
    return 1000.*((double)v->p[axis]+v->delta[axis]);
}
static double build(void) {
    for(int m=0;m<2;m++) {
        plan.overhang=m ? &projected : NULL;
        for(int f=0;f<(int)src.faces;f++)
            swFace(&src,&plan,map,f,.035f,vertices[m]+plan.vpf*f,indices[m]+plan.ipf*f);
    }
    CHECK(!memcmp(indices[0],indices[1],plan.indices*sizeof(SwU16)));
    unsigned outside=0;
    double max=0;
    for(int i=0;i<plan.vertices;i++) {
        SwVertex a=vertices[0][i],b=vertices[1][i];
        CHECK(point(&a,0)>=0 && point(&b,0)>=-16.001 && point(&b,0)<=point(&a,0));
        CHECK(point(&b,2)>=0 && point(&b,2)<=35.001);
        if(!a.p[0]) CHECK(!point(&b,0) && !point(&b,2));
        if(-point(&b,0)>max) max=-point(&b,0);
        outside+=point(&b,0)<0;
        a.delta[0]=b.delta[0];
        CHECK(!memcmp(&a,&b,sizeof a));
    }
    CHECK(outside>=projected && projected>0 && max>0);
    return max;
}
/* Parameter t is the undeformed position along the strip. It orders the
   intersections across a fold. The displayed coordinates always use p+delta. */
typedef struct { double t,x,z; } Hit;
static void emit(FILE *out,int m,int cut) {
    double y=17+35*cut;
    int count=0;
    for(int i=0;i<plan.indices;i+=3) {
        Hit hit[2];
        int n=0;
        for(int j=0;j<3;j++) {
            int k=indices[m][i+j],l=indices[m][i+(j+1)%3];
            CHECK(k<plan.vertices && l<plan.vertices);
            const SwVertex *a=vertices[m]+k,*b=vertices[m]+l;
            double ay=-point(a,1),by=-point(b,1);
            CHECK(fabs(ay-y)>1.e-6);
            if((ay<y)==(by<y)) continue;
            double u=(y-ay)/(by-ay),v=1-u;
            CHECK(n<2 && u>0 && u<1);
            hit[n++]=(Hit){1000.*(v*a->p[0]+u*b->p[0]),
                          v*point(a,0)+u*point(b,0),v*point(a,2)+u*point(b,2)};
        }
        if(!n) continue;
        CHECK(n==2 && hit[0].t!=hit[1].t);
        Hit a=hit[hit[0].t>hit[1].t],b=hit[hit[0].t<hit[1].t];
        CHECK(fprintf(out,"%d,%d,%.8f,%.8f,%.8f,%.8f,%.8f,%.8f\n",
                      m,cut,a.t,a.x,a.z,b.t,b.x,b.z)>0);
        count++;
    }
    CHECK(count>0);
}
int main(int argc,char **argv) {
    CHECK(argc==3);
    int synthetic=!strcmp(argv[1],"--synthetic");
    heightmap(synthetic?NULL:argv[1]);
    if(!synthetic)CHECK(swClayPrepare(map));
    specimen();
    if(!synthetic)plan.courses=SW_CLAY_PROFILE;
    double max=build();
    FILE *out=fopen(argv[2],"wx");
    CHECK(out);
    CHECK(fprintf(out,"eaves-1,%s,%d,%d,%d,%d,%u,%.8f\n",synthetic?"synthetic":"HD01",
                  CUTS,src.faces,plan.vertices,plan.indices/3,projected,max)>0);
    for(int m=0;m<2;m++) for(int s=0;s<CUTS;s++) emit(out,m,s);
    CHECK(!fclose(out));
    printf("PASS %u projected, %.4f mm maximum, %d pairs\n",projected,max,CUTS);
    return 0;
}
