/* Synthetic 3.5 m x 1.5 m roof, real L8 mip 2. Axis +X follows V, -Y
   spans U and +Z is lift. The original chart covers 1.75 courses. Move
   it by one course per phase, preserving pitch and sampling density. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "stone_mesh.h"
#include "stone_rim.h"

#define CHECK(c) do { if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);exit(1);} } while(0)
enum { NX=12, NY=9, DIV=16, CUTS=128, PHASES=4, GX=NX*DIV, GY=NY*DIV };
static const float amp=.035f;
static SwInput src;
static SwPlan plan;
static SwVertex vertices[SW_NV];
static SwU16 indices[SW_NI];
static SwGrad gradient[SW_LIMIT];
static SwU8 map[SW_SIDE*SW_SIDE];
static unsigned projected,tilts,raised;
static int other;

static void heightmap(const char *name){
    unsigned h[5];
    FILE *f=fopen(name,"rb");
    CHECK(f && sizeof h==20 && fread(h,4,5,f)==5 && h[0]==0x31304448 &&
          h[1]==1024 && h[2]==1024 && h[3]==50 && h[4]==11);
    CHECK(!fseek(f,0,SEEK_END) && ftell(f)==1398121);
    CHECK(!fseek(f,20+1024*1024+512*512,SEEK_SET));
    CHECK(fread(map,1,sizeof map,f)==sizeof map && !fclose(f));
#ifdef SW_CLAY_PROFILE
    CHECK(swClayPrepare(map));
#else
    swPrepareMap(0xfc1f7b74u,map);
#endif
}
static double cpu_ms(void){
    struct timespec ts;
    CHECK(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&ts));
    return ts.tv_sec*1000.+ts.tv_nsec*1.e-6;
}
static double build(int phase){
    memset(&src,0,sizeof src);
    for(int y=0;y<=NY;++y)for(int x=0;x<=NX;++x){
        SwVertex *v=src.v+src.count++;
        v->p[0]=1.5f*y/NY;
        v->p[1]=-3.5f*((float)x/NX);
        v->p[3]=1;
        v->uv[0]=((float)x/NX)/16;
        v->uv[1]=v->p[0]/16*(.4375f/1.5f)+phase/64.f;
        v->normal[0]=v->normal[1]=127;v->normal[2]=254;
        v->tangent[0]=v->tangent[2]=127;
        v->light=.25f+.5f*v->p[0];
        memset(v->color,255,4);
    }
    for(int y=0;y<NY;++y)for(int x=0;x<NX;++x){
        int a=y*(NX+1)+x,b=a+NX+1;
        SwU16 list[6]={a,a+1,b,b,a+1,b+1};
        if(other){
            SwU16 opposite[6]={a,a+1,b+1,a,b+1,b};
            memcpy(list,opposite,sizeof list);
        }
        memcpy(src.ix+3*src.faces,list,sizeof list);
        src.faces+=2;
    }
    projected=tilts=raised=0;
    double start=cpu_ms();
    CHECK(swPlan(&src,&plan) && plan.div==DIV && src.faces==216);
    CHECK(plan.vertices==33048 && plan.indices==3*55296 && swDist2(&plan,src.v[0].p)==0);
#ifdef SW_CLAY_PROFILE
    plan.courses=SW_CLAY_PROFILE;
#else
    plan.courses=1;
#endif
    plan.overhang=&projected;
    plan.tilts=&tilts;
    swRimBoundaries(&src,plan.exposed);
    swPrepareTilt(&src,&plan,gradient);
    for(int f=0;f<(int)src.faces;++f)
        raised+=swFace(&src,&plan,map,f,amp,vertices+plan.vpf*f,indices+plan.ipf*f);
    return cpu_ms()-start;
}

typedef struct { double t,x,z; } Hit;
typedef struct { Hit a,b; } Segment;
static double lateral[SW_NV];
static Hit point[SW_NV];
static double cutpos(int cut){return 3500.*(cut+(other?.819:.431))/CUTS;}
typedef struct {
    int seams,folds,segments;
    double mean_deg,peak_deg,peak_mm;
} Report;

/* Original lattice addresses match copies even at the displaced first
   strip. No quantization of positions or omission of boundary vertices. */
static void validate_vertices(Report *r){
    static int at[(GX+1)*(GY+1)];
    memset(at,0,sizeof at);
    unsigned tilted=0;
    int n=0;
    for(int f=0;f<(int)src.faces;++f){
        const SwU16 *ix=src.ix+3*f;
        for(int j=0;j<=DIV;++j)for(int i=0;i+j<=DIV;++i,++n){
            int w[3]={DIV-i-j,i,j},u=0,v=0;
            for(int k=0;k<3;++k){
                u+=w[k]*(ix[k]%(NX+1));
                v+=w[k]*(ix[k]/(NX+1));
            }
            CHECK(n<plan.vertices && u>=0 && u<=GX && v>=0 && v<=GY);
            int *prev=at+v*(GX+1)+u;
            const SwVertex *a=vertices+n;
            if(*prev){
                CHECK(!memcmp(vertices+*prev-1,a,sizeof *a));
                ++r->seams;
            }else *prev=n+1;
            Hit p={1000.*a->p[0],1000.*((double)a->p[0]+a->delta[0]),1000.*a->delta[2]};
            CHECK(a->delta[1]==0 && p.t>=0 && p.t<=1500.001);
            CHECK(p.x>=-16.001 && p.x<=p.t+.0001 && p.z>=0 && p.z<=35.001);
            if(!u || u==GX || !v || v==GY)CHECK(p.x==p.t && p.z==0);
            point[n]=p;
            lateral[n]=-1000.*a->p[1];
            CHECK(lateral[n]>=0 && lateral[n]<=3500.001);
            double cut=lateral[n]*CUTS/3500.-(other?.819:.431);
            CHECK(fabs(cut-round(cut))>1.e-5);
            double slope=hypot(a->normal[3]-127,a->tangent[3]-127)*SW_SLOPE;
            double deg=atan(slope)*180./acos(-1.);
            tilted+=slope>0;
            r->peak_mm=fmax(r->peak_mm,p.z);
            r->peak_deg=fmax(r->peak_deg,deg);
            r->mean_deg+=deg;
        }
    }
    CHECK(n==plan.vertices && n-r->seams==(GX+1)*(GY+1));
    CHECK(tilted==tilts && tilted>0);
    r->mean_deg/=n;
}

