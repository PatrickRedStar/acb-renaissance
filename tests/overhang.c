/* Lock contour, UVs and index buffer. Exercise the same affine morph as
   c255.x in the vertex program, also when the return is edge-on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_rim.h"
#define CHECK(c) do { if(!(c)){fprintf(stderr,"%d %s\n",__LINE__,#c);exit(1);} } while(0)
static SwInput src;
static SwPlan plan;
static SwVertex v[2][SW_NV];
static SwU16 ix[2][SW_NI];
static SwU8 map[SW_SIDE*SW_SIDE];
static unsigned long long tested;
static float max_extension;
static void check_area(int t,float w) {
    double a[3][3],e[3],g[3],sum=0;
    for(int i=0;i<3;i++) {
        const SwVertex *p=v[1]+ix[1][t+i];
        for(int k=0;k<3;k++)a[i][k]=p->p[k]+w*p->delta[k];
    }
    for(int k=0;k<3;k++){e[k]=a[1][k]-a[0][k];g[k]=a[2][k]-a[0][k];}
    for(int k=0;k<3;k++){
        int i=(k+1)%3,j=(k+2)%3;
        double q=e[i]*g[j]-e[j]*g[i];
        sum+=q*q;
    }
    CHECK(sum>1.e-13);
    tested++;
}
static void run(int x,int shift,int mirror,int flat,float scale,int guard) {
    int y=(x+1)%3,z=(x+2)%3;
    memset(&src,0,sizeof src);
    src.faces=2; src.count=4;
    for(int n=0;n<4;n++){
        SwVertex *a=src.v+n;
        a->p[x]=scale*(n%2); a->p[z]=scale*.25f*(n/2); a->p[3]=1;
        a->uv[0]=(float)((n%2)^mirror)/16; a->uv[1]=(float)(n/2)/64;
        a->normal[x]=a->normal[z]=127;
        a->tangent[x]=254;a->tangent[y]=a->tangent[z]=127;
        a->light=.25f+.5f*a->p[z]; memset(a->color,255,4);
    }
    if(guard==2){src.v[0].normal[z]=184;src.v[0].normal[y]=14;}
    SwU16 list[6]={0,1,2,2,1,3};
    for(int i=0;i<6;i++)src.ix[i]=list[i/3*3+(i+shift)%3];
    CHECK(swPlan(&src,&plan));
    CHECK(swDist2(&plan,(float[]){2,2,2})>0);
    plan.courses=1;
    unsigned count=0;
    memset(map,flat?0:240,sizeof map);
    for(int mode=0;mode<2;mode++) {
        if(mode){
            swRimBoundaries(&src,plan.exposed);
            if(guard==1)memset(plan.exposed,0,sizeof plan.exposed);
            plan.overhang=&count;
        }
        for(int f=0;f<2;f++)
            swFace(&src,&plan,map,f,.035f,v[mode]+f*plan.vpf,ix[mode]+f*plan.ipf);
    }
    CHECK(!memcmp(ix[0],ix[1],plan.indices*sizeof(SwU16)));
    unsigned outside=0;
    for(int i=0;i<plan.vertices;i++){
        SwVertex a=v[0][i],b=v[1][i];
        float project=b.delta[z]-a.delta[z];
        if(project!=0) {
            CHECK(!flat && !guard && i<plan.vpf);
            CHECK(project>=-.016001f && project<0 && b.delta[y]<-.00419f);
            CHECK(b.p[x]>0 && b.p[x]<scale && b.p[z]>0 && b.p[z]<.002f);
            float extension=-b.p[z]-b.delta[z];
            if(extension>.000035f)outside++;
            if(extension>max_extension)max_extension=extension;
        }
        b.delta[z]=a.delta[z];
        CHECK(!memcmp(&a,&b,sizeof a));
    }
    CHECK(outside==count && (flat || guard ? count==0 : count>20));
    if(flat || guard)return;
    for(int j=0;j<plan.indices;j+=3)
        for(int step=0;step<=8;step++)check_area(j,step*.125f);
}
int main(void) {
    for(int k=0;k<3;k++)for(int s=0;s<3;s++)for(int m=0;m<2;m++){
        run(k,s,m,0,.75f,0); run(k,s,m,0,1.4f,0);
        run(k,s,m,1,1,0); run(k,s,m,0,1,1); run(k,s,m,0,1,2);
    }
    printf("Eaves: %llu triangle checks, max %.3f mm, UV, contact, lift and indices stable\n",tested,1000*max_extension);
    return 0;
}
