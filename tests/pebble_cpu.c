/* Build twice with identical flags, changing only -I <directory of dressing.h>.
   old --write reference.bin && new --compare reference.bin
   Local same-ABI fixture, no assets. Timings include ndRoot and ndBuild. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1);} } while(0)
typedef uint32_t DWORD;
typedef struct {float p[3]; DWORD n,t,c,uv,ao;} V;
static float sinf_(float a){return sinf(a);}
static int nbn;
static int covered(const float *w,float x,float y,float z,float h){
    (void)w;(void)x;(void)y;(void)z;(void)h;
    return 0;
}
#define ND_TEST
#include "dressing.h"

_Static_assert(ND_LIMIT==16 && ND_PEBBLE==5 && ND_FLOWER==14,"Unexpected strip layout");
enum {CELLS=24, SEED=ND_LIMIT*5, MAX_OUT=ND_LIMIT*ND_FLOWER*5, REPS=12, GROUPS=7};
static const float world[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static V buf[ND_BUFFER+2],original[ND_BUFFER+2],reference[MAX_OUT];
static int (*volatile build)(V*,int,int,int,int,const float*)=ndBuild;
typedef struct {
    int rocks,herbs,flowers,forks,changed,vertices,xyz[3];
    double peak_mm,us;
} Report;

/* Find legal blades in all 16 bins through the production selector. Mixed
   cells alternate their stone/plant phase, so the variable offsets matter. */
static void seed(int cx,int cy,int mixed,int count,NdRoot *roots){
    memset(original,0xbd,sizeof original);
    for(int k=0;k<ND_LIMIT;++k){
        V *p=original+5*k;
        int want=mixed && ((k+cx+cy+16)&1),found=0;
        for(int s=0;s<832 && !found;++s){
            float x=4*cx+(k%4)+.07f+(s%208)/256.f;
            float y=4*cy+(k/4)+.145f+(s/208)*.17f;
            float z=x*.03125f-y*.0625f;
            for(int j=0;j<5;++j){
                p[j]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                     (z+(j==4?.212f:-.015f))*262136.f},0xb1fe7f7fu,0x337f7ffeu,
                     0xffe6d3bcu,0x663344abu+(DWORD)k,0x93950000u};
            }
            found=ndRoot(roots+k,p,cx,cy)==k && roots[k].blossom==want;
        }
        CHECK(found);
    }
    /* A complete grass prefix follows uniquely from its first 16 blades. */
    for(int k=ND_LIMIT;k<count;++k)
        memcpy(original+5*k,original+5*(k%ND_LIMIT),5*sizeof(V));
    memcpy(buf,original,sizeof buf);
}

static void stone(const V *p,const V *prev,const NdRoot *r,Report *out){
    int moved=0;
    ++out->rocks;
    for(int k=0;k<5;++k){
        const V *a=p+5*k,*b=p+5*((k+1)%5);
        /* Different colours and facet normals are allowed at a seam. */
        for(int j=0;j<3;++j){
            const V *u=a+(j==2?4:2*j+1),*v=b+2*j;
            CHECK(!memcmp(u->p,v->p,sizeof u->p) && u->ao==v->ao);
        }
    }
    for(int i=0;i<25;++i){
        CHECK(p[i].uv==r->sample.uv && p[i].t==r->sample.t);
        CHECK(!((p[i].ao^r->sample.ao)&0xffff00ffu));
        CHECK(!((p[i].n^r->sample.n)&0xff000000u) && !((p[i].c^r->sample.c)&0xff000000u));
        double d2=0;
        for(int j=0;j<3;++j){
            CHECK(isfinite(p[i].p[j]) && isfinite(prev[i].p[j]));
            double d=(double)p[i].p[j]-prev[i].p[j];
            out->xyz[j]+=d!=0;
            d2+=d*d;
        }
        if(d2>0){
            moved=1;
            ++out->vertices;
            out->peak_mm=fmax(out->peak_mm,sqrt(d2)*1000./262136.);
        }
    }
    out->changed+=moved;
}

