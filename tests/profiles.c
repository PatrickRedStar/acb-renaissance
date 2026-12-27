/* Native, read-only integration of real mip 2 data and the exact synthetic
   charts used in stone.c. Check relief and lighting before running D3D9. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
static SwInput mesh;
static SwPlan plan;
static SwGrad gradient[SW_LIMIT];
static SwVertex vertices[SW_NV];
static SwU16 indices[SW_NI];
static SwU8 map[SW_SIDE*SW_SIDE];
static const struct { unsigned key; int x,y; float cut; } charts[]={
    {0xfc1f7b74,12,9,10},{0x0ee03349,7,2,10},{0x8cf6cf8c,7,17,6},
    {0x4ca101b6,3,9,3},{0xa9ad9535,59,2,7},{0xf1349b86,11,1,9},
    {0x9f798707,19,2,10},{0x8e294ee9,10,8,8},{0x0567e7f1,12,14,8},
    {0xb1ac1478,11,4,6},{0x3d35fdda,7,3,12},{0x56fe7441,7,6,9},{0x8737c7d1,8,7,8.5f}
};
_Static_assert(SW_KINDS==sizeof(charts)/sizeof(charts[0]),"Check each material");
static void chart(int nx,int ny) {
    const float unit=32*3.81481368e-6f;
    mesh.count=mesh.faces=0;
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        SwVertex v={{((28672*x+nx/2)/nx-14336)*unit,(6144-(12288*y+ny/2)/ny)*unit,16384*unit,1},
                    {((2048*x+nx/2)/nx)/32767.f,((896*y+ny/2)/ny)/32767.f},1,
                    {127,127,0,255},{254,127,127,255},{0},{255,255,255,255}};
        assert(mesh.count<SW_LIMIT);
        mesh.v[mesh.count++]=v;
    }
    for(int y=0;y<ny;y++) for(int x=0;x<nx;x++){
        int a=y*(nx+1)+x, b=a+nx+1;
        SwU16 t[]={a,a+1,b,b,a+1,b+1};
        assert(mesh.faces+2<=SW_MAXF);
        memcpy(mesh.ix+3*mesh.faces,t,sizeof t);
        mesh.faces+=2;
    }
    assert(swPlan(&mesh,&plan));
}
static void load(const char *dir,unsigned key) {
    char name[4096];
    int n=snprintf(name,sizeof(name),"%s/w_%08x.tex",dir,key);
    assert(n>0 && n<(int)sizeof(name));
    FILE *f=fopen(name,"rb");
    uint32_t header[5];
    assert(f && fread(header,sizeof(header),1,f)==1 && !memcmp(header,"HD01",4));
    assert(header[1]==1024 && header[2]==1024 && header[3]==50 && header[4]==11);
    assert(!fseek(f,1024*1024+512*512,SEEK_CUR));
    assert(fread(map,1,sizeof map,f)==sizeof map);
    assert(!fclose(f));
}
/* Optional one-dimensional sections for the owner's local viewer. Use
   intersections with the final triangles, including shifted lip vertices. */
enum { points=513 };
typedef struct { double x,h,t,b; } Point;
static void section(const SwMaterial *m,int line,double y) {
    Point samples[points]={0};
    unsigned char seen[points]={0};
    double left=plan.lo[0],right=plan.hi[0],dx=(right-left)/(points-1);
    for(int q=0;q<plan.indices;q+=3) {
        Point side[2]; int n=0;
        for(int j=0;j<3;j++) {
            const SwVertex *a=vertices+indices[q+j],*b=vertices+indices[q+(j+1)%3];
            if((a->p[1]>y)==(b->p[1]>y)) continue;
            double u=(y-a->p[1])/(b->p[1]-a->p[1]);
            assert(n<2);
            #define MIX(f) ((1.-u)*a->f+u*b->f)
            side[n++]=(Point){MIX(p[0]),-1000*MIX(delta[2]),MIX(normal[3])-127,MIX(tangent[3])-127};
            #undef MIX
        }
        if(!n) continue;
        assert(n==2);
        Point a=side[0],b=side[1];
        if(a.x>b.x){Point t=a;a=b;b=t;}
        double span=b.x-a.x;
        if(span<=0) continue;
        int first=(int)ceil((a.x-left)/dx-1e-5),last=(int)floor((b.x-left)/dx+1e-5);
        for(int i=first;i<=last;i++){
            if(i<0 || i>=points) continue;
            double x=left+i*dx,u=fmax(0,fmin(1,(x-a.x)/span));
            samples[i]=(Point){x,a.h+u*(b.h-a.h),a.t+u*(b.t-a.t),a.b+u*(b.b-a.b)};
            seen[i]=1;
        }
    }
    printf("%08x,%d,%.1f,%.1f,%.1f",m->key,line,1000*m->height,m->outer,m->ramp);
    for(int i=0;i<points;i++){
        Point s=samples[i];
        assert(seen[i] && isfinite(s.h) && s.h>=0 && s.h<35.01 && fabs(s.t)<127.1 && fabs(s.b)<127.1);
        printf(",%.2f,%.2f,%.2f",s.h,s.t,s.b);
    }
    putchar('\n');
}
int main(int argc,char **argv){
    int sections=argc==3 && !strcmp(argv[2],"--sections");
    assert(argc==2 || sections);
    if(!sections) puts("material,source,vertices,triangles,tilted,above_cut,cut_mm,peak_mm,max_deg");
    for(unsigned k=0;k<SW_KINDS;k++){
        const SwMaterial *m=&swMat[k];
        assert(m->key==charts[k].key);
        load(argv[1],m->key);
        chart(charts[k].x,charts[k].y);
        plan.courses=m->form==SW_TILES;
        plan.panels=m->form==SW_DOOR;
        plan.trim=m->form==SW_CASTLE ? 3 : m->form==SW_ORNAMENT ? 2 : m->form==SW_TRIM;
        unsigned tilted=0,above=0,count=0;
        swPrepareTilt(&mesh,&plan,gradient);
        plan.tilts=&tilted;
        for(int f=0;f<(int)mesh.faces;f++)
            swFace(&mesh,&plan,map,f,m->height,vertices+plan.vpf*f,indices+plan.ipf*f);
        float peak=0,maximum=0;
        for(int j=0;j<plan.vertices;j++){
            const SwVertex *v=vertices+j;
            float mm=-1000*v->delta[2];
            assert(mm>=0 && mm<=m->height*1000+.001f);
            if(mm>peak) peak=mm;
            above+=mm>charts[k].cut;
            int x=v->normal[3]-127,y=v->tangent[3]-127;
            float slope=(x*x+y*y)*SW_SLOPE*SW_SLOPE;
            if(slope>maximum) maximum=slope;
            count+=x || y;
        }
        assert(tilted==count && count>0 && above>0 && above<(unsigned)plan.vertices);
        assert(maximum<=.08001f);
        if(sections){
            section(m,0,.2295); section(m,1,.0382); section(m,2,-.3237);
            continue;
        }
        printf("%08x,%u,%d,%d,%u,%u,%.1f,%.3f,%.3f\n",m->key,mesh.faces,plan.vertices,
               plan.indices/3,tilted,above,charts[k].cut,peak,atan(sqrt(maximum))*57.295779513);
    }
}
