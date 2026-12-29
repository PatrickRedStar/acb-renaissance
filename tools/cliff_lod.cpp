// Post-compression decision on the intermediate colour mips of one cliff.
// Resolve ambiguous blocks using the already decoded fine and coarse levels.
// The high-resolution colour and every normal byte stay as authored.
#define main standard_single_pair
#include "reliefpack/worker.cpp"
#undef main

namespace cliff {
struct Plane {
    int w,h;
    std::vector<Sample> pixels;
    Plane(Texture& map,int level,bool normal) {
        const auto& d=map.levels.at(level);
        w=d.w;h=d.h;
        pixels.resize(size_t(w)*h);
        map.read(pixels,d,normal);
    }
    Sample at(float u,float v) const {
        float x=u*w-.5f,y=v*h-.5f;
        int i=int(x),j=int(y);
        check(x>=0&&y>=0&&i+1<w&&j+1<h,"Out of range projection");
        float a=x-i,b=y-j;
        auto& p=pixels;
        int k=j*w+i;
        auto sample=[&](float Sample::*c) {
            return (1-b)*((1-a)*p[k].*c+a*p[k+1].*c)+b*((1-a)*p[k+w].*c+a*p[k+w+1].*c);
        };
        return {sample(&Sample::light),sample(&Sample::nx),sample(&Sample::ny)};
    }
};
using Lights=std::array<float,3>;
static Lights illumination(const Sample& p){
    float x=p.nx,y=p.ny,z=std::sqrt(std::max(0.f,1.f-x*x-y*y));
    auto gain=[](float d){return .27f+1.15f*unit(d);};
    return {gain(.90f*x-.30f*y+.32f*z),gain(.28f*x+.64f*y+.71f*z),gain(-.90f*x+.30f*y+.32f*z)};
}
struct Risk {
    float peak=0,power=0;
    int hard=0;
    void sample(float left,float value,float right){
        // A reversal must leave the range spanned by both neighbours.
        float d=std::abs(value-std::clamp(value,std::min(left,right),std::max(left,right)));
        peak=std::max(peak,d);
        float excess=std::max(0.f,d-5.f);
        power+=excess*excess;
        hard+=d>=8.f;
    }
    bool worse(const Risk& ref)const{
        return (peak>7.f&&peak>ref.peak+1.f)||hard>ref.hard||power>ref.power+6.f;
    }
};
struct Score {
    Risk old[3],trial[3];
    // Mix encoded directions before reconstructing z. A simple interpolation
    // of the lit endpoints misses reversals around the terminator.
    void probe(const Sample* p,float keep,float proposed,int level) {
        if(keep==proposed)return;
        // A modified block may be at the centre OR either endpoint
        // of a reversal in the neighbouring LOD. Test all three roles.
        for(int center=-1;center<=1;center++){
            if(level+center<1)continue;
            for(float bias:{-.25f,0.f,.125f}){
                Lights prev[3],next[3];
                for(int t=0;t<3;t++){
                    float dt=bias+.5f*(t-1);
                    int i=center+2,j=i+(dt<0?-1:1);
                    float f=std::abs(dt);
                    auto gain=illumination({0,(1-f)*p[i].nx+f*p[j].nx,(1-f)*p[i].ny+f*p[j].ny});
                    float prior=(1-f)*(i==2?keep:p[i].light)+f*(j==2?keep:p[j].light);
                    float changed=(1-f)*(i==2?proposed:p[i].light)+f*(j==2?proposed:p[j].light);
                    for(int k=0;k<3;k++) {
                        prev[t][k]=255*gain[k]*prior;
                        next[t][k]=255*gain[k]*changed;
                    }
                }
                for(int k=0;k<3;k++) {
                    old[k].sample(prev[0][k],prev[1][k],prev[2][k]);
                    trial[k].sample(next[0][k],next[1][k],next[2][k]);
                }
            }
        }
    }
    bool allow()const{
        for(int k=0;k<3;k++)if(trial[k].worse(old[k]))return false;
        return true;
    }
};
static std::array<int,3> filter(Texture& original,Texture& trial,Texture& normal,int l) {
    const auto& d=trial.levels.at(l);
    const auto* src=original.bytes.data()+d.offset;
    auto* out=trial.bytes.data()+d.offset;
    int w=d.w,h=d.h,stride=w*2;
    std::vector<Plane> colors,normals;
    for(int k=std::max(l-2,0);k<=l+2;k++){
        colors.emplace_back(trial,k,false);
        normals.emplace_back(normal,k,true);
    }
    Plane baseline(original,l,false);
    int seen=0,rejected=0,edges=0;
    for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4){
        int i=y/4*stride+x*2;
        if(!std::memcmp(src+i,out+i,8))continue;
        check(x>0&&y>0&&x+4<w&&y+4<h,"Unexpected border change");
        ++seen;
        Score s;
        // Finer charts are sampled at half-texel spacing. For coarser
        // mips offset an extra quarter texel to sample the smaller features.
        int side=l==1?8:16;
        for(int j=0;j<side*side;j++){
            float u=(x+(j%side+.5f)*(4.f/side))/w,v=(y+(j/side+.5f)*(4.f/side))/h;
            Sample p[5]={};
            for(int k=l==1?1:0;k<=4;k++){
                const auto& n=normals[k-(l==1)];
                const auto& c=colors[k-(l==1)];
                // Keep the entire footprint inside the chart.
                if(u*n.w<.5f||v*n.h<.5f||u*n.w>=n.w-.5f||v*n.h>=n.h-.5f)break;
                p[k]=n.at(u,v);
                p[k].light=c.at(u,v).light;
                if(k==4)s.probe(p,baseline.at(u,v).light,p[2].light,l);
            }
        }
        if(!s.allow()){std::memcpy(out+i,src+i,8);++rejected;}
    }
    // A changed neighbour may no longer fit the restored block.
    bool retry;
    do{
        retry=false;
        for(int y=4;y+4<h;y+=4)for(int x=4;x+4<w;x+=4){
            int i=y/4*stride+x*2;
            if(!std::memcmp(src+i,out+i,8))continue;
            Pixel p[16];decode(src+i,false,p);
            if(!edgeOK(p,src+i,out+i,stride,8,false)){
                std::memcpy(out+i,src+i,8);++edges;retry=true;
            }
        }
    }while(retry);
    return {seen,rejected,edges};
}
static void run(int argc,char** argv){
    check(argc==4,"Expected original, atlas, empty output");
    auto src=fs::canonical(argv[1]),build=fs::canonical(argv[2]),dest=fs::canonical(argv[3]);
    check(fs::is_directory(dest)&&fs::is_empty(dest)&&dest!=src&&dest!=build,"Expected empty output");
    const char* c="cd433d35.tex";const char* n="8f3acbf7.tex";
    Texture a(src/c),b(build/c),t(build/n);
    check(!a.bc3&&!b.bc3&&!t.bc3&&a.levels.size()==13&&t.levels.size()==12&&
          a.levels[0].w==4096&&a.levels[0].h==2048&&t.levels[0].w==2048&&t.levels[0].h==1024&&
          a.bytes.size()==b.bytes.size()&&!std::memcmp(a.bytes.data(),b.bytes.data(),20),"Wrong pair");
    std::cout<<"[";
    for(int i=4;i>=1;--i){
        auto v=filter(a,b,t,i);
        std::cout<<(i==4?"":",")<<"{\"mip\":"<<i<<",\"source_changes\":"<<v[0]
                 <<",\"reverted\":"<<v[1]<<",\"seams\":"<<v[2]<<"}";
    }
    std::cout<<"]\n";
    b.store(dest/c);t.store(dest/n);
}
}
#ifndef CLIFF_TEST
int main(int argc,char** argv){
    try {cliff::run(argc,argv);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
#endif
