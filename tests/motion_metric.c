/* Synthetic temporal reversals. No external files. */
#include <assert.h>
#include <stdio.h>
#include "motion_metric.h"
int main(void){
    for(unsigned i=0;i<256;i++){
        assert(pulse_luma(i*0x010101u)==i);
        assert(pulse_luma(i*0x010101u|0xff000000u)==i);
        assert(!pulse_height(0,i,255)&&!pulse_height(255,i,0));
        assert(!pulse_height(i,i,0)&&!pulse_height(255,i,i));
        for(unsigned j=0;j<256;j++){
            unsigned delta=i>j?i-j:j-i;
            assert(pulse_height(i,j,i)==delta);
        }
    }
    assert(pulse_height(47,55,20)==8&&pulse_height(55,40,47)==7);
    Pulse p={0};
    for(unsigned i=0;i<256;i++)pulse_record(&p,i);
    assert(p.count==248&&p.sum==32640&&p.peak==255);
    puts("Temporal reversals: 65536 isolated pulses, gradients and plateaus passed");
    return 0;
}
