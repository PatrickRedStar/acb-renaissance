#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../next/surfaces/stone_mesh.h"
#include "../next/surfaces/stone_budget.h"
/* 167 calls is the busiest observed y6 sample. Synthetic distances
   make a deterministic adversarial submission order, including a nearby
   surface at the end of the list and an occluded challenger. */
/* Until every slot is taken, a scan inspects SW_PROBES of 167 per frame.
   The rotation can need three passes, so the near challenger arrives later. */
enum { SW_FILL=3*167/SW_PROBES, ARRIVE=SW_FILL+4 };
static void street(int reverse,int blink,float resident,int enabled) {
    SwPlace id[167]={0};
    for(int j=0;j<167;j++) id[j].first=j;
    SwBudget b={0};
    b.enabled=enabled;
    float last=1;
    int first=0,winner=0,steps=0,peak=0;
    for(unsigned frame=1;frame<=ARRIVE+125;frame++){
        int checks=0,draws=0;
        for(int pos=0;pos<167;pos++){
            int i=reverse && frame>1?166-pos:pos;
            int t=swProbe(&b,&id[i],frame);
            if(t<0) continue;
            checks++;
            float weight=i==0?resident:1.f;
            if(i==166 && frame<ARRIVE) continue; /* still out of range */
            if(t==SW_SCAN) {
                if(i==166 && !first) first=frame;
                int hidden=blink && first && frame>=(unsigned)first+4;
                if(i==166 && !hidden) swConfirm(&b,&id[i],weight);
                else swConfirm(&b,&id[i],hidden && i==166 ? resident : resident+SW_GAIN-.01f);
                assert(!swAdmit(&b,id+i,t,0,1));
                continue;
            }
            if(i>=SW_ACTIVE && i!=166) continue;
            if(i==166 && t==SW_ACTIVE) {
                assert(!swCacheBusy(&b,0) && swCacheBusy(&b,1));
                winner=frame;
            }
            int index=i==166?0:i;
            assert(swAdmit(&b,id+i,t,index,weight));
            assert(swCacheBusy(&b,index));
            float gain=swGain(&b,t);
            assert(gain>=0 && gain<=1);
            if(i==0 && frame>=19) {
                if(gain<last) steps++;
                assert(gain-last<.20f && last-gain<.20f);
                last=gain;
            }
            if(i==166 && frame==(unsigned)winner) assert(gain==0);
            if(i==166 && frame==(unsigned)winner+18) assert(gain==1);
            assert(swProbe(&b,&id[i],frame)<0);
            draws++;
        }
        if(checks>peak) peak=checks;
        assert(checks<=SW_PROBES+SW_ACTIVE && draws<=SW_ACTIVE);
        if(frame>=SW_FILL) assert(draws==SW_ACTIVE);
        if(frame>=SW_FILL) assert(checks<=SW_ACTIVE+SW_CHALLENGERS);
    }
    if(!enabled) assert(!b.scans);
    if(!enabled || resident+SW_GAIN>1) assert(!winner && !steps);
    else if(blink) assert(first && !winner && steps && !b.promoted && last==1.f);
    else {
        assert(first && winner==first+SW_FADE && winner<=ARRIVE+50 && b.promoted==1);
        assert(steps==SW_FADE-1 && last<.05f);
    }
    printf("street reverse=%d blink=%d priority=%d first=%d admitted=%d peak=%d scans=%u\n",
           reverse,blink,enabled,first,winner,peak,b.scans);
}
/* Fewer meshes than slots: the build order alone decides. */
enum { MESHES=4, SLICE=SW_SLICE_VERTICES/SW_VPF, STEPS=(28+SLICE-1)/SLICE };
typedef struct { int built,start,first,half,full; } Timing;
/* Walk all 24 permutations, including changes to the first submission. */
static void submissionOrder(int f,int order[4]) {
    for(int i=0;i<4;i++) order[i]=i;
    for(int i=3;i>0;i--){
        int j=f%(i+1),tmp=order[i];
        f/=i+1;
        order[i]=order[j];
        order[j]=tmp;
    }
}
/* One mesh shape in four distinct cold cache slots. Each slot follows
   the real admission, face count and gain calculations. Distances of
   4,3,2,1 m all give full distance weight on the same material. */
