// Two analytic UV bands. Each level samples the continuous field at its own
// texel centres. No samples are copied, reduced or derived by Grid::at.
#include "../tools/reliefpack/contour.hpp"
#include <cassert>
#include <cstdio>

namespace {
using rp::edge::Grid;
using rp::edge::carve;
constexpr int W=192,H=128;
struct Ramp { float z, slope; };

Ramp ramp(float x,float mid) {
    float t=std::clamp(.5f+(x-mid)/8.f,0.f,1.f);
    return {t*t*(3-2*t),4*t*(1-t)};
}
Ramp panel(float x,float a,float b,bool dense) {
    if(dense) {
        x=std::fmod(x,16.f);
        a=4;b=12;
    }
    auto left=ramp(x,a),right=ramp(x,b);
    return {left.z-right.z,left.slope-right.slope};
}
Grid field(int scale,bool dense=false) {
    Grid g(W/scale,H/scale);
    for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) {
        const auto u=panel((x+.5f)*scale,48,144,dense);
        const auto v=panel((y+.5f)*scale,36,92,dense);
        const int i=y*g.w+x;
        g.z[i]=32+64*u.z+56*v.z;
        g.samples[i]={(72+50*u.z+40*v.z)/255.f,-.46f*u.slope,.40f*v.slope};
    }
    return g;
}

void evidence(const Grid& g,int scale) {
    assert(g.aligned());
    auto at=[&](int x,int y){return g.at((y/scale)*g.w+x/scale);};
    for(int direction:{-1,1}) {
        auto a=at(direction>0?48:144,64), b=at(96,direction>0?36:92);
        assert(a.aligned() && b.aligned());
        for(auto v:{a.slope,a.height,a.tone}) assert(direction*v.x>0 && v.y==0);
        for(auto v:{b.slope,b.height,b.tone}) assert(direction*v.y>0 && v.x==0);
    }
    assert(!at(96,64).aligned());
}
void correlations() {
    rp::edge::Corr pos,neg,constant,orthogonal;
    for(int i=-3;i<=3;i++) {
        pos.add(i,7+2*i);
        neg.add(i,11-3*i);
        constant.add(i,1);
        orthogonal.add(i,i*i);
    }
    assert(std::abs(pos.get()-1)<1.e-10 && std::abs(neg.get()+1)<1.e-10);
    assert(constant.get()==0 && std::abs(orthogonal.get())<1.e-10);
}
void reject(const Grid& coarse,const Grid& fine) {
    int supported=-1;
    try {
        (void)carve(coarse,fine,supported);
    } catch(const std::invalid_argument& error) {
        assert(std::string(error.what())=="No aligned edge support");
        return;
    }
    assert(false && "Unsubstantiated contour was accepted");
}

void refusals(const Grid& low,const Grid& high) {
    reject(low,low);
    reject(low,Grid(W,H-1));
    reject(low,Grid(W-1,H));
    reject(Grid(W/2,H/2),Grid(W,H));
    for(bool coarse:{false,true}) {
        for(int variant=0;variant<5;variant++) {
            Grid bad=coarse?low:high;
            for(auto& s:bad.samples) {
                if(variant==0) s.nx=-s.nx;
                if(variant==1) s.ny=-s.ny;
                if(variant==2) s.light=1-s.light;
                if(variant==3) std::swap(s.nx,s.ny);
                if(variant==4) s.ny=0;
            }
            assert(!bad.aligned());
            if(coarse) reject(bad,high); else reject(low,bad);
        }
        // Correlation alone says nothing about amplitude or agreement
        // between levels. Both of these fields still pass all four axes.
        Grid weak=coarse?low:high, opposite=weak;
        for(auto& s:weak.samples) { s.nx*=.02f; s.ny*=.02f; }
        for(auto& s:opposite.samples) {
            s.nx=-s.nx;s.ny=-s.ny;s.light=1-s.light;
        }
        for(float& z:opposite.z) z=255-z;
        assert(weak.aligned() && opposite.aligned());
        for(const auto* g:{&weak,&opposite}) {
            if(coarse) reject(*g,high); else reject(low,*g);
        }
    }
    auto a=field(2,true),b=field(1,true);
    assert(a.aligned() && b.aligned());
    reject(a,b); // support everywhere, not a narrow transition
}
bool changed(const rp::Detail& d) {
    return d.x!=0 || d.y!=0 || d.tone!=0 || d.warm!=0;
}
void local_gap(const Grid& low,const Grid& high) {
    for(bool coarse:{false,true}) {
        Grid g=coarse?low:high;
        int scale=coarse?2:1;
        // A short, locally reversed run embedded in an otherwise coherent
        // edge. The centre is beyond reach of either neighbouring shoulder.
        for(int y=54/scale;y<74/scale;y++)for(int x=38/scale;x<58/scale;x++)
            g.samples[y*g.w+x].nx*=-1;
        assert(g.aligned());
        int support=0;
        const auto s=coarse?carve(g,high,support):carve(low,g,support);
        assert(support>0);
        for(int y=61;y<67;y++) {
            assert(!changed(s.residual[y*W+47]));
            assert(changed(s.residual[y*W+143]));
        }
    }
}
void relief(const Grid& low,const Grid& high) {
    int supported=-1,expected=0,affected=0,flat=0;
    for(int y=6;y<H-6;y++)for(int x=6;x<W-6;x++) {
        auto a=high.at(y*W+x),b=low.at((y/2)*low.w+x/2);
        expected+=a.aligned() && b.aligned() && rp::edge::cosine(a.height,b.height)>=.75f;
    }
    auto s=carve(low,high,supported);
    assert(s.w==W && s.h==H && s.residual.size()==W*H);
    assert(supported==expected && supported>=W*H/200 && supported<=W*H/5);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++) {
        const auto& d=s.residual[y*W+x];
        assert(std::isfinite(d.x) && std::isfinite(d.y) && std::isfinite(d.tone) && std::isfinite(d.warm));
        assert(d.x*d.x+d.y*d.y<1 && std::abs(d.tone)<=255);
        bool interior=std::min({x,y,W-1-x,H-1-y})>=2;
        bool far=std::min({std::abs(x-48),std::abs(x-144),std::abs(y-36),std::abs(y-92)})>10;
        if(!interior || far) { assert(!changed(d)); ++flat; }
        affected+=changed(d);
    }
    assert(affected>0 && flat>W*H/3);
    auto at=[&](int x,int y){return s.residual[y*W+x];};
    // Mirrored shoulders must reverse direction without a cross-axis leak.
    for(int sign:{-1,1}) {
        int x=sign>0?48:144,y=sign>0?36:92;
        auto u=at(x,64),v=at(96,y);
        assert(sign*u.x<0 && std::abs(u.y)<1.e-5f);
        assert(sign*v.y>0 && std::abs(v.x)<1.e-5f);
        assert(sign*at(x-3,64).tone<0 && sign*at(x+2,64).tone>0);
        assert(sign*at(96,y-3).tone<0 && sign*at(96,y+2).tone>0);
    }
    std::printf("PASS contour %dx%d -> %dx%d, supported=%d affected=%d protected=%d\n",
                low.w,low.h,high.w,high.h,supported,affected,flat);
}
}
int main() {
    auto low=field(2),high=field(1);
    correlations();
    evidence(low,2);evidence(high,1);
    refusals(low,high);
    local_gap(low,high);
    relief(low,high);
}
