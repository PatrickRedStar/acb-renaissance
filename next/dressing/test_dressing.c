/* CPU-only fixture. cc -std=c11 -O2 test_dressing.c -lm -o test_dressing */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define CHECK(v) do { if (!(v)) {fprintf(stderr,"line %d: %s\n",__LINE__,#v);exit(1);} } while (0)
typedef uint32_t DWORD;
typedef struct { float p[3]; DWORD n,t,c,uv,ao; } V;
static float sinf_(float t) { return sinf(t); }
static int nbn,probes;
static int covered(const float *w,float x,float y,float z,float h) {
    CHECK(w && x>=-4 && y>=-8 && z>=-1 && h>0 && h<.35f);
    probes++;
    return 1;
}
#define ND_TEST
#include "dressing.h"
enum { GRASS=5000, START=GRASS*5, END=27000, SLOTS=ND_LIMIT*ND_FLOWER };
static V original[END], data[END], copy[END];
static float world[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static void roots(int kind) {
    /* Seed each bin with one eligible blade. Negative coordinates, a sloping
       plane and duplicate candidates exercise the real root selection. */
    memset(original,0xbd,sizeof original);
    for (int i=0;i<ND_SAMPLES;i++) {
        V *p=original+i*5;
        int k=i%16,flower=kind<0 ? (k&1):kind;
        int found=0;
        for(int step=0;step<220;step++) {
            float x=-4+(k%4)+.065f+.00390625f*step;
            float y=-8+(k/4)+.65f;
            float z=.03125f*x-.0625f*y;
            for(int j=0;j<5;j++) {
                p[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                    (z+(j==4?.212f:-.015f))*262136.f},0xb1fe7f7f,0x337f7ffe,
                    0xffe6d3bc,0x663344ab,0x93950000};
            }
            NdRoot r;
            if(ndRoot(&r,p,-1,-2)==k && r.blossom==flower){found=1;break;}
        }
        CHECK(found);
    }
}
static int generate(int capacity) {
    memcpy(data,original,sizeof data);
    int n=ndBuild(data,capacity,GRASS,-1,-2,world);
    CHECK(n>=0 && n<=SLOTS && (capacity<START ? n==0:START+5*n<=capacity));
    CHECK(!memcmp(data,original,START*sizeof *data));
    CHECK(!memcmp(data+START+5*n,original+START+5*n,(END-START-5*n)*sizeof *data));
    return n;
}
static void geometry(int n) {
    static const int indices[]={0,1,2,1,3,2,2,3,4};
    int offset=0;
    for(int k=0;k<ND_LIMIT;k++) {
        NdRoot r;
        CHECK(ndRoot(&r,original+k*5,-1,-2)==k);
        int size=r.blossom ? ND_FLOWER:ND_PEBBLE;
        CHECK(offset+size<=n);
        for(int row=0;row<size;row++) {
            V *p=data+START+5*(offset+row);
            for (int j=0;j<5;j++) {
                V q=p[j];
                CHECK((q.c>>24)==255 && q.t==r.sample.t && q.uv==r.sample.uv);
                CHECK((q.ao&0xffff00ff)==0x93950000 && (q.n>>24)==0xb1);
                float x=q.p[0]/262136.f-r.x, y=q.p[1]/262136.f-r.y, z=q.p[2]/262136.f-r.z;
                CHECK(isfinite(x+y+z) && fabsf(x)<.14f && fabsf(y)<.14f && z>=-.021f && z<.33f);
                float final=z-((q.ao>>8)&255)*(.415f/255.f);
                if (r.blossom) CHECK(final<-.03f);
                else CHECK(final+.32f*hypotf(x,y)<-.001f);
                float l=0;
                for(int s=0;s<3;s++) { float a=((int)(q.n>>(8*s)&255)-127)/127.f; l+=a*a; }
                CHECK(l>.965f && l<1.035f);
            }
            for(int j=0;j<9;j+=3) {
                float a[3],b[3],area2=0;
                for(int s=0;s<3;s++) {
                    a[s]=p[indices[j+1]].p[s]-p[indices[j]].p[s];
                    b[s]=p[indices[j+2]].p[s]-p[indices[j]].p[s];
                }
                for(int s=0;s<3;s++) {
                    int t=(s+1)%3;
                    float c=a[s]*b[t]-a[t]*b[s];
                    area2+=c*c;
                }
                CHECK(area2>1);
            }
        }
        offset+=size;
    }
    CHECK(offset==n);
}
static double cpu(void) {
    struct timespec t;
    CHECK(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
    return t.tv_sec*1e6+t.tv_nsec/1000.;
}
static void variants(void) {
    const unsigned xy[][3]={{728,12,0x096eb110u},{468,7,0x7ff6080eu},{968,20,0xeb4bf304u}};
    for(int kind=0;kind<3;kind++){
        float x=(xy[kind][0]+.25f)/256.f,y=(xy[kind][1]+.25f)/256.f;
        for(int j=0;j<5;j++) {
            data[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                         (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                         0xffe6d3bc,0x663344ab,0x93950000};
        }
        NdRoot root;
        CHECK(ndRoot(&root,data,0,0)>=0 && root.hash==xy[kind][2]);
        CHECK(ndIsHerb(&root)==(kind==2) && root.blossom==(kind!=1));
        for(int i=1;i<ND_MIN_GRASS;i++) memcpy(data+i*5,data,5*sizeof(V));
        int rows=ndBuild(data,END,ND_MIN_GRASS,0,0,world);
        CHECK(rows==(kind==1?ND_PEBBLE:ND_FLOWER));
        const float distance[]={3,6,8};
        float peak[3]={-1,-1,-1};
        for(int i=0;i<rows*5;i++){
            V *v=data+5*ND_MIN_GRASS+i;
            for(int j=0;j<3;j++){
                float h=v->p[2]/262136.f-ndFade(distance[j],1)*((v->ao>>8)&255)*(.415f/255.f);
                if(h>peak[j]) peak[j]=h;
            }
        }
        CHECK(peak[0]>peak[1] && peak[1]>0 && peak[2]<0);
        if (kind==1) CHECK(peak[1]>.30f*peak[0] && peak[1]<.50f*peak[0]);
        printf("dressing %d peak mm %.2f / %.2f / %.2f\n",kind,peak[0]*1000,peak[1]*1000,peak[2]*1000);
    }
}
/* Extremal, crossed radius and height combinations include small flat
   pebbles. Cover all downhill directions with the radial bound. */
static void pebble_fade(void) {
    for(int h=0;h<=32;h++) for(int w=0;w<=32;w++) {
        NdRoot r={0};
        r.hash=ndHash((DWORD)(h*33+w));
        r.radius=.029f+.025f*w/32.f;
        r.height=.019f+.021f*h/32.f;
        V v[5*ND_PEBBLE];
        ndPebble(v,&r,r.radius,.92f*r.radius,r.height,
                 ndRatio(r.hash,12)*6.28318531f,0xc2b8ccu);
        for(int i=0;i<5*ND_PEBBLE;i++){
            float z=v[i].p[2]/262136.f;
            float radius=hypotf(v[i].p[0],v[i].p[1])/262136.f;
            float dz=((v[i].ao>>8)&255)*(.415f/255.f);
            CHECK(dz>0 && z-dz+.32f*radius<-.001f);
            if(i%5==4){
                CHECK(fabsf(z-r.height)<1e-6f);
                CHECK(z-.5f*dz>.28f*z && z-.5f*dz<.50f*z);
            }
        }
    }
}
/* Verify contact and the actual packed normal on all five facets, even
   for narrow stones whose summit is close to an edge in projection. */
static void fracture(void) {
    for(unsigned u=0;u<16384;u++){
        NdRoot r={0};
        r.hash=ndHash(u*2654435761u);
        r.radius=u&1?.054f:.029f;
        r.height=u&2?.019f:.040f;
        V v[ND_PEBBLE*5];
        ndPebble(v,&r,r.radius,(u&4?.65f:.92f)*r.radius,r.height,
                 ndRatio(r.hash,12)*6.28318531f,0xd8b69cu);
        float low=1,high=0;
        for(int i=0;i<5;i++){
            V *q=v+5*i,*next=v+5*((i+1)%5);
            for(int j=0;j<3;j++){
                V *left=q+(j==2?4:2*j+1),*right=next+2*j;
                CHECK(!memcmp(left->p,right->p,sizeof left->p) && left->ao==right->ao);
            }
            float s=q[2].p[2]/262136.f;
            low=fminf(s,low); high=fmaxf(s,high);
            CHECK(q[2].n==q[3].n && q[2].n==q[4].n);
            float dot=0,area=0;
            for(int j=0;j<3;j++){
                int k=(j+1)%3,l=(j+2)%3;
                float a=(q[3].p[k]-q[4].p[k])*(q[2].p[l]-q[4].p[l])-
                        (q[3].p[l]-q[4].p[l])*(q[2].p[k]-q[4].p[k]);
                if(j==2)CHECK(a>0);
                dot+=a*((float)((q[4].n>>(8*j))&255)-127.f)/127.f;
                area+=a*a;
            }
            CHECK(fabsf(dot/sqrtf(area)-1.f)<.008f);
            for(int j=0;j<5;j++){
                float z=q[j].p[2]/262136.f,dz=((q[j].ao>>8)&255)*(.415f/255.f);
                float grade=.32f*hypotf(q[j].p[0],q[j].p[1])/262136.f;
                if(j<2)CHECK(z+grade<-.001f);
                if(j==4)CHECK(z>grade && z-.5f*dz>.28f*z);
                CHECK(z-dz+grade<-.001f);
            }
        }
        CHECK(low>.30f*r.height && high<r.height && high-low>.105f*r.height);
    }
}
/* Match the L0 visibility test in grassy(), including truncation. */
static int blades(float ds,float lod,int count) {
    float r2=17.f*lod,r1=9.f*lod,fr=(r2-ds)/(r2-r1);
    if(fr<=0) return 0;
    return (int)(count*(fr>1 ? 1:fr));
}
static void pressure(void) {
    float step=0;
    for(int tick=0;tick<=600;tick++) {
        float lod=(400+tick)*.001f;
        if(lod>1) lod=1;
        float less=fmaxf(.4f,lod*.98f),more=fminf(1,lod*1.004f);
        float prev=0;
        for(int i=0;i<=850;i++) {
            float ds=i*.01f;
            float fade=ndFade(ds,lod);
            CHECK(fade>=prev && fade<=1);
            if(ds<=4) CHECK(fade==0);
            if(ds>=8) CHECK(fade==1);
            if(lod>=.75f) CHECK(fade==ndFade(ds,1));
            if(fade<1) CHECK(blades(ds,lod,ND_MIN_GRASS)>0);
            float down=ndFade(ds,less),up=ndFade(ds,more);
            CHECK(down>=fade && up<=fade);
            step=fmaxf(step,fmaxf(down-fade,fade-up));
            prev=fade;
        }
    }
    CHECK(step<.014f);
    printf("LOD 0.4-1.0, worst single pressure step %.6f (at most %.2f mm for a 258 mm tip)\n",
           step,415.f*step*187.f/255.f);
}
static void ring_bounds(void) {
    enum { RING=3000000 };
    const int counts[]={1,15,16,20,279,280,400,701,2048,4999,5000};
    roots(1);
    for(unsigned i=0;i<sizeof(counts)/sizeof(*counts);i++) {
        int m=counts[i],first=m*5;
        memcpy(data,original,sizeof(data));
        int rows=ndBuild(data,END,m,-1,-2,world);
        CHECK(rows<=ndRowLimit(m) && rows<=(m/20>14 ? m/20:14));
        int total=first+rows*5;
        CHECK(!memcmp(data,original,first*sizeof(V)));
        CHECK(!memcmp(data+total,original+total,(END-total)*sizeof(V)));
        if(m<ND_MIN_GRASS) { CHECK(!rows); continue; }
        CHECK(rows>0);
        CHECK(ndFits(m,rows,RING-total,RING));
        CHECK(!ndFits(m,rows,RING-total+1,RING));
        CHECK(!ndFits(m,rows,0,total-1));
        CHECK(!ndFits(m,rows,0xffffffffu,RING));
        CHECK(!ndFits(m,0,0,RING) && !ndFits(m,ndRowLimit(m)+1,0,RING));
        for(int j=0;j<=90;j++) {
            float ds=.1f*j;
            int drawn=blades(ds,.4f,m);
            CHECK(drawn>=0 && drawn<=m);
            if(ndFade(ds,.4f)<1) CHECK(drawn>0 && drawn*5<=first && total<=END);
        }
        DWORD stamp=0;
        CHECK(ndCharge(&stamp,0,rows)==5u*rows);
        CHECK(ndCharge(&stamp,0,rows)==0);
        CHECK(ndCharge(&stamp,1,rows)==5u*rows);
        stamp=0; /* a new allocation in the same slot */
        CHECK(ndCharge(&stamp,1,rows)==5u*rows);
    }
}
/* A single flat patch, viewed through several draw permutations. No
   global first-N cut. Duplicated terrain passes share the resident span. */
static void permutations(void) {
    int lo=49,hi=0;
    for(int y=0;y<80;y++) for(int x=0;x<80;x++) {
        float ref[49]={0};
        for(int order=0;order<3;order++) {
            unsigned need=0;
            DWORD stamp[49]={0};
            int visible=0;
            for(int j=0;j<98;j++) {
                int k=order==0 ? j%49:order==1 ? 48-j%49:(j*23+19)%49;
                float dx=4.f*(k%7-3)-x*.05f,dy=4.f*(k/7-3)-y*.05f;
                float ds=sqrtf(dx*dx+dy*dy);
                float fade=ndFade(ds,1);
                if(!order && j<49) ref[k]=fade;
                CHECK(ref[k]==fade);
                if(j<49 && fade<1) visible++;
                need+=ndCharge(&stamp[k],23,SLOTS);
            }
            CHECK(need==49u*SLOTS*5u);
            if(visible<lo) lo=visible;
            if(visible>hi) hi=visible;
        }
    }
    CHECK(lo==9 && hi==14);
    printf("Flat patch, 6400 camera positions, three permutations. Visible cells %d-%d.\n",lo,hi);
}
static void attachment(const V *p,const V *top,float fraction) {
    /* A leaf or fork is anchored at the centre of the primary stem. */
    for(int k=0;k<3;k++){
        float start=k==2?-.013f:0;
        float expected=start+(top->p[k]/262136.f-start)*fraction;
        CHECK(fabsf((p[0].p[k]+p[1].p[k])*(.5f/262136.f)-expected)<1e-6f);
    }
}
/* Check the generated geometry, including the branch that carries
   the bud. All coordinates below are in millimetres. */
static double coord(const V *v,int j){return v->p[j]*(1000./262136.);}
static double normal(const V *v,int j){return ((int)(v->n>>(8*j)&255)-127)/127.;}
static void check_neck(const V *v,const V *bud){
    double width[2],axis[2][2];
    for(int k=0;k<2;k++){
        const V *p=v+5*k;
        for(int j=0;j<2;j++)axis[k][j]=coord(p+3,j)-coord(p+2,j);
        width[k]=hypot(axis[k][0],axis[k][1]);
        double dz=coord(p+4,2)-coord(p+2,2);
        CHECK(width[k]>(bud?4.1:4.45) && dz>0 && dz<1.1);
        CHECK(p[2].p[2]==p[3].p[2]);
        for(int j=0;j<3;j++){
            CHECK(v[4].p[j]==p[4].p[j]);
            CHECK(fabs(coord(p+2,j)+coord(p+3,j)-coord(v+2,j)-coord(v+3,j))<.001);
        }
    }
    CHECK(fabs(width[0]-width[1])<.001);
    CHECK(fabs(axis[0][0]*axis[1][0]+axis[0][1]*axis[1][1])<.001);
    if(!bud)return;
    /* The calyx starts where both strips are still at full neck width.
       A 2 mm taper lost half that width at the old 1 mm attachment. */
    for(int i=0;i<15;i+=5){
        CHECK(fabs(coord(bud+i,2)-coord(v+2,2))<.1);
        double r=hypot(coord(bud+i,0)-coord(v+4,0),coord(bud+i,1)-coord(v+4,1));
        CHECK(r>1 && r<.5*width[0]);
    }
    for(int j=0;j<2;j++){
        double c=(coord(bud,j)+coord(bud+5,j)+coord(bud+10,j))/3;
        CHECK(fabs(c-coord(v+4,j))<.01);
    }
}
static void check_petal(const V *p,double *min_bow,double *min_area){
    static const int ix[]={0,1,2,2,1,3,2,3,4};
    double x=.5*(coord(p,0)+coord(p+1,0)),y=.5*(coord(p,1)+coord(p+1,1));
    double dx=coord(p+4,0)-x,dy=coord(p+4,1)-y,len=hypot(dx,dy);
    CHECK(len>10 && len<35);
    for(int side=0;side<2;side++){
        const V *base=p+side,*mid=base+2;
        double u=((coord(mid,0)-x)*dx+(coord(mid,1)-y)*dy)/(len*len);
        double bow=coord(mid,2)-((1-u)*coord(base,2)+u*coord(p+4,2));
        CHECK(u>.5 && u<.8 && bow>.07*len && bow<.30*len);
        if(bow<*min_bow)*min_bow=bow;
        /* The normal must turn along each arched edge. */
        double prev=-2;
        for(int n=0;n<3;n++){
            const V *a=n==0?base:n==1?mid:p+4;
            double dot=(normal(a,0)*dx+normal(a,1)*dy)/len;
            CHECK(dot>prev+.07 && normal(a,2)>.2);
            prev=dot;
        }
    }
    for(int i=0;i<9;i+=3){
        double a[3],b[3],c[3],s=0;
        for(int j=0;j<3;j++){
            a[j]=coord(p+ix[i+1],j)-coord(p+ix[i],j);
            b[j]=coord(p+ix[i+2],j)-coord(p+ix[i],j);
        }
        for(int j=0;j<3;j++){
            int t=(j+1)%3,u=(j+2)%3;
            c[j]=a[t]*b[u]-a[u]*b[t];
            s+=c[j]*c[j];
        }
        double area=.5*sqrt(s);
        CHECK(area>5 && area<500 && c[2]<0);
        if(area<*min_area)*min_area=area;
        for(int k=0;k<3;k++){
            double dot=0;
            for(int j=0;j<3;j++)dot+=c[j]*normal(p+ix[i+k],j);
            CHECK(dot<-.5*sqrt(s));
        }
    }
}
static void meadow(void) {
    double min_bow=100,min_area=1000;
    int forks=0;
    float reach=0,depth=1,minimum=1;
    for(DWORD j=0;j<4096;j++){
        NdRoot root={0};
        root.sample=(V){{0,0,0},0xb1fe7f7f,0x337f7ffe,0xc0e6d3bc,0x663344ab,0x93950000};
        root.hash=(ndHash(j)&~1023u)|256u|(j%34);
        root.radius=.022f+.011f*ndRatio(root.hash,11);
        root.height=.190f+.116f*ndRatio(root.hash,20);
        root.blossom=1;
        V v[ND_FLOWER*5+1],again[ND_FLOWER*5+1];
        memset(v,0x57,sizeof v);memcpy(again,v,sizeof v);
        float a=ndRatio(root.hash,12)*6.28318531f;
        ndFlower(v,&root,a);ndFlower(again,&root,a);
        CHECK(!memcmp(v,again,sizeof v));
        for(unsigned i=0;i<sizeof(V);i++)CHECK(((unsigned char*)(v+ND_FLOWER*5))[i]==0x57);
        check_neck(v,NULL);
        int branch=ndFork(&root);
        for(int i=0;i<5;i++)check_petal(v+(branch?30:20)+5*i,&min_bow,&min_area);
        if(branch)check_neck(v+20,v+55);
        attachment(v+10,v+4,.25f);attachment(v+15,v+4,.42f);
        if(ndFork(&root)){
            forks++;
            attachment(v+20,v+4,.46f);
            for(int i=55;i<70;i+=5){
                V *next=v+(i==65?55:i+5);
                CHECK(!memcmp(v+i+1,next,sizeof(V)));
                CHECK(!memcmp(v+i+3,next+2,sizeof(V)));
                CHECK(!memcmp(v+i+4,next+4,sizeof(V)));
            }
        }
        for(int i=0;i<ND_FLOWER*5;i++){
            float width=hypotf(v[i].p[0],v[i].p[1])/262136.f;
            float height=v[i].p[2]/262136.f;
            float hidden=((v[i].ao>>8)&255)*(.415f/255.f)-height-.32f*width;
            double norm=0;
            for(int k=0;k<3;k++) norm+=normal(v+i,k)*normal(v+i,k);
            CHECK(norm>.965 && norm<1.035);
            CHECK(width<.14f && height>=-.014f && height<=root.height+.020f && hidden>.001f);
            CHECK(v[i].uv==root.sample.uv && v[i].t==root.sample.t && v[i].c>>24==0xc0);
            if(width>reach)reach=width;
            if(hidden<depth)depth=hidden;
        }
        for(int i=0;i<10;i+=5){
            float w=hypotf(v[i+2].p[0]-v[i+3].p[0],v[i+2].p[1]-v[i+3].p[1])/262136.f;
            CHECK(w>.004f && v[4].p[2]-v[i+2].p[2]<.0021f*262136.f);
            if(w<minimum)minimum=w;
        }
    }
    printf("Petals min_bow_mm=%.3f min_triangle_mm2=%.3f\n",min_bow,min_area);
    CHECK(forks>850 && forks<1200);
    printf("Blooms n=4096 side_buds=%d radius_mm=%.3f min_burial_mm=%.3f min_neck_mm=%.3f\n",
           forks,reach*1000,depth*1000,minimum*1000);
}
int main(void) {
    meadow();
    variants();
    pebble_fade();
    fracture();
    pressure();
    ring_bounds();
    permutations();
    for(int kind=-1;kind<=1;kind++) {
        roots(kind);
        int n=generate(END);
        CHECK(n==(kind==1?224:kind==0?80:152));
        geometry(n);
        memcpy(copy,data,sizeof data);
        CHECK(generate(END)==n && !memcmp(data,copy,sizeof data));
        CHECK(generate(START)==0 && generate(START-1)==0);
        for(int cap=START;cap<START+SLOTS*5+5;cap+=13) (void)generate(cap);
        nbn=1; probes=0;
        CHECK(generate(END)==0 && probes>0);
        nbn=0;
        world[10]=.5f; CHECK(generate(END)==0); world[10]=1;
        CHECK(ndBuild(data,END,GRASS+1,-1,-2,world)==0);
        CHECK(ndBuild(data,END,0,-1,-2,world)==0);
        CHECK(ndBuild(NULL,END,GRASS,-1,-2,world)==0);
        CHECK(ndBuild(data,END,GRASS,-1,-2,NULL)==0);
        CHECK(ndBuild(data,END,GRASS,0,0,world)==0);
        for(int i=0;i<ND_SAMPLES;i++) original[i*5].n=0x9b807f7f;
        CHECK(generate(END)==0);
        for(int i=0;i<ND_SAMPLES;i++) {
            original[i*5].n=0x9bfe7f7f;
            original[i*5].p[i%3]=NAN;
        }
        CHECK(generate(END)==0);
    }
    CHECK(ndFade(4,1)==0 && ndFade(6,1)==.5f && ndFade(8,1)==1);
    CHECK(ndFade(4,.39f)==1 && ndFade(NAN,.75f)==1 && ndFade(0,NAN)==1);
    float prev=0;
    for (int i=0;i<=150;i++) {
        float a=ndFade(.1f*i,1);
        CHECK(a>=prev && a<=1);
        prev=a;
    }
    roots(1);
    CHECK(generate(END)==224);
    volatile int sum=0;
    double start=cpu();
    for(int i=0;i<250;i++) sum+=ndBuild(data,END,GRASS,-1,-2,world);
    double elapsed=cpu()-start;
    CHECK(sum==224*250);
    printf("PASS. Flowers, herbs, pebbles and mixed cells. Peak 1120 vertices, 672 triangles. CPU %.1f us/full cell.\n",elapsed/250);
    return 0;
}