static double micros(void){
    struct timespec t;
    CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0);
    return t.tv_sec*1.e6+t.tv_nsec/1000.;
}
static double timing(int count,int cx,int cy,int rows){
    double times[GROUPS];
    for(int g=0;g<GROUPS;++g){
        int total=0;
        double start=micros();
        for(int n=0;n<REPS;++n)total+=build(buf,ND_BUFFER,count,cx,cy,world);
        double dt=(micros()-start)/REPS;
        CHECK(total==rows*REPS);
        int i=g;
        while(i && times[i-1]>dt){times[i]=times[i-1];--i;}
        times[i]=dt;
    }
    return times[GROUPS/2];
}

static void series(FILE *file,int compare,int mixed){
    Report r={0};
    int rows=mixed?152:80,count=20*rows,start=count*5,n=rows*5;
    CHECK(ndRowLimit(count)==rows && ndFits(count,rows,0,ND_BUFFER));
    for(int cell=0;cell<CELLS;++cell){
        int cx=cell%6+(mixed?-3:3),cy=cell/6-2;
        NdRoot roots[ND_LIMIT];
        seed(cx,cy,mixed,count,roots);
        CHECK(ndBuild(buf,ND_BUFFER,count,cx,cy,world)==rows);
        CHECK(!memcmp(buf,original,start*sizeof(V)));
        CHECK(!memcmp(buf+start+n,original+start+n,sizeof buf-(start+n)*sizeof(V)));
        V *tail=buf+start;
        if(compare){
            V seed0[SEED];
            CHECK(fread(seed0,sizeof seed0,1,file)==1 && !memcmp(seed0,buf,sizeof seed0));
            CHECK(fread(reference,sizeof(V),n,file)==(size_t)n);
        }else{
            CHECK(fwrite(buf,sizeof(V),SEED,file)==SEED);
            CHECK(fwrite(tail,sizeof(V),n,file)==(size_t)n);
            memcpy(reference,tail,n*sizeof(V));
        }
        int off=0;
        for(int k=0;k<ND_LIMIT;++k){
            NdRoot *root=roots+k;
            int size=(root->blossom?ND_FLOWER:ND_PEBBLE)*5;
            CHECK(off+size<=n);
            if(root->blossom){
                CHECK(!memcmp(tail+off,reference+off,size*sizeof(V)));
                if(ndIsHerb(root))++r.herbs;
                else {++r.flowers;r.forks+=ndFork(root);}
            }else stone(tail+off,reference+off,root,&r);
            off+=size;
        }
        CHECK(off==n);
        memcpy(reference,tail,n*sizeof(V));
        r.us+=timing(count,cx,cy,rows);
        CHECK(!memcmp(tail,reference,n*sizeof(V)));
        CHECK(!memcmp(buf,original,start*sizeof(V)));
        CHECK(!memcmp(buf+start+n,original+start+n,sizeof buf-(start+n)*sizeof(V)));
    }
    CHECK(r.rocks==CELLS*(mixed?8:16));
    if(mixed)CHECK(r.herbs && r.forks && r.flowers>r.forks && r.herbs+r.flowers==CELLS*8);
    printf("%s %s cells=%d rocks=%d herbs=%d flowers=%d fork=%d grass_vertices=%d "
           "plant_vertices=%d us_cell=%.3f",compare?"COMPARE":"WRITE",mixed?"mixed":"rocks",
           CELLS,r.rocks,r.herbs,r.flowers,r.forks,CELLS*start,(r.herbs+r.flowers)*70,r.us/CELLS);
    if(!mixed)printf(" ns_rock=%.2f",1000*r.us/r.rocks);
    if(compare)printf(" moved_rocks=%d moved_vertices=%d/%d dx=%d dy=%d dz=%d peak_mm=%.4f",
                      r.changed,r.vertices,25*r.rocks,r.xyz[0],r.xyz[1],r.xyz[2],r.peak_mm);
    putchar('\n');
}

int main(int argc,char **argv){
    CHECK(argc==3 && (!strcmp(argv[1],"--write") || !strcmp(argv[1],"--compare")));
    CHECK(ndFade(4,1)==0 && ndFade(8,1)==1);
    DWORD stamp=0;
    CHECK(ndCharge(&stamp,1,80)==400 && ndCharge(&stamp,1,80)==0);
    int compare=!strcmp(argv[1],"--compare");
    FILE *f=fopen(argv[2],compare?"rb":"wbx");
    CHECK(f);
    series(f,compare,1);
    series(f,compare,0);
    if(compare)CHECK(fgetc(f)==EOF && feof(f) && !ferror(f));
    CHECK(fclose(f)==0);
    return 0;
}
