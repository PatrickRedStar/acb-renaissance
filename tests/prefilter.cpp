// Use the very same BC decoder and XY stencil as the production worker.
#define main rp_worker_main
#include "../tools/reliefpack/worker.cpp"
#undef main
#include <cassert>
int main(int argc,char **argv){
    assert(argc==2);
    std::vector<Byte> file(20+256+64);
    std::memcpy(file.data(),"HD01",4);
    for(int k:{4,8})emit(file.data()+k,16,4);
    std::memcpy(file.data()+12,"DXT5",4);
    emit(file.data()+16,2,4);
    for(size_t pos=20;pos<file.size();pos+=16){
        file[pos]=128;
        emit(file.data()+pos+8,0xfc10u,2);
    }
    {
        std::ofstream out(argv[1],std::ios::binary);
        assert(out.write((const char*)file.data(),file.size()));
    }
    Texture tex(argv[1]);
    Prefilter base(tex,tex.match(16),Profile,true);
    Prefilter mid(tex,tex.match(8),Profile,true);
    Prefilter bypass(tex,tex.match(8),Profile,false);
    Detail start{.05f,-.05f,2.f,-2.f},a=start,b=start,c=start;
    base.adjust(a,3,3,1);mid.adjust(b,3,3,1);bypass.adjust(c,3,3,1);
    assert(c.x==start.x&&c.y==start.y&&a.x>0&&a.x> b.x&&a.x<c.x);
    assert(a.tone==2.f&&b.tone==2.f&&a.warm==-2.f&&b.warm==-2.f);
    auto step=[&](Prefilter& p,int offset,int du,int dv){
        auto saved=p.grid;
        int idx=3*p.width+3+offset;
        auto& val=p.grid.at(idx);
        val.u+=du;val.v+=dv;
        Detail sample;
        p.adjust(sample,3,3,1);
        p.grid.swap(saved);
        return sample;
    };
    for(int sign:{-1,1}){
        auto flat=step(mid,sign,0,0);
        auto edge=step(mid,sign,sign*90,0);
        auto near=step(base,sign,sign*24,0);
        auto far=step(mid,sign,sign*24,0);
        auto rotated=step(mid,sign*8,0,sign*24);
        assert(!flat.x&&!flat.y&&!edge.x&&!edge.y);
        assert(near.x*sign>0&&near.x*sign<far.x*sign);
        assert(far.x==rotated.y&&!rotated.x&&!far.y);
    }
    puts("XY mip correction: smooth and hard slopes, symmetry, bypass and colour invariance passed");
    return 0;
}
