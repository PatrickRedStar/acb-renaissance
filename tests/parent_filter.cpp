// Standalone CPU test. Pass a fresh temporary .tex path as the only argument.
#define main rp_worker_main
#include "../tools/reliefpack/worker.cpp"
#undef main

namespace {
constexpr int W=1024,H=32;

// Three rectangular BC3 levels. The first half is a shallow brightness step.
// The second half identifies parent rows and columns. Every block contains
// all eight opacity selectors, including zero and full opacity.
Texture fixture(const char* path){
    std::vector<Byte> file(20+W*H+W*H/4+W*H/16);
    std::memcpy(file.data(),"HD01",4);
    emit(file.data()+4,W,4);emit(file.data()+8,H,4);
    std::memcpy(file.data()+12,"DXT5",4);emit(file.data()+16,3,4);
    for(size_t off=20;off<file.size();off+=16){
        Byte* block=file.data()+off;
        block[0]=255;
        for(int k:{2,5})emit(block+k,0xfac688u,3);
        U32 color=0x7bcfu;
        if(off>=20+W*H){
            int n=int((off-20-W*H)/16);
            color=0x8430u;
            if(n%(W/8)>=W/16)color+=n/(W/8)+(n%(W/8))%5;
        }
        emit(block+8,color,2);
    }
    FILE* out=std::fopen(path,"wbx");
    check(out,"Expected a fresh temporary file");
    bool written=std::fwrite(file.data(),1,file.size(),out)==file.size();
    check(std::fclose(out)==0 && written,"Cannot write fixture");
    return Texture(path);
}

void expect(const ToneFilter& f,int x,int y,float weight,float delta){
    Detail d{.1f,-.2f,3.f,.4f};
    f.adjust(d,x,y,weight);
    check(std::abs(d.tone-(3.f+delta))<2.e-6f,"Unexpected tone correction");
    check(d.x==.1f && d.y==-.2f && d.warm==.4f,"Changed non-tone residual");
}

void projection(const Texture& tex,const Surface& field,int mode){
    ToneFilter f(tex,tex.match(W),field,mode);
    check(f.coarse.size()==W*H/4 && f.taps.size()==W*H,"Wrong snapshot size");
    for(int y=0;y<H/2;++y)for(int x=0;x<W/2;++x){
        auto color=0x8430u+(x<W/4?0:y/4+(x/4)%5);
        check(f.coarse[y*(W/2)+x]==255.f*luma(rgb(color)),"Wrong parent decode or stride");
    }
    const float gain=mode==ToneFilter::Parent?.26f:.48f;
    std::fill(f.taps.begin(),f.taps.end(),ToneFilter::Tap{128.f,0.f});
    std::fill(f.coarse.begin(),f.coarse.end(),128.f);
    // Measure the impulse response at all four fine pixel phases. Compute
    // the reference from texel centres, including five taps outside support.
    for(int y:{14,15})for(int x:{14,15}){
        float u=(x+.5f)*.5f-.5f,v=(y+.5f)*.5f-.5f;
        for(int j=6;j<=8;++j)for(int i=6;i<=8;++i){
            float w=std::max(0.f,1.f-std::abs(i-u))*std::max(0.f,1.f-std::abs(j-v));
            auto& tap=f.coarse[j*(W/2)+i];
            tap=136.f;
            expect(f,x,y,.5f,4.f*w*gain);
            expect(f,x,y,0.f,0.f);
            tap=128.f;
        }
    }
    for(int offset:{-W,-1,1,W}){
        auto& next=f.taps[14*W+14+offset];
        next={128.f,8.f};expect(f,14,14,.5f,.5f);
        next.y=153.f;expect(f,14,14,.5f,.25f);
        next.y=166.f;expect(f,14,14,1.f,0.f);
        next={128.f,0.f};
    }
    for(float sign:{-1.f,1.f}){
        for(float step:{8.f,12.f,25.f,38.f}){
            std::fill(f.coarse.begin(),f.coarse.end(),128.f+sign*step);
            float gate=step<=12.f?1.f:step==25.f?.5f:0.f;
            expect(f,14,14,1.f,sign*gate*std::min(4.f,gain*step));
        }
    }
}

void curvature(const Texture& tex,const Surface& field){
    ToneFilter pyramid(tex,tex.match(W),field,ToneFilter::Pyramid);
    std::fill(pyramid.taps.begin(),pyramid.taps.end(),ToneFilter::Tap{128.f,0.f});
    std::fill(pyramid.coarse.begin(),pyramid.coarse.end(),138.f);
    expect(pyramid,9,7,.25f,4.f);
    for(int mode:{ToneFilter::Slope,ToneFilter::Curve}){
        ToneFilter f(tex,tex.match(W),field,mode);
        check(f.distant.size()==W*H/16,"Wrong secondary snapshot");
        std::fill(f.taps.begin(),f.taps.end(),ToneFilter::Tap{128.f,0.f});
        std::fill(f.coarse.begin(),f.coarse.end(),138.f);
        std::fill(f.distant.begin(),f.distant.end(),150.f);
        expect(f,12,12,1.f,0.f);
        std::fill(f.distant.begin(),f.distant.end(),138.f);
        for(int y=12;y<16;y++)for(int x=12;x<16;x++){
            float u=(x+.5f)*.25f-.5f,v=(y+.5f)*.25f-.5f;
            for(int j=2;j<=4;j++)for(int i=2;i<=4;i++){
                float w=std::max(0.f,1.f-std::abs(i-u))*std::max(0.f,1.f-std::abs(j-v));
                float response=smooth((200.f*w-5.f)/150.f);
                auto& tap=f.distant[j*(W/4)+i];
                tap=118.f;
                expect(f,x,y,.5f,response*(mode==ToneFilter::Slope?1.4f:2.5f));
                tap=138.f;
            }
        }
    }
}

void encoded(Texture tex,const Surface& field,int mode){
    const auto prior=tex.bytes;
    Counts stats;
    apply(tex,tex.match(W),field,false,stats,Stone,false,false,mode);
    if(!mode){
        check(prior==tex.bytes && stats.modified==0,"Bypass altered input");
        return;
    }
    check(stats.modified>0 && stats.levels==1,"Expected a real RGB refit");
    const size_t parent=tex.match(W/2).offset;
    check(std::equal(prior.begin()+parent,prior.end(),tex.bytes.begin()+parent),"Parent changed");
    int changed=0;
    for(int y=0;y<H;y+=4)for(int x=0;x<W;x+=4){
        size_t off=20+y*W+4*x;
        const Byte *a=prior.data()+off,*b=tex.bytes.data()+off;
        check(!std::memcmp(a,b,8),"BC3 opacity plane changed");
        if(std::memcmp(a+8,b+8,8)){
            check(x && y && x+4<W && y+4<H,"Perimeter changed");
            ++changed;
        }
    }
    check(changed==stats.modified,"Wrong refit count");
}
}

int main(int argc,char** argv){
    check(argc==2,"Pass a new .tex path");
    const Texture tex=fixture(argv[1]);
    Surface field{W,H,std::vector<Detail>(W*H)};
    // The last mip has no parent. The disabled path must not look for one.
    ToneFilter off(tex,tex.match(W/4),field,0);
    check(off.taps.empty() && off.coarse.empty(),"Bypass built a snapshot");
    expect(off,7,7,1.f,0.f);
    encoded(tex,field,0);
    curvature(tex,field);
    for(int mode:{ToneFilter::Parent,ToneFilter::Blend}){
        projection(tex,field,mode);
        encoded(tex,field,mode);
    }
    puts("Parent colour projection, four directions, edge rejection, BC3 alpha and bypass passed");
    return 0;
}
