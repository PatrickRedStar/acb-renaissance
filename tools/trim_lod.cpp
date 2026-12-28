// An optional post-encode pass only for the AG normal of the reviewed trim.
// The geometric field, diffuse, native level and distant tail do not change.
#define main reliefpack_default
#include "reliefpack/worker.cpp"
#undef main

namespace trim {
constexpr int N=2048;
static bool selected(int x,int y,int side){
    int f=side/256;
    bool upper=y>=96*f && y+4<=112*f && x>=44*f && x+4<=220*f;
    bool face=y>=132*f && y+4<=188*f;
    bool sill=y>=224*f && y+4<=240*f && x>=8*f && x+4<=248*f;
    return upper || face || sill;
}
static void refine(Texture& tex,const Texture& base,int mip){
    const Level& line=tex.levels.at(mip);
    const int w=line.w,pitch=w*4;
    check(w==N>>mip && line.h==w,"Unexpected level");
    // Process fine to coarse so the reference is still the accepted map.
    std::vector<Sample> samples(w*w/4);
    tex.read(samples,tex.levels.at(mip+1),true);
    Byte* dest=tex.bytes.data()+line.offset;
    const Byte* src=base.bytes.data()+line.offset;
    std::vector<Byte> prior(dest,dest+w*w);
    int seen=0,accepted=0,restored=0;
    for(int y=4;y+4<w;y+=4)for(int x=4;x+4<w;x+=4){
        if(!selected(x,y,w))continue;
        int offset=y/4*pitch+x*4;
        Pixel old[16],goal[16],original[16];
        decode(prior.data()+offset,true,old);
        decode(src+offset,true,original);
        bool ok=true;
        for(int i=0;i<16;i++){
            int u=x+i%4,v=y+i/4;
            int k=u/2+v/2*(w/2),du=(u&1)?1:-1,dv=(v&1)?w/2:-w/2;
            auto mean=[&](float Sample::*component){
                return (9*samples[k].*component+3*(samples[k+du].*component+samples[k+dv].*component)
                        +samples[k+du+dv].*component)/16.f;
            };
            const auto& p=old[i];
            if(p.r<247 || std::abs(p.g-p.b)>14 || norm2(p,true)>65025){ok=false;break;}
            float dx=mean(&Sample::nx)-(p.a/127.5f-1);
            float dy=mean(&Sample::ny)-(p.g/127.5f-1);
            // Bound angular motion. A sharp edge is not a request to
            // replace the direction by an unrelated adjacent surface.
            float length=std::sqrt(dx*dx+dy*dy);
            float scale=std::min(.36f,(13.f/127.5f)/std::max(.0001f,length));
            goal[i]=update(p,{scale*dx,scale*dy,0,0},true,true);
        }
        if(!ok) continue;
        seen++;
        Byte* ptr=dest+offset;
        if(!encode(ptr,old,goal,true,true))continue;
        Pixel actual[16];decode(ptr,true,actual);
        for(int j=0;j<16;j++){
            const auto& a=actual[j];
            if(a.r<247 || std::abs(a.g-a.b)>14 || dist(original[j],a,true,true)>22*22 ||
               norm2(a,true)>std::max(65025,norm2(original[j],true)))ok=false;
        }
        if(!ok)std::memcpy(ptr,prior.data()+offset,16);
        else accepted++;
    }
    bool retry;
    do{
        retry=false;
        for(int y=4;y+4<w;y+=4)for(int x=4;x+4<w;x+=4){
            int offset=y/4*pitch+x*4;
            Byte* ptr=dest+offset;
            if(!std::memcmp(ptr,prior.data()+offset,16))continue;
            Pixel old[16],original[16];
            decode(prior.data()+offset,true,old);
            decode(src+offset,true,original);
            if(!edgeOK(old,prior.data()+offset,ptr,pitch,16,true) ||
               !edgeOK(original,src+offset,ptr,pitch,16,true)){
                std::memcpy(ptr,prior.data()+offset,16);restored++;retry=true;
            }
        }
    }while(retry);
    std::cout<<(mip==1?"":",")<<"{\"mip\":"<<mip<<",\"eligible\":"<<seen
             <<",\"accepted\":"<<accepted-restored<<",\"seams\":"<<restored<<"}";
}
}
int main(int argc,char** argv){
    try{
        check(argc==4,"Expected base maps, previous maps, empty staging directory");
        auto input=fs::canonical(argv[1]),prior=fs::canonical(argv[2]),out=fs::canonical(argv[3]);
        check(fs::is_directory(out)&&fs::is_empty(out)&&out!=prior&&out!=input,"Stage separately");
        const char* n="d8486d16.tex";
        Texture original(input/n),texture(prior/n);
        for(const auto* t:{&original,&texture})
            check(t->bc3 && t->levels.size()==12 &&
                  t->levels[0].w==trim::N && t->levels[0].h==trim::N,"Wrong trim normal");
        std::cout<<"[";
        for(int i=1;i<=3;i++)trim::refine(texture,original,i);
        std::cout<<"]\n";
        texture.store(out/n);
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
