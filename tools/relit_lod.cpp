// Refit selected DXT levels of two verified stone and wood pairs.
#define main reliefpack_default
#include "reliefpack/worker.cpp"
#undef main

namespace relit {
struct Recipe {
    const char* name;
    float gain[3],singleAxis,limit;
};
constexpr Recipe stone={"37b3f468.tex",{.40f,.40f,.38f},.25f,14.f};
constexpr Recipe wood ={"53d5ce92.tex",{.38f,.40f,.36f},.04f,14.f};

struct Vec {
    float x,y;
    Vec operator-(Vec b)const{return {x-b.x,y-b.y};}
    float dot(Vec b)const{return x*b.x+y*b.y;}
};
struct Tap {Vec normal,residual;};

// Project both slopes onto the local residual direction. A linear ramp
// has opposite signs, while a spike rises above both neighbours. Require
// a peak in the fine signal as well as in its difference from the parent.
static float axis(const Tap& p,const Tap& a,const Tap& b,float sq){
    auto score=[&](const Tap& q){
        float rise=(p.normal-q.normal).dot(p.residual);
        float reversal=(p.residual-q.residual).dot(p.residual);
        return std::min(rise,reversal)/sq;
    };
    return smooth((std::min(score(a),score(b))-.05f)/.65f);
}

static void refine(Texture& tex,const Texture& base,int mip,const Recipe& recipe){
    const auto& line=tex.levels.at(mip);
    int w=line.w,pitch=w*4;
    check(w==(2048>>mip)&&line.h==w,"Unexpected level");
    // Work fine to coarse, freezing both input grids before encoding.
    std::vector<Sample> fine(w*w),parent(w*w/4);
    tex.read(fine,line,true);
    tex.read(parent,tex.levels.at(mip+1),true);
    std::vector<Tap> taps(w*w);
    for(int y=1;y<w-1;y++)for(int x=1;x<w-1;x++){
        int i=x+y*w,k=x/2+(y/2)*(w/2),du=(x&1)?1:-1,dv=(y&1)?w/2:-w/2;
        auto mean=[&](float Sample::*c){
            return (9*parent[k].*c+3*(parent[k+du].*c+parent[k+dv].*c)
                    +parent[k+du+dv].*c)/16.f;
        };
        Vec n{fine[i].nx,fine[i].ny};
        taps[i]={n,n-Vec{mean(&Sample::nx),mean(&Sample::ny)}};
    }
    Byte* dest=tex.bytes.data()+line.offset;
    const Byte* src=base.bytes.data()+line.offset;
    std::vector<Byte> prior(dest,dest+w*w);
    int eligible=0,accepted=0,seams=0;
    for(int y=4;y+4<w;y+=4)for(int x=4;x+4<w;x+=4){
        int offset=y/4*pitch+x*4;
        Pixel old[16],goal[16],original[16];
        decode(prior.data()+offset,true,old);
        decode(src+offset,true,original);
        bool ok=true,changed=false;
        for(int j=0;j<16;j++){
            Pixel p=old[j];
            if(p.r<247||std::abs(p.g-p.b)>14||norm2(p,true)>65025){ok=false;break;}
            goal[j]=p;
            int i=(y+j/4)*w+x+j%4;
            const Tap& t=taps[i];
            Vec r=t.residual;
            float sq=r.dot(r),length=127.5f*std::sqrt(sq);
            if(length<=1.5f)continue;
            float h=axis(t,taps[i-1],taps[i+1],sq),v=axis(t,taps[i-w],taps[i+w],sq);
            // A long groove peaks across its width only. Wood keeps
            // almost all of that signal, unlike a two-axis reversal.
            float activity=mix(std::sqrt(h*v),std::max(h,v),recipe.singleAxis);
            float gain=recipe.gain[mip-1]*activity*smooth((length-1.5f)/4.5f);
            float scale=std::min(gain,recipe.limit/length);
            if(scale*length<.5f)continue;
            goal[j]=update(p,{-scale*r.x,-scale*r.y,0,0},true,true);
            changed|=dist(p,goal[j],true,true)>0;
        }
        if(!ok||!changed)continue;
        eligible++;
        Byte* ptr=dest+offset;
        if(!encode(ptr,old,goal,true,true))continue;
        Pixel actual[16];decode(ptr,true,actual);
        for(int j=0;j<16;j++){
            auto a=actual[j];
            if(a.r<247||std::abs(a.g-a.b)>14||dist(original[j],a,true,true)>22*22||
               norm2(a,true)>std::max(65025,norm2(original[j],true))||
               (!dist(old[j],goal[j],true,true)&&dist(old[j],a,true,true)>3*3))ok=false;
        }
        if(!ok)std::memcpy(ptr,prior.data()+offset,16);
        else accepted++;
    }
    // A rollback can expose an edge on a previously verified neighbour.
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
            if(!edgeOK(old,prior.data()+offset,ptr,pitch,16,true)||
               !edgeOK(original,src+offset,ptr,pitch,16,true)){
                std::memcpy(ptr,prior.data()+offset,16);seams++;retry=true;
            }
        }
    }while(retry);
    std::cout<<(mip==1?"":",")<<"{\"mip\":"<<mip<<",\"eligible\":"<<eligible
             <<",\"accepted\":"<<accepted-seams<<",\"seams\":"<<seams<<"}";
}
// Colour phase. Only move luminance extrema supported by the coarser
// level. Keep monotone ramps, avoid following an edge into another plank.
static void colour(Texture& tex,const Texture& base,int mip,bool timber){
    const auto& line=tex.levels.at(mip);
    const int w=line.w,step=tex.step,pitch=w*step/4;
    check(w==(2048>>mip)&&line.h==w,"Unexpected colour level");
    std::vector<Sample> fine(w*w),parent(w*w/4);
    tex.read(fine,line,false);
    tex.read(parent,tex.levels.at(mip+1),false);
    Byte* dest=tex.bytes.data()+line.offset;
    const Byte* src=base.bytes.data()+line.offset;
    std::vector<Byte> prior(dest,dest+w*pitch/4);
    int eligible=0,accepted=0,seams=0;
    for(int y=4;y+4<w;y+=4)for(int x=4;x+4<w;x+=4){
        int offset=y/4*pitch+x/4*step;
        Pixel old[16],goal[16],original[16];
        decode(prior.data()+offset,tex.bc3,old);
        decode(src+offset,tex.bc3,original);
        bool changed=false,ok=true;
        for(int j=0;j<16;j++){
            auto p=old[j];
            goal[j]=p;
            int u=x+j%4,v=y+j/4,i=v*w+u,k=u/2+v/2*(w/2);
            int du=(u&1)?1:-1,dv=(v&1)?w/2:-w/2;
            auto at=[&](int a){return parent[a].light;};
            float coarse=(9*at(k)+3*(at(k+du)+at(k+dv))+at(k+du+dv))/16;
            float diff=(fine[i].light-coarse)*255.f;
            if(std::abs(diff)<2.f)continue;
            float direction=diff<0?-1.f:1.f;
            auto support=[&](int delta){
                return std::min((fine[i].light-fine[i-delta].light)*direction,
                                (fine[i].light-fine[i+delta].light)*direction)*255.f;
            };
            float h=support(1),v0=support(w);
            float peak=std::max(h,v0),across=std::min(h,v0);
            if(peak<=2.f)continue;
            float activity=mix(timber?.20f:.36f,1.f,smooth((across-1.f)/6.f));
            // Protect hard silhouettes and avoid crossing either shoulder.
            const float stoneGain[3]={.52f,.34f,.33f};
            const float plankGain[3]={.54f,.45f,.40f};
            float scale=(timber?plankGain:stoneGain)[mip-1]*activity*smooth((peak-2.f)/6.f);
            float shift=-direction*std::min({mip==1?14.f:11.f,std::abs(diff)*scale,.47f*peak});
            if(std::abs(shift)<.55f)continue;
            goal[j]=update(p,{0,0,shift,0},false,tex.bc3);
            changed|=delta(goal[j],p)>0;
        }
        if(!changed)continue;
        eligible++;
        Byte* ptr=dest+offset;
        if(!encode(ptr,old,goal,tex.bc3,false))continue;
        Pixel actual[16];decode(ptr,tex.bc3,actual);
        int dr=0,dg=0,db=0;
        for(int j=0;j<16;j++){
            auto a=actual[j],p=old[j],o=original[j];
            dr+=a.r-p.r;dg+=a.g-p.g;db+=a.b-p.b;
            if(a.a!=p.a||a.a!=o.a||delta(o,a)>4*21*21||
               std::abs((a.r-p.r)-(a.g-p.g))>8||std::abs((a.g-p.g)-(a.b-p.b))>8||
               (!delta(goal[j],p)&&delta(p,a)>4*4*4))ok=false;
        }
        if(std::max({std::abs(dr),std::abs(dg),std::abs(db)})>40)ok=false;
        if(!ok)std::memcpy(ptr,prior.data()+offset,step);
        else accepted++;
    }
    bool retry;
    do{
        retry=false;
        for(int y=4;y+4<w;y+=4)for(int x=4;x+4<w;x+=4){
            int offset=y/4*pitch+x/4*step;
            Byte* ptr=dest+offset;
            if(!std::memcmp(ptr,prior.data()+offset,step))continue;
            Pixel old[16],original[16];
            decode(prior.data()+offset,tex.bc3,old);
            decode(src+offset,tex.bc3,original);
            if(!edgeOK(old,prior.data()+offset,ptr,pitch,step,false)||
               !edgeOK(original,src+offset,ptr,pitch,step,false)){
                std::memcpy(ptr,prior.data()+offset,step);seams++;retry=true;
            }
        }
    }while(retry);
    std::cout<<(mip==1?"":",")<<"{\"mip\":"<<mip<<",\"eligible\":"<<eligible
             <<",\"accepted\":"<<accepted-seams<<",\"seams\":"<<seams<<"}";
}
}

