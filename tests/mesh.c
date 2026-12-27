/* Standalone CPU checks. Build with cc -std=c11 -O2 tests/mesh.c -lm -o mesh
   Run ./mesh [path/to/w_0ee03349.tex [new_dump.bin]]. No game required.
   The optional native little-endian dump stores two u32 counts (vertices,
   indices), eight f32 per vertex (XYZ, delta XYZ, raw UV), then u16 indices. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../next/surfaces/stone_mesh.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
enum { X=7, Z=2, W=X*SW_DIV, H=Z*SW_DIV, S=SW_SIDE };
_Static_assert(SW_FACES==2*X*Z && S==256, "fixture requires 28 faces and a 256-square mip");
static const float amp=.020f;
static SwVertex v[SW_NV];
static SwU16 ix[SW_NI];
static SwU8 map[S*S];

static SwInput wall(void) {
    SwInput m={0}; m.faces=SW_FACES;
    for (int z=0;z<=Z;z++) for (int x=0;x<=X;x++) {
        SwVertex *a=&m.v[m.count++];
        a->p[0]=(float)x; a->p[2]=(float)z; a->p[3]=-1;
        a->uv[0]=(x-3)/64.f; a->uv[1]=(1-z)/64.f;
        a->normal[0]=a->normal[2]=127; /* outward face normal (0,-1,0) */
        a->tangent[0]=254; a->tangent[1]=a->tangent[2]=127;
        a->normal[3]=(SwU8)(12+19*x+9*z);
        a->tangent[3]=(SwU8)(230-13*x-6*z);
        a->light=(x+2*z)/16.f;
    }
    int j=0;
    for (int z=0;z<Z;z++) for (int x=0;x<X;x++) {
        SwU16 a=(SwU16)(z*(X+1)+x), b=a+1, c=a+X+1, d=c+1;
        m.ix[j++]=a; m.ix[j++]=b; m.ix[j++]=c;
        m.ix[j++]=c; m.ix[j++]=b; m.ix[j++]=d;
    }
    return m;
}

static void test_plan(const SwInput *src, const SwPlan *p) {
    int outer=0, shared=0;
    for (int f=0;f<SW_FACES;f++) {
        int x=f/2%X, z=f/2/X;
        int want=(f&1)? (x==X-1)+2*(z==Z-1) : 2*(x==0)+4*(z==0);
        CHECK(p->border[f]==want);
        for (int i=0;i<3;i++) {
            if (want&(1<<i)) outer++; else shared++;
        }
    }
    CHECK(outer==18 && shared==66);
    CHECK(p->lo[0]==0 && p->lo[1]==0 && p->lo[2]==0);
    CHECK(p->hi[0]==X && p->hi[1]==0 && p->hi[2]==Z);
    CHECK(swDist2(p,(float[3]){4,0,1})==0);
    CHECK(swDist2(p,(float[3]){7,-3,2})==9);
    CHECK(swDist2(p,(float[3]){-2,3,6})==29);
    CHECK(swDist2(p,(float[3]){NAN,0,0})>1e10f);
    CHECK(swDist2(p,(float[3]){0,INFINITY,0})>1e10f);
    SwPlan tmp;
    SwInput t;
#define INVALID(change) do { t=*src; change; CHECK(!swPlan(&t,&tmp)); } while (0)
    INVALID(t.count=2);
    INVALID(t.count=SW_LIMIT+1);
    INVALID(t.ix[0]=(SwU16)t.count);
    INVALID(t.ix[0]=65535);
    INVALID(t.ix[0]=t.ix[2]);
    INVALID(t.v[0].p[0]=NAN);
    INVALID(t.v[0].p[1]=-1025);
    INVALID(t.v[0].p[3]=0);
    INVALID(t.v[0].p[3]=1); /* opposite tangent handedness on one face */
    INVALID(t.v[0].uv[1]=INFINITY);
    INVALID(t.v[0].uv[0]=-1.01f);
    INVALID(t.v[0].light=-.01f);
    INVALID(t.v[0].light=NAN);
    INVALID(t.v[0].normal[1]=127);
    INVALID(t.v[0].normal[0]=255);
    INVALID(t.v[0].p[0]=.5f; t.v[0].p[2]=.5f); /* collinear */
    INVALID(t.ix[3]=1; t.ix[4]=8); /* inconsistent winding */
    INVALID(t.ix[81]=1; t.ix[82]=8); /* third face on the diagonal */
#undef INVALID
    /* Split the bottom-left diagonal by duplicating its UV island. */
    t=*src;
    for (int i=0;i<3;i++) {
        t.v[t.count]=src->v[t.ix[i]];
        t.v[t.count].uv[0]+=.021f;
        t.ix[i]=(SwU16)t.count++;
    }
    CHECK(swPlan(&t,&tmp));
    CHECK(tmp.border[0]==7 && (tmp.border[1]&4));
    memset(map,255,sizeof map);
    for (int f=0;f<2;f++) swFace(&t,&tmp,map,f,amp,v+f*SW_VPF,ix+f*SW_IPF);
    for (int k=0;k<2*SW_VPF;k++)
        if (fabs(v[k].p[0]+v[k].p[2]-1)<1e-6) CHECK(v[k].delta[1]==0);
}

