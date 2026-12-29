/* Same fixture with a single observation in baseU. Compile once per tree.
   The proxy is integrated red power over a quad before depth and blending. */
static double energy[4];
static float radiance[4];
#define main previous_tests
#include "fixture.c"
#undef main

static void next(int n,unsigned ms) {
    frameNo=cmF=aoF=aoZf=hsF=lsF=n;
    memset(energy,0,sizeof energy); memset(radiance,0,sizeof radiance);
    assert(render(ms,1)==3);
}
static void group(void) {
    nhs=4; nls=0;
    for(int i=0;i<4;i++) Hs[i]=(Hal){i&1?.9f:-.9f,i&2?-.55f:.55f,4.2f,.7f};
    Hs[2].r=.2f;
}
static void challenge(float ratio) {
    Hs[3].r=((.47f+.53f*1.7f*Hs[2].r)*ratio-.47f)/(.53f*1.7f);
}
static void sweep(int hz,int offset) {
    int warmup=(hz*320+999)/1000;
    double before[2]={0,0},peak=0,total=0,switch_step=0,level=0;
    float gain0=0,gain100=0;
    int recovery=-1,frames=0;
    unsigned now=130900u+offset;
    wfMake(NULL,ltR->r);
    for(int i=-warmup;i<=hz/6+1;i++) {
        int t=i<0?-((-i*1000+hz/2)/hz):((i*1000+hz/2)/hz);
        group();
        /* Push the same challenger to 11.98% above the third emitter.
           A further 0.04 percentage point is enough to evict it. */
        challenge(t<0?1.1198f+fminf(0,(t+40)*.00055f):1.1202f);
        if(i&1) { Hal tmp=Hs[0]; Hs[0]=Hs[3]; Hs[3]=tmp; }
        next(100+warmup+i,now+t);
        assert(energy[0]>0 && energy[1]>0);
        assert((energy[2]>0)==(t<0) && (energy[3]>0)==(t>=0));
        if(i>-warmup) {
            double change[2]={energy[2]-before[0],energy[3]-before[1]};
            double d=fabs(change[0])+fabs(change[1]);
            total=fmax(total,fabs(change[0]+change[1]));
            peak=fmax(peak,d);
            if(i==0) { switch_step=d; gain0=radiance[3]; }
        }
        before[0]=energy[2]; before[1]=energy[3];
        if(t>=0) {
            float full=(.47f+.53f*1.7f*.2f)*1.1202f*(.42f+.58f*wfSmooth(.1202f*4));
            if(i==0) level=energy[3]*full/radiance[3];
            if(t<=100) gain100=radiance[3];
            if(recovery<0 && fabsf(radiance[3]/full-1)<.00001f) recovery=t;
            assert(radiance[3]<=full+.00001f);
            frames++;
        }
    }
    assert(frames>2 && recovery>=0);
    printf("%d %d %.7f %.7f %.7f %d %.7f %.7f\n",hz,offset,peak/level,total/level,
           switch_step/level,recovery,gain0,gain100);
}
int main(void) {
    bound_vs=aoR->r[aVS]=&aoObj;
    aoR->r[aZ]=&ltObj;
    mask=15;
    int rates[]={30,60,144};
    for(int j=0;j<3;j++)
        for(int offset=0;offset<131072;offset+=1024) sweep(rates[j],offset);
    return 0;
}
