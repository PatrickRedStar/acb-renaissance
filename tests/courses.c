/* Synthetic roof strips. Optional second argument writes a sampled section,
   never an image of the input texture. Output belongs outside the repository. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../next/surfaces/stone_mesh.h"
#define CHECK(c) do { if(!(c)){fprintf(stderr,"%d %s\n",__LINE__,#c);exit(1);} } while(0)
static SwInput src;
static SwPlan plan;
static SwVertex vertices[SW_NV];
static SwU16 indices[SW_NI];
static SwU8 map[SW_SIDE*SW_SIDE];
static void grid(int nx,int ny,float height,int shift,int mirrored) {
    memset(&src,0,sizeof(src));
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        SwVertex *v=&src.v[src.count++];
        v->p[0]=(float)x/nx; v->p[2]=y*height/ny; v->p[3]=1;
        v->uv[0]=(mirrored?1-v->p[0]:v->p[0])/16.f; v->uv[1]=v->p[2]/16.f;
        v->normal[0]=v->normal[2]=127;
        v->tangent[0]=254; v->tangent[1]=v->tangent[2]=127;
        v->light=.25f+.5f*v->p[2];
        memset(v->color,255,4);
    }
    for(int y=0;y<ny;y++) for(int x=0;x<nx;x++) {
        int a=y*(nx+1)+x, b=a+nx+1;
        SwU16 list[6]={a,a+1,b,b,a+1,b+1};
        for(int i=0;i<6;i++) src.ix[3*src.faces+i]=list[i/3*3+(i+shift)%3];
        src.faces+=2;
    }
    CHECK(swPlan(&src,&plan));
}
static int build(float height,int mirrored,int courses) {
    int raised=0;
    plan.courses=courses;
    CHECK(swDist2(&plan,(float[]){.5f,-1,.1f})>=1.f);
    for(int f=0;f<(int)src.faces;f++)
        raised+=swFace(&src,&plan,map,f,.035f,vertices+plan.vpf*f,indices+plan.ipf*f);
    for(int k=0;k<plan.vertices;k++) {
        const SwVertex *v=vertices+k;
        float x=v->p[0], y=v->p[2];
        CHECK(x>=0 && x<=1.00001f && y>=0 && y<=height+.00001f);
        CHECK(fabsf((mirrored?1-x:x)-16*v->uv[0])<.000001f);
        CHECK(fabsf(y-16*v->uv[1])<.000001f);
        CHECK(fabsf(.25f+.5f*y-v->light)<.000001f);
        CHECK(v->delta[1]>=-.03501f && v->delta[1]<=0);
        CHECK(fabsf(v->delta[0])<1e-8f && fabsf(v->delta[2])<1e-8f);
        if(x==0 || y==0 || x>.999999f || y>=height-.000001f) CHECK(v->delta[1]==0);
    }
    double area=0;
    for(int i=0;i<plan.indices;i+=3) {
        for(int j=0;j<3;j++) CHECK(indices[i+j]<plan.vertices);
        const SwVertex *a=vertices+indices[i],*b=vertices+indices[i+1],*c=vertices+indices[i+2];
        double d=(b->p[0]-a->p[0])*(c->p[2]-a->p[2])-(b->p[2]-a->p[2])*(c->p[0]-a->p[0]);
        CHECK(d>0);
        area+=d*.5;
    }
    CHECK(fabs(area-height)<.000005);
    return raised;
}
static void emit(FILE *file,int mode) {
    /* Intersect all triangles with a plane along the roof pitch. */
    for(int s=0;s<9;s++) {
        float x=(.071f+.103f*s);
        for(int i=0;i<plan.indices;i+=3) {
            double pos[2],z[2]; int n=0;
            for(int j=0;j<3;j++) {
                SwVertex *a=vertices+indices[i+j],*b=vertices+indices[i+(j+1)%3];
                if((a->p[0]<x)==(b->p[0]<x)) continue;
                float k=(x-a->p[0])/(b->p[0]-a->p[0]);
                CHECK(n<2);
                pos[n]=1000*(a->p[2]+k*(b->p[2]-a->p[2]));
                z[n]=-1000*(a->delta[1]+k*(b->delta[1]-a->delta[1]));
                n++;
            }
            if(n) {
                CHECK(n==2);
                fprintf(file,"%d,%d,%.5f,%.5f,%.5f,%.5f\n",mode,s,pos[0],z[0],pos[1],z[1]);
            }
        }
    }
}
int main(int argc,char **argv) {
    grid(1,1,.25f,0,0);
    CHECK(swLipEdge(&src,&plan,0,.035f)<0);
    plan.courses=1;
    CHECK(swLipEdge(&src,&plan,0,.035f)==2);
    CHECK(swLipEdge(&src,&plan,1,.035f)<0);
    src.v[1].uv[1]=.003f;
    CHECK(swLipEdge(&src,&plan,0,.035f)<0);
    grid(1,1,.25f,0,0);
    for(int i=0;i<4;i++) src.v[i].uv[1]+=.008f;
    plan.courses=1;
    CHECK(swLipEdge(&src,&plan,0,.035f)<0);
    for(int i=0;i<4;i++) src.v[i].uv[1]=.015625f-src.v[i].p[2]/16.f;
    CHECK(swLipEdge(&src,&plan,0,.035f)<0);
    CHECK(swCourse(.8f,1.f/256)>swCourse(.8f,3.f/256));
    CHECK(fabsf(swCourse(.9f,-.0625f+.00390625f)-swCourse(.9f,.00390625f))<.00001f);
    memset(map,255,sizeof(map));
    for(int shift=0;shift<3;shift++) for(int mirror=0;mirror<2;mirror++){
        grid(1,1,.25f,shift,mirror);
        for(int d=7;d<=48;d++) {
            plan.div=d; plan.vpf=(d+1)*(d+2)/2; plan.ipf=3*d*d;
            plan.vertices=2*plan.vpf; plan.indices=2*plan.ipf;
            int n=build(.25f,mirror,1);
            CHECK(n==(d<8 ? 0:d-4));
        }
    }
    /* A spurious bright ridge ten texels into a dark channel must
       never grow a free-standing 25 mm wall on the first strip. */
    memset(map,0,sizeof(map));
    for(int y=9;y<=11;y++) memset(map+SW_SIDE*y,255,SW_SIDE);
    grid(1,1,.25f,0,0);
    CHECK(!build(.25f,0,1));
    for(int k=0;k<plan.vertices;k++)
        if(vertices[k].p[2]<.001f) CHECK(-vertices[k].delta[1]<=.00421f);
    memset(map,255,sizeof(map));
    grid(4,4,1,0,0);
    CHECK(build(1,0,0)==0);
    int middle=0;
    for(int k=0;k<plan.vertices;k++) if(vertices[k].p[0]==.5f && vertices[k].p[2]==.5f) {
        CHECK(fabsf(vertices[k].delta[1]+.035f)<.00001f);
        middle++;
    }
    CHECK(middle==6);
    memset(map,0,sizeof(map));
    CHECK(build(1,0,1)==0);
    for(int k=0;k<plan.vertices;k++) CHECK(vertices[k].delta[1]==0);
    /* Adapter map, before and after adding material under half the rim. */
    grid(12,9,1.5f,0,0);
    for(unsigned i=0;i<src.count;i++) {
        src.v[i].p[0]*=3.5f;
        src.v[i].uv[1]*=.4375f/1.5f;
    }
    CHECK(swPlan(&src,&plan));
    plan.courses=1;
    for(int fill=0;fill<=1;fill++){
        for(int v=0;v<256;v++) for(int u=0;u<256;u++) {
            unsigned char h=(v%16<2 || (u+16*((v/16)&1))%32<2) ? 18 : 172+(u+v)%66;
            map[v*256+u]=(fill && v==1 && u>=128 && u%32>=2) ? 221:h;
        }
        int n=0;
        for(int f=0;f<(int)src.faces;f++)
            n+=swFace(&src,&plan,map,f,.035f,vertices+plan.vpf*f,indices+plan.ipf*f);
        CHECK(fill ? n>0 && n<=72 : n==0);
        printf("Rim supports %d, raised %d\n",fill,n);
    }
    if(argc>1) {
        unsigned h[5]; FILE *in=fopen(argv[1],"rb");
        CHECK(in && fread(h,4,5,in)==5 && h[0]==0x31304448 && h[1]==1024 && h[2]==1024 && h[3]==50 && h[4]==11);
        CHECK(!fseek(in,1024*1024+512*512,SEEK_CUR) && fread(map,1,sizeof map,in)==sizeof map);
        fclose(in);
    } else for(int i=0;i<65536;i++) map[i]=((i%256)/16)%4==2?30:241;
    int hits=0,raised=0;
    for(int f=0;f<(int)src.faces;f++) {
        hits+=swLipEdge(&src,&plan,f,.035f)>=0;
        raised+=swFace(&src,&plan,map,f,.035f,vertices+plan.vpf*f,indices+plan.ipf*f);
    }
    CHECK(hits==12 && raised>0 && plan.indices==55296*3);
    printf("216 faces: %d edge candidates, %d raised samples\n",hits,raised);
    grid(1,1,.25f,0,0);
    FILE *out=argc>2 ? fopen(argv[2],"wx") : NULL;
    if(argc>2) CHECK(out);
    for(int i=0;i<=1;i++) {
        int n=build(.25f,0,i);
        CHECK((n>0)==i);
        if(out) emit(out,i);
        for(int j=0;j<=plan.div;j++) {
            int a=j*(plan.div+1)-j*(j-1)/2+(plan.div-j),b=plan.vpf+plan.div-j;
            CHECK(!memcmp(vertices+a,vertices+b,sizeof(SwVertex)));
        }
    }
    if(out) CHECK(!fclose(out));
    puts("PASS 252 rotated/mirrored strips, fan continuity, shared edges, coverage and UVs.");
}
