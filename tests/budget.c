#include <assert.h>
#include <stdio.h>
#include "../next/surfaces/stone_budget.h"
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
            assert(swAdmit(&b,&a[i],t));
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
            assert(t>=0 && t<SW_ACTIVE && swAdmit(&b,&a[i],t));
        }
    }
    for(unsigned f=36;f<=35+SW_HOLD;f++) assert(swProbe(&b,a,f)==-1);
    int t=swProbe(&b,a,36+SW_HOLD);
    assert(t==SW_ACTIVE && swAdmit(&b,a,t));
    assert(!swAdmit(&b,a,-1));
    SwPlace moved=a[0]; moved.world[3]+=.25f;
    assert(!swSamePlace(a,&moved));
    puts("PASS admission: 101 candidates, rotating checks, stable residents, bounds, eviction.");
}
