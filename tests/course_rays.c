/* Read piecewise-linear sections cut from swFace. Cast the same parallel
   rays along both slopes. The closest crossing is the one of largest z.
   A turn can expose another tile. Count the resulting jumps separately. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"invalid profile at %d\n",__LINE__);return 1;} } while(0)
enum { CUTS=128, RAYS=384, STEPS=32, MAXSEG=640, BINS=13001 };
typedef struct { double a,b,za,zb; } Span;
typedef struct { unsigned turns,hidden,mid,over1,over10,counts[BINS]; double max,sum,midSum; } Stats;
static Stats sweep[2];
static int other;
static int cast(const Span *v,int n,int side,Stats *stats) {
    double prev[RAYS]={0};
    for(int k=0;k<=STEPS;k++) {
        const double angle=other ? 48.+.5*k : 66.+.25*k;
        const double slope=(side?1:-1)*tan(angle*acos(-1.)/180.);
        /* Offset the rays from exact vertex and pixel boundaries. */
        const double origin=1500./1.75-RAYS/2+(other?.743:.319);
        double z[RAYS]={0};
        unsigned crossings[RAYS]={0};
        for(int i=0;i<n;i++){
            double a=v[i].a-slope*v[i].za-origin,b=v[i].b-slope*v[i].zb-origin;
            /* Half-open segments assign shared vertices to one neighbour. */
            if(a==b) continue;
            int lo=(int)ceil(fmin(a,b)),hi=(int)ceil(fmax(a,b));
            if(lo<0)lo=0;
            if(hi>RAYS)hi=RAYS;
            for(int j=lo;j<hi;j++) {
                double h=v[i].za+(j-a)/(b-a)*(v[i].zb-v[i].za);
                if(h>z[j])z[j]=h;
                crossings[j]++;
            }
        }
        for(int j=0;j<RAYS;j++) {
            CHECK((crossings[j]&1u) && z[j]>=0 && z[j]<35.001);
            stats->hidden+=crossings[j]>1;
            double offset=slope*z[j];
            if(k==STEPS/2){
                stats->mid+=crossings[j]>1;
                stats->midSum+=fabs(offset);
            }
            if(k){
                double change=fabs(offset-prev[j]);
                int bin=(int)(change*100.);
                CHECK(bin<BINS);
                stats->counts[bin]++;
                stats->turns++;
                stats->over1+=change>1;
                stats->over10+=change>10;
                if(change>stats->max)stats->max=change;
                stats->sum+=change;
            }
            prev[j]=offset;
        }
    }
    return 0;
}
static double quantile(Stats *s,double q){
    unsigned count=0,target=(unsigned)ceil(q*s->turns);
    for(int j=0;j<BINS;j++) {
        count+=s->counts[j];
        if(count>=target)return j*.01;
    }
    abort();
}
int main(int argc,char **argv){
    CHECK(argc==2);
    FILE *f=fopen(argv[1],"r");
    char line[512];
    CHECK(f && fgets(line,sizeof line,f));
    other=!strncmp(line,"roof-2,4,128,216,",17);
    CHECK(other || !strncmp(line,"roof-1,4,128,216,",17));
    CHECK(fgets(line,sizeof line,f) && !strncmp(line,"phase,cut,y,t0,x0,z0,t1,x1,z1",29));
    Span v[MAXSEG];
    int seq=-1,n=0;
    double last=0;
    while(fgets(line,sizeof line,f)){
        int phase,cut;
        double y,t0,x0,h0,t1,x1,h1;
        CHECK(sscanf(line,"%d,%d,%lf,%lf,%lf,%lf,%lf,%lf,%lf",&phase,&cut,&y,&t0,&x0,&h0,&t1,&x1,&h1)==9);
        CHECK(phase>=0 && phase<4 && cut>=0 && cut<CUTS && y>0 && y<3500);
        if(phase*CUTS+cut!=seq){
            if(n){
                CHECK(fabs(last-1500.)<.003);
                for(int s=0;s<2;s++) CHECK(!cast(v,n,s,sweep+s));
            }
            CHECK(phase*CUTS+cut==++seq);
            n=0; last=0;
        }
        CHECK(n<MAXSEG && fabs(t0-last)<.003 && t1>t0 && t1<=1500.001);
        CHECK(h0>=0 && h0<35.001 && h1>=0 && h1<35.001 && x0>=-16.001 && x1>=-16.001 && x0<1500.01 && x1<1500.01);
        if(n)CHECK(fabs(v[n-1].zb-h0)<.003 && fabs(v[n-1].b-x0)<.003);
        v[n++]=(Span){x0,x1,h0,h1};
        last=t1;
    }
    CHECK(feof(f) && !ferror(f) && fclose(f)==0);
    CHECK(seq==4*CUTS-1 && n && fabs(last-1500.)<.003);
    for(int s=0;s<2;s++){
        Stats *q=sweep+s;
        CHECK(!cast(v,n,s,q));
        CHECK(q->turns==4*CUTS*RAYS*STEPS);
        printf("{\"angle\":%d,\"rays_per_angle\":%u,\"multi_hit_center\":%u,"
               "\"mean_offset_mm_center\":%.6f,\"multi_hit_all\":%u,\"steps\":%d,\"changes\":%u,"
               "\"over1\":%u,\"over10\":%u,\"mean_mm\":%.6f,\"p99_mm\":%.2f,"
               "\"p999_mm\":%.2f,\"max_mm\":%.6f}\n",
               (s?1:-1)*(other?56:70),q->turns/STEPS,q->mid,q->midSum*STEPS/q->turns,q->hidden,
               STEPS,q->turns,q->over1,q->over10,q->sum/q->turns,
               quantile(q,.99),quantile(q,.999),q->max);
    }
    return 0;
}
