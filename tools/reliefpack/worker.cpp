// One local pair per process. The caller publishes only completely verified pairs.
#include "signal.hpp"
#include "contour.hpp"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <memory>
#include <limits>
#include <cerrno>

using namespace rp;
namespace fs=std::filesystem;
static void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
struct Level {int w,h;size_t offset;};
struct Texture{
    std::vector<Level> levels;
    std::vector<Byte> bytes;
    bool bc3;
    int step;
    explicit Texture(const fs::path& filename){
        check(fs::is_regular_file(filename)&&!fs::is_symlink(filename),"Bad input path");
        size_t length=fs::file_size(filename);
        check(length>20&&length<=26000000,"Bad input length");
        bytes.resize(length);
        std::ifstream input(filename,std::ios::binary);
        check(bool(input.read(reinterpret_cast<char*>(bytes.data()),length)),"Read failure");
        const auto* b=bytes.data();
        check(!std::memcmp(b,"HD01",4),"Not HD01");
        bc3=!std::memcmp(b+12,"DXT5",4);step=bc3?16:8;
        check(bc3||!std::memcmp(b+12,"DXT1",4),"Unsupported compression");
        U32 w=value(b+4,4),h=value(b+8,4),n=value(b+16,4);
        check(w&&h&&!(w&(w-1))&&!(h&(h-1))&&w<=4096&&h<=4096&&n>0&&n<=13,"Bad map dimensions");
        size_t pos=20;
        for(U32 i=0;i<n;++i){
            levels.push_back({int(w),int(h),pos});
            pos+=((w+3)/4)*((h+3)/4)*step;
            check(pos<=length&&((w>1||h>1)||i+1==n),"Truncated or repeated mip");
            w=std::max(1u,w/2);h=std::max(1u,h/2);
        }
        check(pos==length,"Unexpected mip tail");
    }
    const Level& match(int size)const{
        for(auto& q:levels)if(std::max(q.w,q.h)==size)return q;
        throw std::runtime_error("No shared mip");
    }
    void read(std::vector<Sample>& src,const Level& dim,bool normal){
        const Byte* ptr=bytes.data()+dim.offset;
        int outside=0,pattern=0,holes=0;
        for(int y=0;y<dim.h;y+=4)for(int x=0;x<dim.w;x+=4,ptr+=step){
            Pixel p[16];decode(ptr,bc3,p);
            for(int j=0;j<16;++j){
                auto& s=src[(y+j/4)*dim.w+x+j%4];
                if(normal){
                    s.nx=(bc3?p[j].a:p[j].r)/127.5f-1;
                    s.ny=p[j].g/127.5f-1;
                    outside+=norm2(p[j],bc3)>255*255;
                    pattern+=bc3?(p[j].r<247||std::abs(p[j].g-p[j].b)>14):p[j].b<115;
                }else{
                    holes+=!bc3&&!p[j].a;
                    s.light=luma(p[j]);
                }
            }
        }
        int area=dim.w*dim.h;
        check(!holes,"Cutout diffuse requires separate processing");
        check(100LL*outside<=3LL*area,"Too many invalid directions");
        check(100LL*pattern<=area,"Uncertain normal channel layout");
    }
    void store(const fs::path& path)const{
        FILE* file=std::fopen(path.c_str(),"wbx");
        check(file,"Cannot create a fresh output");
        bool wrote=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();
        bool closed=std::fclose(file)==0;
        check(wrote&&closed,"Output write failure");
    }
};
struct Counts{int total=0,modified=0,levels=0;};
// Check every newly steep transition on the *encoded* block, including
// neighbours already written in raster order and those still unchanged.
// The unmodified block is always a safe last resort because its predecessors
// were checked against this original footprint.
static bool edgeOK(const Pixel* old,const Byte* prior,const Byte* dest,int pitch,int step,bool normal){
    bool bc3=step==16;
    Pixel q[16];decode(dest,bc3,q);
    auto distance=[&](Pixel a,Pixel b){
        int x=std::abs((normal&&bc3?a.a:a.r)-(normal&&bc3?b.a:b.r));
        int y=std::abs(a.g-b.g);
        return std::max({x,y,normal?0:std::abs(a.b-b.b)});
    };
    auto bad=[&](Pixel a,Pixel b,Pixel c,Pixel d){
        return distance(c,d)>=23 && distance(a,b)<=9;
    };
    for(int i=0;i<16;++i){
        if(i%4&&bad(old[i],old[i-1],q[i],q[i-1]))return false;
        if(i>=4&&bad(old[i],old[i-4],q[i],q[i-4]))return false;
    }
    for(int dir=0;dir<4;++dir){
        int stride=dir<2?step:pitch,shift=(dir%2==0?-1:1)*stride;
        Pixel a[16],b[16];
        decode(prior+shift,bc3,a);
        decode(dest+shift,bc3,b);
        for(int j=0;j<4;++j){
            int i=dir<2?4*j+3*(dir%2):j+12*(dir%2);
            int k=dir<2?4*j+3*(1-dir%2):j+12*(1-dir%2);
            if(bad(old[i],a[k],q[i],b[k]))return false;
        }
    }
    return true;
}
static Pixel update(Pixel p,const Detail& d,bool normal,bool bc3){
    if(normal){
        float x=(bc3?p.a:p.r)/127.5f-1,y=p.g/127.5f-1;
        if(x*x+y*y>=.94f)return p;
        x+=d.x;y+=d.y;
        float len=x*x+y*y;
        if(len>.94f){float f=std::sqrt(.94f/len); x*=f;y*=f;}
        Byte u=Byte(clamp8(127.5f*(1+x))),v=Byte(clamp8(127.5f*(1+y)));
        if(bc3)return {255,v,v,u};
        return {u,v,Byte(clamp8(127.5f*(1+std::sqrt(std::max(0.f,1.f-x*x-y*y))))),255};
    }
    float gain=unit(luma(p)*4.f);
    auto channel=[&](int c,float warm){
        return Byte(clamp8(c+gain*((.68f+.32f*c/128.f)*d.tone+d.warm*warm)));
    };
    return {channel(p.r,1.f),channel(p.g,-.14f),channel(p.b,-.95f),p.a};
}
// Suppress the subpixel component on receding surfaces. Decode the old
// mip before rewriting blocks so neighbouring taps do not depend on order.
// A hard normal break must not seed the opposite side of the discontinuity.
struct Prefilter {
    struct XY { Byte u,v; };
    int width;
    float strength,detail;
    std::vector<XY> grid;
    Prefilter(const Texture& input,const Level& dim,Kind kind,bool enabled,bool strong=false):
        width(dim.w),strength(0),detail(1) {
        if(!enabled)return;
        bool full=dim.w==input.levels[0].w;
        bool profile=kind==Profile;
        float gain=kind==Metal||kind==Marble?.4f:1.f;
        strength=gain*(full?.075f:(strong?.50f:.36f));
        detail=full?(profile?.78f:1.f):(profile?.22f:.46f);
        // Limit this adjustment to the native mip of the 2048 profiles.
        if(full && profile && std::max(dim.w,dim.h)==2048)detail=.60f;
        grid.resize(dim.w*dim.h);
        const Byte* ptr=input.bytes.data()+dim.offset;
        for(int y=0;y<dim.h;y+=4)for(int x=0;x<dim.w;x+=4,ptr+=input.step) {
            Pixel q[16];decode(ptr,input.bc3,q);
            for(int j=0;j<16;j++){
                Pixel p=q[j];
                grid[(y+j/4)*dim.w+x+j%4]={input.bc3?p.a:p.r,p.g};
            }
        }
    }
    void adjust(Detail& d,int x,int y,float weight)const {
        if(grid.empty())return;
        int i=y*width+x;
        XY p=grid[i];float u=0,v=0;
        for(int j:{i-1,i+1,i-width,i+width}){
            int a=grid[j].u-p.u,b=grid[j].v-p.v;
            float gain=1.f-smooth((a*a+b*b-1024.f)/4608.f);
            u+=gain*a;v+=gain*b;
        }
        float k=weight*strength*(.25f/127.5f);
        d.x=detail*d.x+u*k;
        d.y=detail*d.y+v*k;
    }
};