/* Independent, double-precision periodic interpolation for both input maps. */
static double tap(int i,int j) {
    return map[((j%S+S)%S)*S+(i%S+S)%S]/255.;
}
static double height(double u,double t) {
    double x=u*16*S-.5,y=t*16*S-.5;
    int a=(int)floor(x),b=(int)floor(y);
    x-=a; y-=b;
    return (1-y)*((1-x)*tap(a,b)+x*tap(a+1,b))+
               y*((1-x)*tap(a,b+1)+x*tap(a+1,b+1));
}
static double ease(double a) {
    return a<=0?0:a>=1?1:a*a*(3-2*a);
}
static void test_map(void) {
    for (int y=0;y<S;y++) for (int x=0;x<S;x++)
        map[y*S+x]=(SwU8)((x*29+y*17+x*y)%256);
    for (int y=-S-1;y<=S+1;y+=7) for (int x=-2*S;x<=S;x+=5) {
        float u=(x+.125f)/(16*S), t=(y+.75f)/(16*S);
        CHECK(fabs(swMap(map,u,t)-height(u,t))<2e-7);
        CHECK(swMap(map,u,t)==swMap(map,u+1/16.f,t-2/16.f));
    }
    CHECK(fabs(swMap(map,0,0)-height(0,0))<2e-7);
    CHECK(fabs(swMap(map,-.5f/(16*S),-.5f/(16*S))-tap(-1,-1))<2e-7);
}

static void build(const SwInput *m,const SwPlan *p,float scale) {
    for (int f=0;f<SW_FACES;f++)
        swFace(m,p,map,f,scale,v+f*SW_VPF,ix+f*SW_IPF);
}

static int corner(int id) {
    CHECK(id>=0 && id<SW_NV);
    const SwVertex *a=&v[id];
    CHECK(isfinite(a->p[0]) && isfinite(a->p[2]));
    int x=(int)lround(a->p[0]*SW_DIV),z=(int)lround(a->p[2]*SW_DIV);
    CHECK(x>=0 && x<=W && z>=0 && z<=H);
    return z*(W+1)+x;
}

