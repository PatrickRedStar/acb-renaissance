/* The fixture is the unmodified chart and L8 mip-2 loader shared with tests/profiles.c. */
#include "profile_grid.h"
#include <time.h>

static SwVertex old[SW_NV];
static SwU16 oldix[SW_NI];
static int point[SW_NV];
static volatile double keep;
static const double deg=57.29577951308232;

static void check_modes(void) {
    int step=0;
    for (unsigned k=0;k<SW_KINDS;++k) {
        const SwMaterial *m=swMat+k;
        int mode=swPanelMode(m,1);
        assert(swPanelMode(m,0)==(m->form==SW_DOOR));
        if (mode==2) {
            step++;
            assert((m->normal==0x678e2727u && m->key==0xf1349b86u) ||
                   (m->normal==0xaa5cbaedu && m->key==0x0567e7f1u));
            SwMaterial wrong=*m;
            wrong.normal^=1;
            assert(swPanelMode(&wrong,1)==1);
        } else assert(mode==(m->form==SW_DOOR));
    }
    assert(step==2);
    float prev=0;
    for (int i=0;i<=65536;++i) {
        float u=i/65536.f,x=swPanelSteps(u);
        assert(isfinite(x) && x>=prev && x<=1);
        if(u<=.56f) assert(x==0);
        if(u>=.78f) assert(x==1);
        prev=x;
    }
    assert(fabsf(swPanelSteps(.635f)-.4f)<1e-6f);
    assert(fabsf(swPanelSteps(.695f)-.5f)<1e-6f);
}
static void build(const SwMaterial *m,int steps) {
    plan.panels=swPanelMode(m,steps);
    assert(plan.panels==1+steps);
    for (int f=0;f<(int)mesh.faces;++f)
        assert(swFace(&mesh,&plan,map,f,m->height,vertices+plan.vpf*f,indices+plan.ipf*f)==0);
}
static int compare_double(const void *p,const void *q) {
    double a=*(const double*)p,b=*(const double*)q;
    return (a>b)-(a<b);
}
static void benchmark(const SwMaterial *m) {
    enum {RUNS=21};
    double ms[2][RUNS];
    for(int r=0;r<RUNS;++r) for(int j=0;j<2;++j) {
        int k=(r+j)%2;
        clock_t t=clock();
        build(m,k);
        ms[k][r]=(clock()-t)*1000./CLOCKS_PER_SEC;
        keep+=vertices[plan.vertices/2+3].delta[2];
    }
    for(int k=0;k<2;++k) qsort(ms[k],RUNS,sizeof(double),compare_double);
    printf(", \"median_build_ms\":[%.4f,%.4f]",ms[0][RUNS/2],ms[1][RUNS/2]);
}
static void compare(unsigned k, const char *path,int time_it) {
    const SwMaterial *m=&swMat[k];
    assert(m->key==0xf1349b86u || m->key==0x0567e7f1u);
    assert(charts[k].key==m->key);
    load(path,m->key);
    int nx=charts[k].x,ny=charts[k].y;
    chart(nx,ny);
    int d=plan.div, cols=nx*d+1,rows=ny*d+1;
    assert(cols*rows<=SW_NV);
    swPrepareTilt(&mesh,&plan,gradient);
    build(m,0);
    memcpy(old,vertices,sizeof old);
    memcpy(oldix,indices,sizeof oldix);
    build(m,1);
    assert(!memcmp(oldix,indices,plan.indices*sizeof(*indices)));
    int unique=0,stitches=0,pinned=0,changed=0,mm1=0,rising=0,falling=0,angle_changed=0;
    int cuts[2][3]={{0}},tilted[2]={0};
    double movement=0,peak_delta=0,peak[2]={0},angle_sum=0,angle_max=0,max_deg[2]={0};
    memset(point,0,sizeof point);
    for (unsigned face=0;face<mesh.faces;++face) {
        const SwU16 *t=mesh.ix+3*face;
        int first=face*plan.vpf,j=first;
        for(int y=0;y<=d;++y) for(int x=0;x<=d-y;++x,++j) {
            int b[3]={d-x-y,x,y},gx=0,gy=0;
            for(int q=0;q<3;q++) {
                gx+=b[q]*(t[q]%(nx+1)); gy+=b[q]*(t[q]/(nx+1));
            }
            int key=gy*cols+gx;
            assert(key>=0 && key<cols*rows);
            if(point[key]) {
                int last=point[key]-1;
                assert(!memcmp(old+last,old+j,sizeof(SwVertex)));
                assert(!memcmp(vertices+last,vertices+j,sizeof(SwVertex)));
                ++stitches;
                continue;
            }
            point[key]=j+1;
            ++unique;
            const SwVertex *v[2]={old+j,vertices+j};
            SwVertex same=*v[1];
            same.normal[3]=v[0]->normal[3];
            same.tangent[3]=v[0]->tangent[3];
            same.delta[2]=v[0]->delta[2];
            assert(!memcmp(&same,v[0],sizeof(SwVertex)));
            int edge=!gx || gx==cols-1 || !gy || gy==rows-1;
            pinned+=edge;
            double mm[2],sx[2],sy[2];
            for(int version=0;version<2;version++) {
                const SwVertex *p=v[version];
                double height=mm[version]=-1000.*p->delta[2];
                assert(height>=0 && height<=1000*m->height+.001);
                assert(p->delta[0]==0 && p->delta[1]==0);
                peak[version]=fmax(peak[version],height);
                cuts[version][0]+=height>6.;
                cuts[version][1]+=height>charts[k].cut;
                cuts[version][2]+=height>10.;
                double a=sx[version]=(p->normal[3]-127)*SW_SLOPE;
                double b_=sy[version]=(p->tangent[3]-127)*SW_SLOPE;
                if(edge) assert(!height && !a && !b_);
                assert(fabs(a)<.20001 && fabs(b_)<.20001);
                tilted[version]+=a!=0 || b_!=0;
                max_deg[version]=fmax(max_deg[version],deg*atan(hypot(a,b_)));
            }
            double delta=mm[1]-mm[0],abs_delta=fabs(delta);
            changed+=abs_delta>1e-5;
            rising+=delta>1e-5;
            falling+=delta< -1e-5;
            mm1+=abs_delta>=1;
            movement+=abs_delta;
            peak_delta=fmax(peak_delta,abs_delta);
            double dot=1+sx[0]*sx[1]+sy[0]*sy[1];
            double cross=hypot(hypot(sx[0]-sx[1],sy[0]-sy[1]),sx[0]*sy[1]-sx[1]*sy[0]);
            double da=deg*atan2(cross,dot);
            angle_changed+=da>0;
            angle_sum+=da;
            angle_max=fmax(angle_max,da);
        }
        assert(j==first+plan.vpf);
    }
    assert(unique==cols*rows && stitches==plan.vertices-unique);
    assert(pinned==2*(cols+rows-2) && rising>0 && falling>0 && angle_changed>0);
    assert(cuts[1][1]>0 && cuts[1][1]<unique);
    build(m,0);
    assert(!memcmp(old,vertices,plan.vertices*sizeof(*old)));
    printf("{\"key\":\"%08x\",\"triangles\":%d,\"entries\":%d,\"unique\":%d,\"stitches\":%d,"
           "\"pinned\":%d,\"changed\":%d,\"rising\":%d,\"falling\":%d,\"at_least_1mm\":%d,"
           "\"mean_abs_mm\":%.5f,\"peak_abs_mm\":%.5f,\"peak_mm\":[%.4f,%.4f],"
           "\"above_6mm\":[%d,%d],\"above_%.0fmm\":[%d,%d],\"above_10mm\":[%d,%d],"
           "\"tilted\":[%d,%d],\"slope_changed\":%d,\"mean_angle_change_deg\":%.5f,"
           "\"max_angle_change_deg\":%.5f,\"max_deg\":[%.4f,%.4f]",
           m->key,plan.indices/3,plan.vertices,unique,stitches,pinned,changed,rising,falling,mm1,
           movement/unique,peak_delta,peak[0],peak[1],cuts[0][0],cuts[1][0],charts[k].cut,
           cuts[0][1],cuts[1][1],cuts[0][2],cuts[1][2],tilted[0],tilted[1],angle_changed,
           angle_sum/unique,angle_max,max_deg[0],max_deg[1]);
    if(time_it) benchmark(m);
    puts("}");
}
int main(int argc,char **argv) {
    assert(argc==2 || (argc==3 && !strcmp(argv[2],"--time")));
    check_modes();
    for(unsigned k=0;k<SW_KINDS;k++)
        if(swPanelMode(swMat+k,1)==2) compare(k,argv[1],argc==3);
    return 0;
}