static void cold(int priority,int variable,int vanish) {
    static SwInput mesh;
    static SwVertex vertices[SW_VPF];
    static SwU16 indices[SW_IPF];
    static SwU8 map[SW_SIDE*SW_SIDE];
    mesh.faces=28; mesh.count=3*mesh.faces;
    for(unsigned i=0;i<mesh.count;i++){
        SwVertex *v=mesh.v+i;
        v->p[0]=(float)(i/3)+(i%3==1);
        v->p[1]=(float)(i%3==2);
        v->p[3]=1;
        v->normal[0]=v->normal[1]=127; v->normal[2]=254;
        mesh.ix[i]=(SwU16)i;
    }
    SwPlan plan={0};
    assert(swPlan(&mesh,&plan) && plan.vpf==1225);
    memset(map,255,sizeof(map));
    swFace(&mesh,&plan,map,0,.020f,vertices,indices);
    int raised=0;
    for(int i=0;i<plan.vpf;i++) raised+=vertices[i].delta[2]>0;
    assert(raised);
    SwBudget b={0}; b.enabled=priority;
    SwBuildQueue queue={0};
    Timing m[MESHES]={0};
    int lastSlice=-1,firstMesh=-1;
    for(int f=1;f<=90;f++){
        int slices=0,order[4]={0,1,2,3};
        if(variable) submissionOrder(f,order);
        for(int p=0;p<MESHES;p++){
            int j=order[p];
            if(vanish && f>=6 && j==3) continue;
            float dist=4.f-j,eye[3]={0,0,dist};
            assert(swDist2(&plan,eye)==dist*dist);
            float weight=swEase((8-dist)/4.f);
            SwPlace id={.first=(unsigned)j,.nv=mesh.count,.faces=mesh.faces};
            int probe=swProbe(&b,&id,(unsigned)f);
            assert(swAdmit(&b,&id,probe,j,weight));
            Timing *t=m+j;
            if(!t->start){
                int n=swBuildCount(&queue,priority,f,&lastSlice,j,dist,
                                   (int)mesh.faces-t->built,plan.vpf);
                assert(n>=0 && n*plan.vpf<=SW_SLICE_VERTICES);
                if(n) { slices++; t->built+=n; }
                if(t->built==(int)mesh.faces) t->start=f;
                else continue;
            }
            float gain=swEase((f-t->start)/18.f),place=swGain(&b,probe);
            weight*=gain<place ? gain : place;
            if(weight>0 && !t->first) t->first=f;
            if(weight>0 && firstMesh<0) firstMesh=j;
            if(weight>=.5f && !t->half) t->half=f;
            if(weight>=1 && !t->full) t->full=f;
        }
        assert(slices<=1);
        if(priority && f==1) assert(!slices);
        if(vanish && f==6) assert(!slices);
    }
    assert(firstMesh==(priority ? (vanish ? 2 : 3) : 0));
    printf("cold priority=%d variable=%d vanish=%d first/half/full (4m..1m)",priority,variable,vanish);
    for(int j=0;j<4;j++) {
        Timing *t=m+j;
        printf(" %d/%d/%d",t->first,t->half,t->full);
        if(vanish && j==3) { assert(t->built==4*SLICE && !t->first); continue; }
        int start=priority ? (vanish ? 6+STEPS+(2-j)*STEPS : 1+STEPS+(3-j)*STEPS) : (j+1)*STEPS;
        assert(t->start==start && t->first==start+1 && t->half==start+9 && t->full==start+18);
    }
    puts("");
}
static void scheduling(void) {
    /* Whole faces only, including the smallest and largest supported meshes. */
    int peak=0;
    for(unsigned faces=1;faces<=SW_MAXF;faces++){
        SwPlan p={0};
        assert(swResolution(faces,&p));
        int limit=SW_SLICE_VERTICES/p.vpf;
        assert(limit>0);
        int steps=((int)faces+limit-1)/limit;
        if(steps>peak) peak=steps;
    }
    assert(peak<SW_BUILD_WAIT);
    /* A nearer placement of a shared mesh wins even in reverse order.
       Replacing its slot between frames must clear the old reservation. */
    SwBuildQueue q={0};
    int last=-1;
    assert(!swBuildCount(&q,1,1,&last,0,1,28,SW_VPF));
    assert(!swBuildCount(&q,1,1,&last,0,5,28,SW_VPF));
    assert(!swBuildCount(&q,1,1,&last,1,2,28,SW_VPF));
    assert(!swBuildCount(&q,1,2,&last,1,2,28,SW_VPF));
    assert(swBuildCount(&q,1,2,&last,0,1,28,SW_VPF)==SLICE);
    assert(!swBuildCount(&q,1,2,&last,0,1,26,SW_VPF));
    swForgetBuild(&q,0);
    assert(!swBuildCount(&q,1,3,&last,0,1,28,SW_VPF));
    assert(swBuildCount(&q,1,3,&last,1,2,28,SW_VPF)==SLICE);
    assert(!swBuildCount(&q,1,7,&last,0,1,28,SW_VPF));

    /* Three closer meshes are continually replaced. The fourth remains
       visible and must finish even with no break in the new arrivals. */
    q=(SwBuildQueue){0}; last=-1;
    int remaining[4]={28,28,28,28},finished=0;
    for(int f=1;f<=80 && remaining[3];f++){
        int slices=0;
        for(int j=0;j<4;j++){
            if(j<3 && f%3==j) {
                swForgetBuild(&q,j);
                remaining[j]=28;
            }
            int n=swBuildCount(&q,1,f,&last,j,j==3?7.f:1.f+j,
                               remaining[j],SW_VPF);
            if(n) slices++;
            remaining[j]-=n;
        }
        assert(slices<=1);
        if(!remaining[3]) finished=f;
    }
    assert(finished && finished<=SW_BUILD_WAIT+14);
    printf("cold churn completed=%d peak_slices_per_mesh=%d\n",finished,peak);
}
static void pace(void) {
    SwPace p={0};
    assert(swRecordPace(&p,0,SW_WARM,0));
    for(unsigned i=0;i<30;i++) for(int d=0;d<6;d++) swRecordPace(&p,i,SW_WARM,0);
    assert(p.n[SW_WARM]==30 && !p.n[SW_DRAW]);
    assert(swRecordPace(&p,30,SW_ADMITTED,0));
    assert(!swRecordPace(&p,30,SW_DRAW,0));
    assert(!swRecordPace(&p,30,SW_DRAW,1.1f));
    assert(swRecordPace(&p,30,SW_DRAW,.2f));
    assert(!swRecordPace(&p,30,SW_DRAW,.25f));
    assert(swRecordPace(&p,30,SW_DRAW,.5f));
    assert(swRecordPace(&p,30,SW_DRAW,.91f));
    assert(!swRecordPace(&p,30,SW_DRAW,.99f));
    assert(p.peak==990 && p.n[SW_DRAW]==1 && p.n[SW_HALF]==1 && p.n[SW_STRONG]==1);
    for(unsigned i=31;i<=630;i++){
        assert(!swRecordPace(&p,i,SW_ADMITTED,0));
        assert(swRecordPace(&p,i,SW_DRAW,.7f)==(i==630));
    }
    assert(p.n[SW_ADMITTED]==601 && p.n[SW_HALF]==601 && p.n[SW_STRONG]==1);
}
/* A dense street: 400 walls in submission order that ignores distance, a
   player walking along it at 6 m/s and turning round half way. The walls he
   faces nearby must hold a slot, whoever was there first. */
