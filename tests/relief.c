/* Synthetic input, optional L8 mip from a local installation. No renderer. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "../next/surfaces/stone_mesh.h"
#define CHECK(v) do { if(!(v)) {fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#v);exit(1);} } while(0)
static SwInput src;
static SwPlan plan;
static SwVertex vertices[SW_NV];
static SwU16 indices[SW_NI];
static unsigned char heights[65536];
static void grid(int nx,int ny) {
    memset(&src,0,sizeof(src));
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        SwVertex *v=&src.v[src.count++];
        v->p[0]=x*.5f; v->p[1]=0; v->p[2]=y*.5f; v->p[3]=1;
        v->uv[0]=(x-3)/128.f; v->uv[1]=(1-y)/128.f;
        v->normal[0]=v->normal[2]=127;
        v->tangent[0]=254;v->tangent[1]=v->tangent[2]=127;
        v->color[0]=(unsigned char)(x*3);v->color[1]=(unsigned char)(y*5);
        v->color[2]=71;v->color[3]=255;
        v->light=.25f;
    }
    for(int y=0;y<ny;y++) for(int x=0;x<nx;x++) {
        int a=y*(nx+1)+x, b=a+nx+1;
        SwU16 list[6]={a,a+1,b,b,a+1,b+1};
        memcpy(&src.ix[src.faces*3],list,sizeof(list));src.faces+=2;
    }
}
static void validate(unsigned n) {
    grid(24,16);
    src.faces=n;
    CHECK(swPlan(&src,&plan));
    float eye[]={2,-2,.25f};
    CHECK(swDist2(&plan,eye)>=4);
    int d=plan.div;
    CHECK(plan.vertices<=SW_NV && plan.indices<=SW_NI && plan.vertices<65536);
    int raised=0;
    for(int f=0;f<(int)src.faces;f++) {
        swFace(&src,&plan,heights,f,.035f,vertices+plan.vpf*f,indices+plan.ipf*f);
        for(int i=0;i<plan.vpf;i++) {
            const SwVertex *p=vertices+plan.vpf*f+i;
            CHECK(p->color[2]==71 && p->color[3]==255);
            CHECK(fabsf(p->color[0]-6*p->p[0])<.502f && fabsf(p->color[1]-10*p->p[2])<.502f);
            CHECK(fabsf(p->light-.25f)<1e-5f && p->delta[1]<=0 && p->delta[1]>=-.03501f);
            raised+=p->delta[1]<-.003f;
        }
    }
    CHECK(raised>0);
    for(int k=0;k<plan.indices;k+=3) {
        for(int j=0;j<3;j++) CHECK(indices[k+j]<plan.vertices);
        SwVertex *a=&vertices[indices[k]],*b=&vertices[indices[k+1]],*c=&vertices[indices[k+2]];
        float area=(b->p[0]-a->p[0])*(c->p[2]-a->p[2])-(b->p[2]-a->p[2])*(c->p[0]-a->p[0]);
        CHECK(area>0 && fabsf(area*d*d-.25f)<.001f);
    }
    int matched=0;
    for(int f=0;f+1<(int)n;f+=2) for(int j=0;j<=d;j++) {
        int first=f*plan.vpf+j*(d+1)-j*(j-1)/2+(d-j);
        int second=(f+1)*plan.vpf+(d-j);
        CHECK(!memcmp(vertices+first,vertices+second,sizeof(SwVertex)));
        matched++;
    }
    printf("input=%u divisions=%d vertices=%d triangles=%d matched=%d raised=%d\n",n,d,plan.vertices,plan.indices/3,matched,raised);
}
static void facade(int nx,int ny,int trim,float cap) {
    grid(nx,ny);
    /* One atlas repeat, synthetic rectangular mesh. */
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        SwVertex *v=&src.v[y*(nx+1)+x];
        v->uv[0]=x/(16.f*nx); v->uv[1]=y/(16.f*ny);
    }
    CHECK(swPlan(&src,&plan) && !plan.panels && !plan.courses && !plan.trim);
    plan.panels=!trim; plan.trim=trim;
    CHECK(swTrim(.59f,0)==0.f && swTrim(.81f,0)==1.f && swTrim(.90f,1)==1.f);
    CHECK(fabsf(swTrim(.68f,0)-.57f)<.00001f);
    for(int k=1;k<=255;k++) for(int narrow=0;narrow<2;narrow++)
        CHECK(swTrim(k/255.f,narrow)>=swTrim((k-1)/255.f,narrow));
    CHECK(swPanel(.56f)==0.f && fabsf(swPanel(.67f)-.5f)<.00001f && swPanel(.8f)==1.f);
    int raised=0,seams=0,border=0;
    for(int f=0;f<(int)src.faces;f++){
        SwVertex *v=vertices+plan.vpf*f;
        CHECK(swFace(&src,&plan,heights,f,cap,v,indices+plan.ipf*f)==0);
        for(int i=0;i<plan.vpf;i++) {
            float shift=-v[i].delta[1];
            CHECK(shift>=0 && shift<=cap+.00001f);
            if(shift>.5f*cap) raised++;
            if(v[i].p[0]<.00001f || v[i].p[2]<.00001f ||
               v[i].p[0]>nx*.5f-.00001f || v[i].p[2]>ny*.5f-.00001f) {
                CHECK(shift==0); border++;
            }
        }
        if(f%2) for(int j=0,d=plan.div;j<=d;j++) {
            int other=j*(d+1)-j*(j-1)/2+(d-j);
            CHECK(!memcmp(v-plan.vpf+other,v+d-j,sizeof(SwVertex)));
            seams++;
        }
    }
    CHECK(raised>0 && border>0 && seams>0);
    if(src.faces==22) CHECK(plan.vertices==26950 && plan.indices==50688*3);
    printf("FACADE trim=%d input=%u vertices=%d triangles=%d matched=%d pinned=%d over_half=%d\n",
           trim,src.faces,plan.vertices,plan.indices/3,seams,border,raised);
    CHECK(swPlan(&src,&plan) && !plan.panels && !plan.trim);
}
int main(int argc,char **argv){
    for(int i=0;i<65536;i++) heights[i]=(unsigned char)((i*13+(i>>8)*29)&255);
    if(argc==2) {
        FILE *f=fopen(argv[1],"rb");unsigned h[5];
        CHECK(f && fread(h,4,5,f)==5 && h[0]==0x31304448 && h[1]==1024 && h[2]==1024 && h[3]==50 && h[4]>=3);
        CHECK(!fseek(f,1024*1024+512*512,SEEK_CUR) && fread(heights,1,65536,f)==65536);fclose(f);
    }
    for(unsigned n=1;n<=SW_MAXF;n++){
        CHECK(swResolution(n,&plan) && plan.div<=48 && plan.div>=3);
        CHECK(plan.vertices<=SW_NV && plan.indices<=SW_NI);
    }
    CHECK(!swResolution(0,&plan) && !swResolution(SW_MAXF+1,&plan));
    facade(2,2,0,.018f); facade(11,1,0,.018f); facade(4,6,0,.018f); facade(1,31,0,.018f);
    facade(19,2,1,.021f); facade(10,8,1,.016f); facade(12,14,0,.016f); facade(11,4,2,.012f);
    unsigned profiles[]={2,28,54,86,151,216,225,236,238,253,394,613,768};
    for(unsigned i=0;i<sizeof profiles/sizeof profiles[0];i++) validate(profiles[i]);
    src.faces=SW_MAXF+1;CHECK(!swPlan(&src,&plan));
    src.faces=0;CHECK(!swPlan(&src,&plan));
    puts("PASS");
}