int main(int argc,char** argv){
    try{
        check(argc==4,"Expected BASE PRIOR OUT");
        auto input=fs::canonical(argv[1]),prior=fs::canonical(argv[2]),out=fs::canonical(argv[3]);
        check(fs::is_directory(out)&&fs::is_empty(out)&&out!=prior&&out!=input,"Stage separately");
        const char* prefix="{";
        for(const auto& recipe:{relit::stone,relit::wood}){
            Texture original(input/recipe.name),texture(prior/recipe.name);
            for(const auto* t:{&original,&texture})
                check(t->bc3&&t->levels.size()==12&&t->levels[0].w==2048&&t->levels[0].h==2048,
                      "Wrong AG normal format");
            std::cout<<prefix<<"\""<<recipe.name<<"\":[";
            for(int i=1;i<=3;i++)relit::refine(texture,original,i,recipe);
            texture.store(out/recipe.name);
            std::cout<<"]";prefix=",";
        }
        for(bool timber:{false,true}){
            const char *name=timber?"09b78fe1.tex":"0ee03349.tex";
            Texture original(input/name),texture(prior/name);
            for(const auto* t:{&original,&texture})
                check(t->bc3!=timber&&t->levels.size()==12&&t->levels[0].w==2048&&t->levels[0].h==2048,
                      "Wrong colour format");
            std::cout<<",\""<<name<<"\":[";
            for(int i=1;i<=3;i++)relit::colour(texture,original,i,timber);
            texture.store(out/name);
            std::cout<<"]";
        }
        std::cout<<"}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