static void verify(const SwInput *m,const SwPlan *p,const char *label) {
    static int unique[(W+1)*(H+1)];
    static unsigned char seen[W*H*2], used[SW_NV];
    memset(unique,0,sizeof unique);
    memset(seen,0,sizeof seen);
    memset(used,0,sizeof used);
    memset(v,0xff,sizeof v);
    memset(ix,0xff,sizeof ix);
    build(m,p,amp);
    double maxh=0, projected=0, surface=0;
    int pairs=0;
    for (int n=0;n<SW_NV;n++) {
        int id=corner(n), x=id%(W+1), z=id/(W+1);
        const SwVertex *a=v+n;
        double u=(double)x/SW_DIV,t=(double)z/SW_DIV;
        CHECK(fabs(a->p[0]-u)<1e-6 && a->p[1]==0 && fabs(a->p[2]-t)<1e-6 && a->p[3]==-1);
        CHECK(fabs(a->uv[0]-(u-3)/64)<1e-8 && fabs(a->uv[1]-(1-t)/64)<1e-8);
        CHECK(fabs(a->light-(u+2*t)/16)<1e-7);
        CHECK(a->normal[0]==127 && a->normal[1]==0 && a->normal[2]==127);
        CHECK(a->tangent[0]==254 && a->tangent[1]==127 && a->tangent[2]==127);
        CHECK(a->normal[3]==12+(19*x+9*z+SW_DIV/2)/SW_DIV);
        CHECK(a->tangent[3]==230-(13*x+6*z+(SW_DIV-1)/2)/SW_DIV);
        CHECK(fabs(a->delta[0])<1e-8 && fabs(a->delta[2])<1e-8);
        int dx=x%SW_DIV,dz=z%SW_DIV;
        int pin=x==0 || x==W || z==0 || z==H || (!dx && !dz);
        int rim=x==1 || x==W-1 || z==1 || z==H-1 ||
                (!dx && (dz==1 || dz==SW_DIV-1)) || (!dz && (dx==1 || dx==SW_DIV-1)) ||
                (dx==1 && dz==SW_DIV-1) || (dz==1 && dx==SW_DIV-1);
        double h=height(a->uv[0],a->uv[1]);
        double expected=ease((h-.50)*2.0)*amp*(pin?0.:rim?.5:1.);
        CHECK(fabs(-a->delta[1]-expected)<1e-7);
        if (pin) CHECK(a->delta[1]==0);
        if (-a->delta[1]>maxh) maxh=-a->delta[1];
        if (unique[id]) {
            /* Independently generated copies of each shared point must agree. */
            CHECK(memcmp(a,v+unique[id]-1,sizeof *a)==0);
            pairs++;
        } else unique[id]=n+1;
    }
    CHECK(pairs==SW_NV-(W+1)*(H+1));
    for (int k=0;k<SW_NI;k+=3) {
        int x[3],z[3],xmin=W,zmin=H;
        for (int j=0;j<3;j++) {
            int n=ix[k+j];
            CHECK(n<SW_NV && n/SW_VPF==k/SW_IPF);
            used[n]=1;
            int id=corner(n);
            x[j]=id%(W+1); z[j]=id/(W+1);
            if (x[j]<xmin) xmin=x[j];
            if (z[j]<zmin) zmin=z[j];
        }
        CHECK(xmin<W && zmin<H);
        int shape=0;
        for (int j=0;j<3;j++) {
            CHECK(x[j]<=xmin+1 && z[j]<=zmin+1);
            shape|=1<<((x[j]-xmin)+2*(z[j]-zmin));
        }
        CHECK(shape==7 || shape==14);
        CHECK(!seen[2*(zmin*W+xmin)+(shape==14)]++);
        double e[2][3];
        for (int i=0;i<2;i++) for (int j=0;j<3;j++) {
            const SwVertex *a=v+ix[k], *b=v+ix[k+1+i];
            e[i][j]=(double)b->p[j]-a->p[j]+b->delta[j]-a->delta[j];
        }
        double cx=e[0][1]*e[1][2]-e[0][2]*e[1][1];
        double cy=e[0][2]*e[1][0]-e[0][0]*e[1][2];
        double cz=e[0][0]*e[1][1]-e[0][1]*e[1][0];
        CHECK(cy<0);
        projected-=cy*.5;
        surface+=sqrt(cx*cx+cy*cy+cz*cz)*.5;
    }
    for (int i=0;i<SW_NV;i++) CHECK(used[i]);
    for (size_t i=0;i<sizeof seen;i++) CHECK(seen[i]==1);
    CHECK(fabs(projected-X*Z)<1e-5 && surface>=projected);
    CHECK(maxh<=amp+1e-7);
    printf("%s: %d vertices, %d triangles, %d matched copies, projected %.6f m2, surface %.6f m2, peak %.3f mm\n",
           label,SW_NV,SW_NI/3,pairs,projected,surface,maxh*1000);
}

