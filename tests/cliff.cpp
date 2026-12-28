// Synthetic LOD probes. Do not rely on any data from a game.
#define CLIFF_TEST
#include "../tools/cliff_lod.cpp"
#include <cassert>

int main(){
    using namespace cliff;
    (void)&cliff::run;
    Risk r;
    r.sample(10,20,30);r.sample(30,20,10);
    assert(r.hard==0&&r.peak==0&&r.power==0);
    r.sample(10,18,8);
    assert(r.hard==1&&r.peak==8&&r.power==9);
    Sample flat[5];
    for(auto& p:flat)p={.33f,0,0};
    Score unchanged,shadow,repair,tiny;
    unchanged.probe(flat,.33f,.33f,2);
    shadow.probe(flat,.33f,.10f,2);
    repair.probe(flat,.10f,.33f,2);
    tiny.probe(flat,.33f,.34f,2);
    assert(unchanged.allow()&&repair.allow()&&tiny.allow()&&!shadow.allow());
    Score single;
    single.trial[2].sample(12,21,13);
    assert(!single.allow());
    auto left=illumination({.3f,-.5f,0});
    auto right=illumination({.3f,.5f,0});
    assert(left[0]==right[2]&&left[0]<left[2]);
    return 0;
}