static Segment lines[CUTS][4*GY];
static int counts[CUTS];
static Hit interpolate(int a,int b,double y){
    if(lateral[a]>lateral[b]){int k=a;a=b;b=k;}
    double u=(y-lateral[a])/(lateral[b]-lateral[a]),v=1-u;
    CHECK(u>0 && u<1);
    Hit p=point[a],q=point[b];
    return (Hit){v*p.t+u*q.t,v*p.x+u*q.x,v*p.z+u*q.z};
}
static void intersect(Report *r){
    static unsigned char used[SW_NV];
    memset(used,0,sizeof used);
    memset(counts,0,sizeof counts);
    double total=0;
    for(int i=0;i<plan.indices;i+=3){
        const SwU16 *ix=indices+i;
        for(int k=0;k<3;++k){
            CHECK(ix[k]<plan.vertices && ix[k]/plan.vpf==i/plan.ipf);
            used[ix[k]]=1;
        }
        Hit a=point[ix[0]],b=point[ix[1]],c=point[ix[2]];
        double y=lateral[ix[0]],dy=lateral[ix[1]]-y,ey=lateral[ix[2]]-y;
        double area=dy*(c.t-a.t)-ey*(b.t-a.t);
        CHECK(area>0);
        total+=.5*area;
        double nx=dy*(c.z-a.z)-ey*(b.z-a.z);
        double ny=(b.z-a.z)*(c.x-a.x)-(c.z-a.z)*(b.x-a.x);
        double nz=dy*(c.x-a.x)-ey*(b.x-a.x);
        CHECK(nx*nx+ny*ny+nz*nz>1.e-12);
        /* A return face can point down only at the projecting first strip. */
        if(nz<0)CHECK(fmin(a.t,fmin(b.t,c.t))<2.);
        r->folds+=nz<0;
        double lo=y+fmin(0,fmin(dy,ey)),hi=y+fmax(0,fmax(dy,ey));
        int first=(int)ceil(lo*CUTS/3500.-(other?.819:.431));
        for(int cut=first;cut<CUTS && cutpos(cut)<hi;++cut){
            CHECK(cut>=0 && counts[cut]<4*GY);
            double q=cutpos(cut);
            int n=0;
            Hit hits[2];
            for(int k=0;k<3;++k){
                int s=ix[k],t=ix[(k+1)%3];
                if((lateral[s]<q)==(lateral[t]<q))continue;
                CHECK(n<2);
                hits[n++]=interpolate(s,t,q);
            }
            CHECK(n==2 && hits[0].t!=hits[1].t);
            int flip=hits[0].t>hits[1].t;
            lines[cut][counts[cut]++]=(Segment){hits[flip],hits[1-flip]};
        }
    }
    CHECK(fabs(total-3500.*1500.)<.1);
    for(int i=0;i<plan.vertices;++i)CHECK(used[i]);
}
static int order(const void *p,const void *q){
    double a=((const Segment*)p)->a.t,b=((const Segment*)q)->a.t;
    return (a>b)-(a<b);
}
static void emit(FILE *out,int phase,Report *r){
    for(int cut=0;cut<CUTS;++cut){
        Segment *line=lines[cut];
        CHECK(counts[cut]>0);
        qsort(line,counts[cut],sizeof *line,order);
        Hit prev={0};
        for(int k=0;k<counts[cut];++k){
            Hit a=line[k].a,b=line[k].b;
            CHECK(a.t==prev.t && a.x==prev.x && a.z==prev.z && a.t<b.t);
            CHECK(fprintf(out,"%d,%d,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f\n",
                phase,cut,cutpos(cut),a.t,a.x,a.z,b.t,b.x,b.z)>0);
            prev=b;
        }
        CHECK(fabs(prev.t-1500.)<.001 && prev.x==prev.t && prev.z==0);
        r->segments+=counts[cut];
    }
}
int main(int argc,char **argv){
    CHECK(argc==3 || (argc==4 && !strcmp(argv[3],"--other")));
    other=argc==4;
    heightmap(argv[1]);
    FILE *out=fopen(argv[2],"wx");
    CHECK(out);
    CHECK(fprintf(out,"roof-%d,4,128,216,33048,55296,35,1500,3500,1.75\n"
                "phase,cut,y,t0,x0,z0,t1,x1,z1\n",1+other)>0);
    for(int phase=0;phase<PHASES;++phase){
        Report r={0};
        double elapsed=build(phase);
        validate_vertices(&r);
        intersect(&r);
        emit(out,phase,&r);
        printf("{\"phase\":%d,\"tilts\":%u,\"mean_deg\":%.6f,\"peak_deg\":%.6f,"
               "\"peak_mm\":%.6f,\"raised\":%u,\"projected\":%u,\"seams\":%d,"
               "\"folds\":%d,\"segments\":%d,\"build_ms\":%.6f}\n",
               phase,tilts,r.mean_deg,r.peak_deg,r.peak_mm,raised,projected,
               r.seams,r.folds,r.segments,elapsed);
    }
    CHECK(!fclose(out));
    return 0;
}