static void walk(void) {
    enum { WALLS=400 };
    static SwPlace id[WALLS]; static SwView v; static SwBudget b;
    unsigned x=1,late=0,seen=0,inspected=0,most=0;
    float at[WALLS][2],size[WALLS];
    memset(&v,0,sizeof v); memset(&b,0,sizeof b); b.enabled=1;
    for(int i=0;i<WALLS;i++) {
        x=x*1664525u+1013904223u; at[i][0]=(x>>16)%2000*.06f;
        x=x*1664525u+1013904223u; at[i][1]=(x>>31 ? 1 : -1)*(3+(x>>16)%900*.01f);
        size[i]=i%4 ? 4.f : .6f; id[i].first=(unsigned)i;
    }
    for(unsigned f=1;f<=900;f++) {
        float px=20+f*.1f,dir=f<450 ? 1.f : -1.f; unsigned n=0; int held[WALLS]={0};
        if(f>=450) px=65-(f-450)*.1f;
        swViewTick(&v,f);
        for(int i=0;i<WALLS;i++) {
            float dx=at[i][0]-px,dz=at[i][1],ax=dx-SW_AHEAD*dir;
            if(dx*dir<-2) continue;                                          /* behind the camera, not drawn */
            float close=__builtin_sqrtf(dx*dx+dz*dz),ahead=__builtin_sqrtf(ax*ax+dz*dz),r=swRank(close,ahead,size[i]);
            if(close>=26) continue;
            if(!swDeserves(&v,r) && !swResident(&b,id+i)) continue;
            int t=swProbe(&b,id+i,f); n+=t>=0;
            if(t==SW_SCAN) swConfirm(&b,id+i,r);
            if(t>=0 && swAdmit(&b,id+i,t,0,r)) held[i]=1;
        }
        if(n>most) most=n;
        inspected+=n;
        if(f<60 || (f>=450 && f<510)) continue;                              /* a second to settle after the start and the turn */
        for(int i=0;i<WALLS;i++) {
            float dx=at[i][0]-px,ax=dx-SW_AHEAD*dir;
            if(size[i]<4 || dx*dir<1 || ax*ax+at[i][1]*at[i][1]>25) continue;
            seen++; late+=!held[i];
        }
    }
    printf("walk: near walls ahead without relief %u of %u, inspected per frame %.1f, most %u\n",late,seen,inspected/900.,most);
    assert(seen>1000 && late*20<seen && most<=SW_ACTIVE+SW_PROBES);
    /* One mesh of many placements has one box, and a new buffer starts unread. */
    SwGuess *g=swGuess(&v,id,7);
    assert(g->hi[0]<g->lo[0]); g->lo[0]=0; g->hi[0]=1;
    SwPlace other=id[0]; other.world[3]=9;
    assert(swGuess(&v,&other,7)==g && g->hi[0]==1);
    /* Boxes of visible meshes stay, also when their slots meet and the table is full of meshes seen long ago. */
    static SwView w; unsigned lost=0;
    for(w.frame=1;w.frame<=200;w.frame++) for(unsigned i=0;i<100;i++) { SwPlace p={0}; p.first=1000+100*w.frame+i; swGuess(&w,&p,3)->hi[0]=1; }
    for(;w.frame<=300;w.frame++) for(unsigned i=0;i<150;i++) {
        SwPlace p={0}; p.first=i; SwGuess *e=swGuess(&w,&p,3);
        if(e->hi[0]<e->lo[0]) { lost+=w.frame>201; e->hi[0]=1; }
    }
    printf("boxes: 150 visible meshes, %u read again in 99 frames\n",lost);
    assert(!lost);
    assert(swRank(5,1,4)>swRank(5,9,4) && swRank(5,5,4)>swRank(5,5,.5f) && swRank(3,3,4)>swRank(9,9,4));
}
/* Distant draws ahead of the visible group in submission order. */
enum { FAR=97, LAPS=3*(FAR+SW_ACTIVE)/SW_PROBES };      /* three passes fill every slot */
int main(void) {
    pace();
    walk();
    SwBudget b={0}; SwPlace a[FAR+SW_ACTIVE]={0};
    for(int k=0;k<SW_KINDS;k++) {
        assert(swClass(swMat[k].normal,swMat[k].key)==k);
        assert(swClass(swMat[(k+1)%SW_KINDS].normal,swMat[k].key)==-1);
        assert(swMat[k].height>0 && swMat[k].height<=.045f && swMat[k].outer>swMat[k].ramp);
    }
    for(unsigned i=0;i<FAR+SW_ACTIVE;i++) {
        a[i].first=i; a[i].world[3]=(float)i;
    }
    /* 97 far-away draws must not permanently hide the last group. */
    unsigned first[FAR+SW_ACTIVE]={0};
    for(unsigned f=1;f<=LAPS+3;f++){
        unsigned checked=0,drawn=0;
        for(int i=0;i<FAR+SW_ACTIVE;i++){
            int t=swProbe(&b,&a[i],f);
            if(t<0) continue;
            checked++;
            if(i<FAR) continue;
            assert(swAdmit(&b,&a[i],t,i-FAR,1.f));
            assert(swProbe(&b,&a[i],f)==-1);
            if(!first[i]) first[i]=f;
            drawn++;
        }
        assert(checked<=SW_PROBES+SW_ACTIVE && drawn<=SW_ACTIVE);
        if(f>=LAPS) assert(drawn==SW_ACTIVE);
    }
    for(int i=FAR;i<FAR+SW_ACTIVE;i++) assert(first[i] && first[i]<=LAPS);
    /* Reverse submission order. A competing near object has no reserved slot. */
    for(unsigned f=LAPS+4;f<=LAPS+8;f++){
        assert(swProbe(&b,a,f)==-1);
        for(int i=FAR+SW_ACTIVE-1;i>=FAR;i--){
            int t=swProbe(&b,&a[i],f);
            assert(t>=0 && t<SW_ACTIVE && swAdmit(&b,&a[i],t,i-FAR,1.f));
        }
    }
    for(unsigned f=LAPS+9;f<=LAPS+8+SW_HOLD;f++) assert(swProbe(&b,a,f)==-1);
    int t=swProbe(&b,a,LAPS+9+SW_HOLD);
    assert(t==SW_ACTIVE && swAdmit(&b,a,t,0,1.f));
    assert(!swAdmit(&b,a,-1,0,1.f));
    SwPlace moved=a[0]; moved.world[3]+=.25f;
    assert(!swSamePlace(a,&moved));
    street(0,0,.2f,1);
    street(1,0,.2f,1);
    street(0,1,.2f,1);
    street(0,0,1.f-SW_GAIN+.01f,1);
    street(0,0,.2f,0);
    cold(0,0,0);
    cold(1,0,0);
    cold(1,1,0);
    cold(1,1,1);
    scheduling();
    puts("PASS admission: 97 distant and SW_ACTIVE near candidates, rotating checks, stable residents, bounds, eviction.");
}