static void read_mip(const char *path) {
    static const unsigned char expected[20]={'H','D','0','1',0,4,0,0,0,4,0,0,50,0,0,0,11,0,0,0};
    unsigned char h[20];
    FILE *f=fopen(path,"rb"); CHECK(f);
    CHECK(fread(h,1,sizeof h,f)==sizeof h && memcmp(h,expected,sizeof h)==0);
    CHECK(fseek(f,20L+1024*1024+512*512,SEEK_SET)==0);
    CHECK(fread(map,1,sizeof map,f)==sizeof map);
    CHECK(fclose(f)==0);
}
static void dump(const char *path) {
    const uint32_t count[2]={SW_NV,SW_NI};
    const uint16_t endian=1;
    CHECK(*(const unsigned char*)&endian==1 && sizeof(float)==4);
    FILE *f=fopen(path,"wbx"); CHECK(f);
    CHECK(fwrite(count,4,2,f)==2);
    for (int i=0;i<SW_NV;i++) {
        const SwVertex *a=v+i;
        float row[8]={a->p[0],a->p[1],a->p[2],a->delta[0],a->delta[1],a->delta[2],a->uv[0],a->uv[1]};
        CHECK(fwrite(row,sizeof row,1,f)==1);
    }
    CHECK(fwrite(ix,2,SW_NI,f)==SW_NI);
    CHECK(fclose(f)==0);
}
static double cpu_us(void) {
    struct timespec t;
    CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0);
    return t.tv_sec*1e6+t.tv_nsec/1000.;
}
static void benchmark(const SwInput *m,const SwPlan *p) {
    enum { RUNS=15 };
    double us[RUNS],sum=0;
    for (int i=0;i<RUNS;i++) {
        double start=cpu_us();
        build(m,p,amp);
        double dt=cpu_us()-start;
        sum+=v[(i*737)%SW_NV].delta[1]+ix[(i*797)%SW_NI];
        int j=i;
        while (j>0 && us[j-1]>dt) { us[j]=us[j-1]; j--; }
        us[j]=dt;
    }
    CHECK(sum>0);
    printf("CPU generation only, median of %d runs: %.2f us/face (mean), %.3f ms/mesh\n",
           RUNS,us[RUNS/2]/SW_FACES,us[RUNS/2]/1000.);
}
int main(int argc,char **argv) {
    if (argc>3) { fprintf(stderr,"usage: %s [HD01_L8_file [new_dump.bin]]\n",argv[0]); return 2; }
    SwInput m=wall(), original=m;
    SwPlan p;
    CHECK(swPlan(&m,&p));
    test_plan(&m,&p);
    test_map();
    verify(&m,&p,"synthetic");
    memset(map,255,sizeof map);
    verify(&m,&p,"white");
    build(&m,&p,0);
    for (int i=0;i<SW_NV;i++) CHECK(v[i].delta[1]==0);
    memset(map,0,sizeof map);
    verify(&m,&p,"black");
    if (argc>=2) { read_mip(argv[1]); verify(&m,&p,"HD01 mip2"); }
    else { test_map(); build(&m,&p,amp); }
    if (argc==3) dump(argv[2]);
    benchmark(&m,&p);
    CHECK(memcmp(&m,&original,sizeof m)==0);
    puts("PASS");
    return 0;
}