// Limit sub-texel colour reversals around engravings. Gather from an
// immutable level so a block never depends on its predecessor's BC fit.
// The artistic residual is integrated separately from the original tone.
struct ToneFilter {
    enum Mode { Off, Local, Firm, Parent, Blend, Pyramid, Slope, Curve };
    struct Tap { float y,tone; };
    std::vector<Tap> taps;
    std::vector<float> coarse,distant;
    int width,filter;
    float integration=0,contrast=0,limit=0;
    // The encoder visits levels from fine to coarse, so the two reference
    // levels still contain the original BC endpoints and indices.
    static std::vector<float> luminance(const Texture& input,const Level& dim,int scale){
        const auto& ref=input.match(std::max(dim.w,dim.h)/scale);
        check(ref.w*scale==dim.w && ref.h*scale==dim.h &&
              ref.w%4==0 && ref.h%4==0,"Invalid reference level");
        std::vector<float> values(ref.w*ref.h);
        const Byte* src=input.bytes.data()+ref.offset;
        for(int y=0;y<ref.h;y+=4)for(int x=0;x<ref.w;x+=4,src+=input.step){
            Pixel p[16];decode(src,input.bc3,p);
            for(int j=0;j<16;++j)
                values[(y+j/4)*ref.w+x+j%4]=255.f*luma(p[j]);
        }
        return values;
    }
    ToneFilter(const Texture& input,const Level& dim,const Surface& surface,int active):
        width(dim.w),filter(active){
        if(!active)return;
        if(filter>=Parent)coarse=luminance(input,dim,2);
        if(filter==Slope||filter==Curve)distant=luminance(input,dim,4);
        bool full=dim.w==input.levels.front().w;
        integration=active==2?(full?.62f:.80f):(full?.42f:.68f);
        contrast=active==2?(full?.26f:.52f):(full?.18f:.34f);
        limit=active==2?3.5f:2.25f;
        taps.resize(dim.w*dim.h);
        const Byte* ptr=input.bytes.data()+dim.offset;
        for(int y=0;y<dim.h;y+=4)for(int x=0;x<dim.w;x+=4,ptr+=input.step){
            Pixel block[16];
            decode(ptr,input.bc3,block);
            for(int j=0;j<16;++j){
                int u=x+j%4,v=y+j/4;
                taps[v*width+u]={255.f*luma(block[j]),surface.sample(u,v,dim.w,dim.h).tone};
            }
        }
    }
    void adjust(Detail& d,int x,int y,float weight)const {
        if(taps.empty())return;
        int i=y*width+x;
        float tone=0,light=0;
        for(int j:{i-1,i+1,i-width,i+width}){
            float dy=taps[j].y-taps[i].y;
            float same=1.f-smooth((std::abs(dy)-12.f)/26.f);
            tone+=same*(taps[j].tone-taps[i].tone);
            light+=same*dy;
        }
        if(!coarse.empty()){
            // Map fine texel centres to the coarser lattice. Each is a
            // quarter texel off-centre. apply() excludes the outer BC block.
            int k=(y/2)*(width/2)+x/2;
            int u=(x&1)?1:-1,v=(y&1)?width/2:-width/2;
            float low=(9*coarse[k]+3*(coarse[k+u]+coarse[k+v])+coarse[k+u+v])*.0625f;
            float diff=low-taps[i].y;
            if(!distant.empty()){
                // Use the second coarser level to distinguish a reversal
                // from a sustained gradient. Do not flatten a monotone edge.
                int s=(y/4)*(width/4)+x/4;
                int a=(x&2)?1:-1,b=(y&2)?width/4:-width/4;
                float fu=std::abs(float(x&3)-1.5f)*.25f,fv=std::abs(float(y&3)-1.5f)*.25f;
                float far=(1-fv)*((1-fu)*distant[s]+fu*distant[s+a])
                          +fv*((1-fu)*distant[s+b]+fu*distant[s+b+a]);
                float reverse=smooth((diff*(low-far)-5.f)/150.f);
                float strength=filter==Slope?.28f:.56f;
                d.tone+=weight*(.125f*tone+reverse*std::clamp(strength*diff,-5.f,5.f));
            }else{
                float gate=1.f-smooth((std::abs(diff)-12.f)/26.f);
                float gain=filter==Parent?.26f:.48f;
                float corr=std::clamp(gain*diff,-4.f,4.f);
                d.tone+=weight*.125f*tone+(filter==Pyramid?1.f:weight)*gate*corr;
            }
            return;
        }
        float exposure=std::clamp(.25f*contrast*light,-limit,limit);
        d.tone+=weight*(.25f*integration*tone+exposure);
    }
};

