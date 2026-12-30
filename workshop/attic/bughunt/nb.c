/* cost of the plNeighbour scan per draw: same struct layout and loop body as plaster_d9.h:171-183, no D3D */
#include <stdio.h>
#include <string.h>
#include <time.h>
enum { PL_MESHES=128, PL_PARTS=64 };
typedef struct { float lo[3],hi[3]; } PlFrame;
typedef struct { void *vb; int b; unsigned start,n; float at[3]; } PlPart;
typedef struct { PlPart part,part_[PL_PARTS]; float w[12],axis[2][4]; PlFrame frame; void *map; int born,seen,change,built,held,parts,blind,unread,told,first,stone,cards; } PlMesh;
static PlMesh near_[PL_MESHES]; static int nm=PL_MESHES,frameNo=1000;
static int plSame(const float *a,const float *b,int n){for(int i=0;i<n;i++) if(a[i]!=b[i]) return 0; return 1;}
__attribute__((noinline)) static int scan(const float *w,int wall){
    int hits=0;
    for(int i=0;i<nm;i++){
        PlMesh *m=near_+i; int same=w[3]==m->w[3] && w[7]==m->w[7] && plSame(w,m->w,12),k=0;
        if(m->blind || frameNo-m->seen>60 || (m->stone && wall)) continue;
        if(!same){
            float o[3]; for(int a=0;a<2;a++) o[a]=m->axis[a][0]*w[3]+m->axis[a][1]*w[7]+m->axis[a][2]*w[11]-m->axis[a][3]; o[2]=w[11];
            for(int a=0;a<3;a++) if(!(o[a]>m->frame.lo[a]-.5f && o[a]<m->frame.hi[a]+.5f)) k=1;
            if(k || m->parts>=PL_PARTS/2) continue;
        }
        hits++;
    }
    return hits;
}
int main(void){
    printf("sizeof PlMesh=%zu\n",sizeof(PlMesh));
    for(int i=0;i<nm;i++){ PlMesh *m=near_+i; m->seen=frameNo-(i%3?1:100); m->w[0]=m->w[5]=m->w[10]=1; m->w[3]=i*7.f; m->w[7]=i*3.f; m->axis[0][0]=1; m->axis[1][1]=1; m->axis[0][3]=m->w[3]; m->axis[1][3]=m->w[7]; m->frame.hi[0]=m->frame.hi[1]=10; m->frame.hi[2]=8; }
    static float ws[4096][12]; for(int i=0;i<4096;i++){ ws[i][0]=ws[i][5]=ws[i][10]=1; ws[i][3]=(i*37%900)+.5f; ws[i][7]=(i*91%400)+.25f; ws[i][11]=i%9; }
    static char junk[8<<20]; long sum=0; struct timespec a,b; double best=1e9;
    for(int r=0;r<20;r++){
        memset(junk,r,sizeof junk);            /* the rest of the frame evicts the table from the cache */
        clock_gettime(CLOCK_MONOTONIC,&a);
        for(int i=0;i<3000;i++) sum+=scan(ws[i&4095],i&1);
        clock_gettime(CLOCK_MONOTONIC,&b);
        double t=(b.tv_sec-a.tv_sec)*1e3+(b.tv_nsec-a.tv_nsec)*1e-6; if(t<best) best=t;
    }
    printf("3000 draws: %.3f ms best of 20 (hits %ld)\n",best,sum); return 0;
}
