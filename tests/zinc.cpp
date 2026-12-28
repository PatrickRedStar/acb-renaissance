// Synthetic directions. Coverage of the trim exclusion and unit-circle handling.
#define ZINC_TEST
#include "../tools/zinc_lod.cpp"
#include <cassert>
int main(){
    using namespace zinc;
    (void)&run;
    std::vector<Sample> values(W*H,{0,.2f,-.1f});
    Shift result;
    for(int s:{2,4,8}) {
        assert(!average(values,10,0,s,result));
        assert(!average(values,10,H/s-1,s,result));
        assert(!average(values,0,32/s,s,result));
        assert(!average(values,W/s-1,32/s,s,result));
        assert(average(values,24,64/s,s,result));
        assert(std::abs(result.dx-.2f)<1e-5f&&std::abs(result.dy+.1f)<1e-5f);
        values[64*W+24*s]={0,1,1};
        assert(!average(values,24,64/s,s,result));
        values[64*W+24*s]={0,.2f,-.1f};
    }
    const auto d=limit(2.f,-.5f);
    assert(d.dx>0&&d.dy<0&&std::abs(std::hypot(d.dx,d.dy)*127.5f-17)<1e-4f);
    std::fill(values.begin(),values.end(),Sample{0,.97f,.3f});
    assert(average(values,10,16,4,result));
    assert(result.dx<.97f&&result.dx*result.dx+result.dy*result.dy<1.f);
    Pixel before[16],after[16];
    for(auto& p:before)p={128,128,255,255};
    assert(desired(values,12,16,2,before,after));
    assert(after[0].r>before[0].r&&after[0].g>before[0].g&&after[0].a==255);
    before[4].a=0;
    assert(!desired(values,12,16,2,before,after));
    return 0;
}