static void apply(Texture& input,const Level& dim,const Surface& residual,bool normal,Counts& stats,Kind kind,bool filter,bool strong=false,int tone=0){
    Prefilter pf(input,dim,kind,filter&&normal,strong);
    ToneFilter tf(input,dim,residual,normal?0:tone);
    Byte* ptr=input.bytes.data()+dim.offset;
    size_t size=size_t(dim.w)*dim.h/16*input.step;
    std::vector<Byte> source(ptr,ptr+size);
    const Byte* first=ptr;
    float mixWeight=smooth((std::max(dim.w,dim.h)-128.f)/480.f);
    int before=stats.modified;
    for(int y=0;y<dim.h;y+=4)for(int x=0;x<dim.w;x+=4,ptr+=input.step){
        // Keep a full block of original pixels along the texture perimeter.
        if(x==0||y==0||x+4>=dim.w||y+4>=dim.h)continue;
        ++stats.total;
        Pixel p[16],q[16];decode(ptr,input.bc3,p);
        bool safe=true;
        for(int i=0;i<16;++i){
            if(normal&&(norm2(p[i],input.bc3)>255*255 ||
               (input.bc3 && (p[i].r<247||std::abs(p[i].g-p[i].b)>14)))){safe=false;break;}
            if(!normal&&!input.bc3&&!p[i].a){safe=false;break;}
            Detail d=residual.sample(x+i%4,y+i/4,dim.w,dim.h)*mixWeight;
            pf.adjust(d,x+i%4,y+i/4,mixWeight);
            tf.adjust(d,x+i%4,y+i/4,mixWeight);
            q[i]=update(p[i],d,normal,input.bc3);
        }
        if(!safe)continue;
        const Byte* prior=source.data()+(ptr-first);
        for(int attempt=0;attempt<3;++attempt){
            if(!encode(ptr,p,q,input.bc3,normal))break;
            if(edgeOK(p,prior,ptr,dim.w/4*input.step,input.step,normal)){
                ++stats.modified;
                break;
            }
            std::memcpy(ptr,prior,input.step);
            for(int i=0;i<16;++i){
                auto soft=[](int a,int b){return Byte((a+b+1)/2);};
                q[i]={soft(p[i].r,q[i].r),soft(p[i].g,q[i].g),soft(p[i].b,q[i].b),soft(p[i].a,q[i].a)};
            }
        }
    }
    stats.levels+=stats.modified!=before;
}
static U32 key(const std::string& k){
    check(k.size()==8 && k.find_first_not_of("0123456789abcdef")==std::string::npos,"Invalid key");
    return static_cast<U32>(std::stoul(k,nullptr,16));
}
static Surface panel(const fs::path& src,const std::string& color,const std::string& normal,
                     Texture& c,Texture& n,int& supported) {
    bool door=(color=="f1349b86"&&normal=="678e2727")||(color=="0567e7f1"&&normal=="aa5cbaed");
    check(door||(color=="b1ac1478"&&normal=="de07949b"),"Unknown panel");
    check(!c.bc3&&n.bc3&&c.levels.size()==13&&n.levels.size()==13,"Unexpected panel format");
    for(auto* tex:{&c,&n})
        check(tex->levels[0].w==(door?2048:512)&&tex->levels[0].h==4096,"Unexpected UV grid");
    const auto path=src/("w_"+color+".tex");
    constexpr size_t length=20+(4*1024*1024-1)/3;
    check(!fs::is_symlink(path)&&fs::is_regular_file(path)&&fs::file_size(path)==length,"Missing panel height");
    std::vector<Byte> height(length);
    std::ifstream input(path,std::ios::binary);
    check(bool(input.read(reinterpret_cast<char*>(height.data()),length)),"Height read failed");
    auto* raw=height.data();
    check(!std::memcmp(raw,"HD01",4)&&value(raw+4,4)==1024&&value(raw+8,4)==1024&&
          value(raw+12,4)==50&&value(raw+16,4)==11,"Unexpected height layout");
    auto grid=[&](int side,size_t offset){
        const auto& lv=c.match(side);
        edge::Grid g(lv.w,lv.h);
        c.read(g.samples,lv,false);n.read(g.samples,n.match(side),true);
        int span=side/lv.w;
        for(int i=0;i<lv.w*lv.h;i++){
            int total=0;
            for(int j=0;j<span;j++)total+=raw[offset+i*span+j];
            g.z[i]=float(total)/span;
        }
        return g;
    };
    return edge::carve(grid(512,20+1024*1024),grid(1024,20),supported);
}
// The 2048 panel samples lie a quarter of a cell either side of the
// 1024 centres. Integrate their bilinear XY deltas over each 2x2 footprint
// with [1,6,1]/8 per axis. Preserve tone, warmth and the outer guard.
static void integratePanelXY(Surface& field){
    const int w=field.w,h=field.h;
    const auto src=field.residual;
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x){
        const int i=y*w+x;
        auto row=[&](int j){
            Detail d=src[j]*6.f;
            d+=src[j-1];d+=src[j+1];
            return d;
        };
        Detail d=row(i)*6.f;
        d+=row(i-w);d+=row(i+w);
        field.residual[i].x=d.x/64.f;
        field.residual[i].y=d.y/64.f;
    }
}
int main(int argc,char** argv){
    try{
        std::string mode=argc>=7?argv[6]:"";
        bool panels=mode=="--panel-mips",strong=mode=="--strong-mips";
        std::string tone=argc==8?argv[7]:mode;
        int variant=ToneFilter::Local;
        if(tone.rfind("--firm-tone-",0)==0){variant=ToneFilter::Firm;tone.erase(2,5);}
        else if(tone=="--parent-tone-near")variant=ToneFilter::Parent;
        else if(tone=="--blend-tone-near")variant=ToneFilter::Blend;
        else if(tone=="--pyramid-tone-all")variant=ToneFilter::Pyramid;
        else if(tone=="--slope-tone-near")variant=ToneFilter::Slope;
        else if(tone=="--curve-tone-near")variant=ToneFilter::Curve;
        if(variant>=ToneFilter::Parent)tone=variant==ToneFilter::Pyramid?"--tone-all":"--tone-near";
        bool near=tone=="--tone-near"||tone=="--tone-all";
        bool far=tone=="--tone-mips"||tone=="--tone-all";
        check(argc==6||(argc==7&&(strong||panels||near||far))||
              (argc==8&&strong&&(near||far)),"Expected one optional mip policy");
        std::string color=argv[3],normal=argv[4]; bool contour=std::string(argv[5])=="contour";
        check(!panels||contour,"Panel filtering requires a verified contour");
        check(!(near||far)||!contour,"Panel tones use a separate filter");
        Kind kind=contour?Profile:kindOf(argv[5]);
        U32 seed=key(color);key(normal);check(color!=normal,"Identical keys");
        fs::path src=fs::canonical(argv[1]),out=fs::canonical(argv[2]);
        check(src!=out&&fs::is_directory(out)&&fs::is_empty(out),"Choose a fresh empty output directory");
        Texture c(src/(color+".tex")),n(src/(normal+".tex"));
        int a=std::max(c.levels[0].w,c.levels[0].h),b=std::max(n.levels[0].w,n.levels[0].h);
        int size=std::min({a,b,2048});
        check(size>=256,"No close-range level");
        auto cc=c.match(size),nn=n.match(size);
        check(cc.w==nn.w&&cc.h==nn.h&&std::min(cc.w,cc.h)>=32,"UV aspect mismatch or narrow strip");
        std::vector<Sample> samples(cc.w*cc.h);
        c.read(samples,cc,false);n.read(samples,nn,true);
        int supported=0;
        Surface field=contour?panel(src,color,normal,c,n,supported):sculpt(cc.w,cc.h,kind,seed,samples);
        Counts sc,sn;
        for(int level=std::max(a,b);level>=256;level/=2){
            if(contour && level==1024)integratePanelXY(field);
            if(level<std::max(field.w,field.h)){
                if(std::min(field.w,field.h)<16)break;
                field.reduce();
            }
            // Integrate small color features out as their footprint shrinks.
            // Scale a copy to keep the normal field and next reduction intact.
            // The close view and the common distant tail stay byte-identical.
            bool reduced=panels&&level<a;
            if(reduced){
                float gain=level==2048?.55f:level==1024?.35f:level==512?.20f:0.f;
                if(gain>0){
                    Surface tone=field;
                    for(auto& d:tone.residual)d=d*gain;
                    apply(c,c.match(level),tone,false,sc,kind,false);
                }
            }else if(level<=a)apply(c,c.match(level),field,false,sc,kind,false,false,(level==a?near:far)?variant:0);
            if(level<=b)apply(n,n.match(level),field,true,sn,kind,!contour||reduced,strong||reduced);
        }
        check(sc.modified>=8&&sn.modified>=8,"Too few recoverable blocks");
        c.store(out/(color+".tex"));n.store(out/(normal+".tex"));
        std::cout<<"{\"diffuse_blocks\":"<<sc.modified<<",\"normal_blocks\":"<<sn.modified
                 <<",\"diffuse_tested\":"<<sc.total<<",\"normal_tested\":"<<sn.total
                 <<",\"diffuse_levels\":"<<sc.levels<<",\"normal_levels\":"<<sn.levels<<",\"edge_samples\":"<<supported<<"}\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
