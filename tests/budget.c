#include <assert.h>
#include <stdio.h>
#include "../next/surfaces/stone_budget.h"
/* 167 calls is the busiest observed y6 sample. Synthetic distances
   make a deterministic adversarial submission order, including a nearby
   surface at the end of the list and an occluded challenger. */
static void street(int reverse,int blink,float resident,int enabled) {
    SwPlace id[167]={0};
    for(int j=0;j<167;j++) id[j].first=j;
    SwBudget b={0};
    b.enabled=enabled;
    float last=1;
    int first=0,winner=0,steps=0,peak=0;
    for(unsigned frame=1;frame<=125;frame++){
        int checks=0,draws=0;
        for(int pos=0;pos<167;pos++){
            int i=reverse && frame>1?166-pos:pos;
            int t=swProbe(&b,&id[i],frame);
            if(t<0) continue;
            checks++;
            float weight=i==0?resident:1.f;
            if(t==SW_SCAN) {
                if(i==166 && !first) first=frame;
                int hidden=blink && first && frame>=(unsigned)first+4;
                if(i==166 && !hidden) swConfirm(&b,&id[i],weight);
                else swConfirm(&b,&id[i],.79f);
                assert(!swAdmit(&b,id+i,t,0,1));
                continue;
            }
            if(i>=4 && i!=166) continue;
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
        assert(checks<=SW_PROBES+SW_ACTIVE && draws==4);
        if(frame>1) assert(checks<=SW_ACTIVE+SW_CHALLENGERS);
    }
    if(!enabled || resident>=.30f) assert(!b.scans && !winner && !steps);
    else if(blink) assert(first && !winner && steps && !b.promoted && last==1.f);
    else {
        assert(first && winner==first+SW_FADE && winner<=68 && b.promoted==1);
        assert(steps==SW_FADE-1 && last<.05f);
    }
    printf("street reverse=%d blink=%d priority=%d first=%d admitted=%d peak=%d scans=%u\n",
           reverse,blink,enabled,first,winner,peak,b.scans);
}
int main(void) {
    SwBudget b={0}; SwPlace a[101]={0};
    for(int k=0;k<SW_KINDS;k++) {
        assert(swClass(swMat[k].normal,swMat[k].key)==k);
        assert(swClass(swMat[(k+1)%SW_KINDS].normal,swMat[k].key)==-1);
        assert(swMat[k].height>0 && swMat[k].height<=.035f && swMat[k].outer>swMat[k].ramp);
    }
    for(unsigned i=0;i<101;i++) {
        a[i].first=i; a[i].world[3]=(float)i;
    }
    /* 97 far-away draws must not permanently hide the last four. */
    unsigned first[101]={0};
    for(unsigned f=1;f<=30;f++){
        unsigned checked=0,drawn=0;
        for(int i=0;i<101;i++){
            int t=swProbe(&b,&a[i],f);
            if(t<0) continue;
            checked++;
            if(i<97) continue;
            assert(swAdmit(&b,&a[i],t,i-97,1.f));
            assert(swProbe(&b,&a[i],f)==-1);
            if(!first[i]) first[i]=f;
            drawn++;
        }
        assert(checked<=SW_PROBES+SW_ACTIVE && drawn<=SW_ACTIVE);
        if(f>=15) assert(drawn==4);
    }
    for(int i=97;i<=100;i++) assert(first[i] && first[i]<=15);
    /* Reverse submission order. A competing near object has no reserved slot. */
    for(unsigned f=31;f<=35;f++){
        assert(swProbe(&b,a,f)==-1);
        for(int i=100;i>=97;i--){
            int t=swProbe(&b,&a[i],f);
            assert(t>=0 && t<SW_ACTIVE && swAdmit(&b,&a[i],t,i-97,1.f));
        }
    }
    for(unsigned f=36;f<=35+SW_HOLD;f++) assert(swProbe(&b,a,f)==-1);
    int t=swProbe(&b,a,36+SW_HOLD);
    assert(t==SW_ACTIVE && swAdmit(&b,a,t,0,1.f));
    assert(!swAdmit(&b,a,-1,0,1.f));
    SwPlace moved=a[0]; moved.world[3]+=.25f;
    assert(!swSamePlace(a,&moved));
    street(0,0,.2f,1);
    street(1,0,.2f,1);
    street(0,1,.2f,1);
    street(0,0,.3f,1);
    street(0,0,.2f,0);
    puts("PASS admission: 101 candidates, rotating checks, stable residents, bounds, eviction.");
}
