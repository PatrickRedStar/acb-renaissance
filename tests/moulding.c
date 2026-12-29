/* Export only local sections of the actual CPU-produced triangle grid.
   A shifted UV chart isolates the two bands outside the primary fixture. */
#include "profile_grid.h"
#include "../next/surfaces/stone_moulding.h"
#include <time.h>

static SwU8 shaped[sizeof map],copy[sizeof map];
static SwVertex old[SW_NV];
static SwU16 previous[SW_NI];
static int point[SW_NV];
static volatile float sink;
static const int joints[]={0,54,109,161,196,232,255};
static void synthetic(void) {
    assert(!swMouldPrepare(SW_MOULD_KEY,NULL));
    memset(copy,148,sizeof copy);
    memcpy(shaped,copy,sizeof copy);
    assert(!swMouldPrepare(SW_MOULD_KEY,shaped) && !memcmp(copy,shaped,sizeof copy));
    for(int y=0;y<256;y++) for(int x=0;x<256;x++) {
        int band=swMouldBand(x,y,148),face=swMouldStone(x,y,148);
        int safe=(x>42 && x<222 && y>=97 && y<=109) ||
                 (x>5 && x<248 && y>=225 && y<=240);
        if(!safe) assert(band==148);
        assert(swMouldBand(x,y,81)==81 && swMouldBand(x,y,221)==221);
        assert(swMouldStone(x,y,126)==126 && swMouldStone(x,y,174)==174);
        int cut=0;
        for(int i=0;i<7;i++) cut|=abs(x-joints[i])<=1;
        if(cut || y<=130 || y>=190) assert(face==148);
        else assert(face>148 && face<=167);
    }
    assert(swMouldBand(100,107,154)==203 && swMouldBand(100,105,154)==146);
    for(int i=0;i<6;i++) assert(swMouldStone(joints[i]+5,160,148)>=159);
}
static void prepare(const char *dir) {
    raw_map(dir,SW_MOULD_KEY);
    memcpy(copy,map,sizeof map);
    assert(!swMouldPrepare(0x8e294ee9,copy) && !memcmp(copy,map,sizeof map));
    for(unsigned i=0;i<sizeof map;i+=4095){
        copy[i]^=1;
        memcpy(shaped,copy,sizeof copy);
        assert(!swMouldPrepare(SW_MOULD_KEY,shaped) && !memcmp(shaped,copy,sizeof copy));
        copy[i]^=1;
    }
    memcpy(shaped,map,sizeof map);
    assert(swMouldPrepare(SW_MOULD_KEY,shaped));
    memcpy(copy,shaped,sizeof copy);
    assert(!swMouldPrepare(SW_MOULD_KEY,copy) && !memcmp(shaped,copy,sizeof copy));
    int count[3]={0};
    for(int j=0;j<256*256;j++) if(shaped[j]!=map[j]) {
        int x=j%256,y=j/256;
        if(y>=97 && y<=109) {assert(x>42 && x<222);count[0]++;}
        else if(y>=225 && y<=240) {assert(x>5 && x<248);count[2]++;}
        else {
            assert(y>130 && y<190);
            for (int k=0;k<7;k++) assert(abs(x-joints[k])>1);
            count[1]++;
        }
    }
    assert(count[0] && count[1] && count[2]);
    printf("{\"key\":\"9f798707\",\"changed_L8\":[%d,%d,%d],\"charts\":[",count[0],count[1],count[2]);
}
static void build(int fit) {
    for(unsigned f=0;f<mesh.faces;f++)
        assert(!swFace(&mesh,&plan,fit?shaped:map,f,.021f,vertices+plan.vpf*f,indices+plan.ipf*f));
}
static int compare_double(const void *p,const void *q) {
    double a=*(const double*)p,b=*(const double*)q;
    return (a>b)-(a<b);
}
static void bench(void) {
    enum {RUNS=21};
    double elapsed[3][RUNS];
    for(int r=0;r<RUNS;r++) {
        for(int j=0;j<2;j++) {
            int k=(r+j)&1;
            clock_t start=clock();
            build(k);
            elapsed[k][r]=(clock()-start)*1000./CLOCKS_PER_SEC;
            sink+=vertices[plan.vertices/2+3].delta[2];
        }
        memcpy(copy,map,sizeof map);
        clock_t start=clock();
        assert(swMouldPrepare(SW_MOULD_KEY,copy));
        elapsed[2][r]=(clock()-start)*1000./CLOCKS_PER_SEC;
        sink+=copy[r+160*256];
    }
    for(int k=0;k<3;k++) qsort(elapsed[k],RUNS,sizeof(double),compare_double);
    printf(",\"median_cpu_ms_21\":{\"before\":%.4f,\"after\":%.4f,\"fit\":%.4f}",
        elapsed[0][RUNS/2],elapsed[1][RUNS/2],elapsed[2][RUNS/2]);
}
static void section(FILE *out,int offset) {
    chart(19,2);
    assert(mesh.faces==76 && plan.div==28 && plan.vertices==33060 && plan.indices==59584*3);
    for(unsigned i=0;i<mesh.count;i++) mesh.v[i].uv[1]+=offset/4096.f;
    swPrepareTilt(&mesh,&plan,gradient);
    assert(plan.grad);
    plan.trim=1;
    build(0);
    memcpy(old,vertices,sizeof old);
    memcpy(previous,indices,sizeof previous);
    build(1);
    assert(!memcmp(previous,indices,plan.indices*sizeof(*indices)));
    int d=plan.div,cols=19*d+1,rows=2*d+1;
    assert(cols*rows<=SW_NV);
    int joined=0,edge=0,changed=0,slope=0,raised=0,lowered=0;
    double max[2]={0};
    memset(point,0,sizeof point);
    for(unsigned f=0;f<mesh.faces;f++) {
        int j=f*plan.vpf;
        const SwU16 *t=mesh.ix+3*f;
        for(int y=0;y<=d;y++)for(int x=0;x<=d-y;x++,j++){
            int b[]={d-x-y,x,y},gx=0,gy=0;
            for(int q=0;q<3;q++){
                gx+=b[q]*(t[q]%20);
                gy+=b[q]*(t[q]/20);
            }
            int id=gy*cols+gx;
            assert(gx>=0 && gx<cols && gy>=0 && gy<rows);
            if(point[id]) {
                int k=point[id]-1;
                assert(!memcmp(old+k,old+j,sizeof(SwVertex)));
                assert(!memcmp(vertices+k,vertices+j,sizeof(SwVertex)));
                joined++;
                continue;
            }
            point[id]=j+1;
            SwVertex a=old[j],b1=vertices[j],same=b1;
            /* 1/28 is not exact. The interpolated 127 can differ by one ULP. */
            for(int k=0;k<2;k++)assert(fabs(a.delta[k])<1e-8 && fabs(b1.delta[k])<1e-8);
            memcpy(same.delta,a.delta,sizeof a.delta);
            same.normal[3]=a.normal[3];
            same.tangent[3]=a.tangent[3];
            assert(!memcmp(&same,&a,sizeof same));
            double mm[2]={-1000.*a.delta[2],-1000.*b1.delta[2]};
            for(int k=0;k<2;k++){
                assert(isfinite(mm[k]) && mm[k]>=0 && mm[k]<=21.001);
                if(mm[k]>max[k])max[k]=mm[k];
            }
            if(!gx || !gy || gx==cols-1 || gy==rows-1) {
                assert(!mm[0] && !mm[1]);
                edge++;
            }
            changed+=fabs(mm[1]-mm[0])>.01;
            slope+=a.normal[3]!=b1.normal[3] || a.tangent[3]!=b1.tangent[3];
            raised+=mm[1]-mm[0]>1;
            lowered+=mm[0]-mm[1]>1;
        }
    }
    assert(changed && slope && edge==2*(cols+rows-2) && joined+cols*rows==(int)plan.vertices);
    for(int i=0;i<rows*cols;i++){
        int j=point[i]-1;
        assert(j>=0);
        const SwVertex *v=vertices+j;
        fprintf(out,"%d,%d,%d,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f\n",offset,i%cols,i/cols,
            v->uv[0]*4096.,v->uv[1]*4096.,v->p[0]*1000.,-v->p[1]*1000.,
            -1000.*old[j].delta[2],-1000.*v->delta[2]);
    }
    printf("%s{\"uv_offset\":%d,\"points\":%d,\"shared\":%d,\"pinned\":%d,"
           "\"changed_gt_10um\":%d,\"slope_changed\":%d,\"raised_gt_1mm\":%d,"
           "\"lowered_gt_1mm\":%d,\"peak_mm\":[%.4f,%.4f]}",offset?",":"",offset,
           cols*rows,joined,edge,changed,slope,raised,lowered,max[0],max[1]);
}
int main(int argc,char **argv) {
    synthetic();
    if(argc==1)return 0;
    assert(argc==3);
    prepare(argv[1]);
    FILE *f=fopen(argv[2],"w");
    assert(f);
    section(f,0);
    section(f,44);
    section(f,96);
    section(f,180);
    assert(!fclose(f));
    printf("]");
    bench();
    puts("}");
    return 0;
}
