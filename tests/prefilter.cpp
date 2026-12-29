// Use the very same BC decoder and XY stencil as the production worker.
#define main rp_worker_main
#include "../tools/reliefpack/worker.cpp"
#undef main
#include <cassert>
int main(int argc,char **argv){
    assert(argc==2);
    {
        // Match the average of four bilinear fine-grid samples.
        Surface trial{16,8,std::vector<Detail>(128)};
        for(int i=0;i<128;++i)trial.residual[i]={.002f*(i%11),-.01f*(i%7),.3f*i,.77f*i};
        const auto src=trial;
        integratePanelXY(trial);
        for(int y=1;y<7;++y)for(int x=1;x<15;++x){
            Detail expected;
            for(int v:{0,1})for(int u:{0,1})
                expected+=src.sample(2*x+u,2*y+v,32,16)*.25f;
            const int i=y*16+x;
            const auto d=trial.residual[i];
            assert(d.tone==src.residual[i].tone&&d.warm==src.residual[i].warm);
            assert(std::abs(d.x-expected.x)<1.e-7f&&std::abs(d.y-expected.y)<1.e-7f);
        }
    }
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
    {
        Surface field{16,16,std::vector<Detail>(256)};
        for(int variant:{0,1,2})for(int level:{16,8}){
            ToneFilter f(tex,tex.match(level),field,variant);
            Detail d{.1f,.2f,3.f,.4f};
            f.adjust(d,3,3,1);
            assert(d.tone==3.f);
            if(!variant){assert(f.taps.empty());continue;}
            int i=3*level+3;
            f.taps[i+1].tone=10;
            f.taps[i+1].y=f.taps[i].y+45;
            f.adjust(d,3,3,1);
            assert(d.tone==3.f);
            f.taps[i+1].y=f.taps[i].y;
            f.adjust(d,3,3,1);
            assert(std::abs(d.tone-(3.f+2.5f*f.integration))<1.e-6f);
            assert(d.x==.1f && d.y==.2f && d.warm==.4f);
            assert(field.residual[i+1].tone==0.f);
        }
    }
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
