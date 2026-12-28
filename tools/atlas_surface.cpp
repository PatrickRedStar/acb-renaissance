// Separate lab entry point. Keep the six signed inputs of the released
// material worker unchanged while sharing its HD01 reader, BC fit and QC.
#define main standard_single_pair
#include "reliefpack/worker.cpp"
#undef main

namespace atlas {
struct Layout {
    const char *colour,*normal,*kind;
    int w,h,nw,nh;
};
constexpr Layout layouts[]={
    {"cd433d35","8f3acbf7","stone",4096,2048,2048,1024},
    {"839bd90c","2bb98f8c","profile",1024,4096,1024,4096},
    {"f0359df5","64cf99cc","tile",512,256,512,256},
    {"e8a3f3e4","efd0a900","metal",512,128,512,128}
};
enum { Cliff,Objects,Terracotta,Zinc };

struct Gate {
    int w,h;
    std::vector<Byte> closed;
    Gate(int x,int y):w(x/4),h(y/4),closed(w*h) {
        check(x%4==0&&y%4==0&&w>=4&&h>=4,"Invalid atlas dimensions");
    }
    void mark(int x,int y) {closed[(y/4)*w+x/4]=1;}
    // Include a ring of unchanged BC blocks around each detected cut.
    void ring() {
        auto src=closed;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int i=y*w+x;
            if(x==0||x==w-1||y==0||y==h-1){closed[i]=1;continue;}
            for(int j:{-w,0,w})for(int k=-1;k<=1;k++)closed[i]|=src[i+j+k];
        }
    }
    bool keep(int x,int y,int width,int height)const {
        // Test the entire source footprint, including 2:1 colour/normal grids.
        for(int j=y*h/height;j<((y+4)*h+height-1)/height;j++)
            for(int i=x*w/width;i<((x+4)*w+width-1)/width;i++)
                if(closed[j*w+i])return true;
        return false;
    }
};

static void read(const Texture& t,int size,bool normal,Gate& g,std::vector<Sample>& src){
    auto d=t.match(size);
    check(d.w==4*g.w&&d.h==4*g.h,"Mismatched reference grid");
    const Byte *b=t.bytes.data()+d.offset;
    for(int y=0;y<d.h;y+=4)for(int x=0;x<d.w;x+=4,b+=t.step){
        Pixel p[16];decode(b,t.bc3,p);
        for(int k=0;k<16;k++){
            const auto v=p[k];
            auto& s=src[(y+k/4)*d.w+x+k%4];
            if(normal){
                s.nx=(t.bc3?v.a:v.r)/127.5f-1;
                s.ny=v.g/127.5f-1;
                if(norm2(v,t.bc3)>65025 || (t.bc3 ? v.r<247||std::abs(v.g-v.b)>14 : v.b<115||v.a!=255))
                    g.mark(x,y);
            }else{
                check(v.a==255,"Unexpected colour transparency");
                s.light=luma(v);
                if(s.light<.045f)g.mark(x,y);
            }
        }
    }
}
static void borders(int id,Gate& g,const std::vector<Sample>& src) {
    int w=g.w*4,h=g.h*4;
    auto jump=[id](const Sample& p,const Sample& q,bool wood) {
        const float tone=wood?.73f:id==Objects?.52f:.33f;
        const float slope=wood?1.35f:id==Objects?1.00f:.76f;
        return std::abs(p.light-q.light)>tone || std::abs(p.nx-q.nx)>slope || std::abs(p.ny-q.ny)>slope;
    };
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int i=y*w+x;
        // The two broad plank bands have measured straight boundaries.
        // Sharp, isolated grain inside them is not a UV cut.
        int line=y*512/h;
        bool wood=id==Objects&&(line<160||(line>=232&&line<=324));
        if(x&&jump(src[i],src[i-1],wood)){g.mark(x,y);g.mark(x-1,y);}
        if(y&&jump(src[i],src[i-w],wood)){g.mark(x,y);g.mark(x,y-1);}
        // Manually identified bands are normalized against the 512 mip.
        // Leave the inlays, barrel, rope and woven cell boundaries intact.
        if(id==Objects){
            int u=x*512/h,v=y*512/h;
            for(int line:{169,176,219,228,255,288,326,345,372,403,464,495})
                if(std::abs(v-line)<=2)g.mark(x,y);
            if((v>=169&&v<=228&&u>96)||(v>=403&&v<=495&&
               (std::abs(u-46)<=2||std::abs(u-77)<=2)))g.mark(x,y);
        }
        if(id==Terracotta && (y>=h-12||std::abs(x-w/2)<3||std::abs(y-h/2)<3))g.mark(x,y);
        if(id==Zinc && y>=h-14)g.mark(x,y);
    }
    // The broadest sample is 10 texels away on the cliff and 8+1
    // texels on timber. The strips use a radius of 3+1.
    for(int j=0;j<(id<=Objects?3:1);j++)g.ring();
}
static Surface reconstruct(int id,int w,int h,U32 seed,const std::vector<Sample>& src,const Gate& g){
    Surface f=sculpt(w,h,id==Cliff?Stone:Profile,seed,src);
    if(id==Objects){
        Surface wood=sculpt(w,h,Wood,seed,src);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int i=y*w+x,v=y*512/h;
            if(v>160&&(v<230||v>326))continue;
            f.residual[i]=f.residual[i]*.26f;
            f.residual[i]+=wood.residual[i]*.74f;
        }
    }
    // Normal curvature guides mineral flakes, worn ridges and recessed
    // dirt. Never infer relief from baked illumination alone. Receding
    // roof materials get broad folds, not a gravel microtexture.
    int r=id==Cliff?10:id==Objects?6:3;
    for(int y=r;y<h-r;y++)for(int x=r;x<w-r;x++){
        int i=y*w+x;
        auto& d=f.residual[i];
        if(g.closed[(y/4)*g.w+x/4]){d={};continue;}
        float dx=src[i+r].nx-src[i-r].nx,dy=src[i+r*w].ny-src[i-r*w].ny;
        float curve=std::clamp(.65f*(dx-dy),-1.f,1.f);
        float crest=std::max(0.f,curve),pit=std::max(0.f,-curve);
        if(id==Cliff){
            float bed=field(x/103.f,y/47.f+.12f*curve,seed+21);
            float seam=field(x/64.f+.17f*bed,y/14.f+.48f*bed,seed+35);
            d.x*=.67f;d.y*=.67f;
            d.tone+=2.6f*seam+3.1f*crest-4.3f*pit;
            d.warm+=1.4f*bed-.9f*pit;
        }else if(id==Objects){
            d.tone+=3.8f*crest-4.6f*pit;
        }else{
            float grain=field(x/23.f,y/36.f,seed+17);
            float wear=(id==Terracotta?1.1f:1.55f);
            float streak=field(x/11.f,y/67.f,seed+21);
            d=d*.4f;
            d.tone+=wear*(7.5f*crest-8.5f*pit+4.5f*grain+3.8f*streak);
            d.warm+=wear*(2.25f*grain-1.1f*pit+1.6f*streak);
            // Preserve a folded cross-section where the input is shallow.
            float scale=wear*.065f*unit(1.f-std::abs(src[i].nx));
            d.x+=scale*(src[i].nx-.5f*(src[i-r].nx+src[i+r].nx));
            d.y+=scale*(src[i].ny-.5f*(src[i-r*w].ny+src[i+r*w].ny));
        }
    }
    return f;
}
// Sample the next, unmodified mip at the same texel centres. Dampen
// the component of a folded sheet which cannot persist as LOD changes.
static void roofNormals(Surface& f,const Texture& n,const std::vector<Sample>& src,const Gate& g){
    int w=f.w,h=f.h;
    Gate low(w/2,h/2);
    std::vector<Sample> parent(w*h/4);
    read(n,w/2,true,low,parent);
    for(int y=4;y<h-4;y++)for(int x=4;x<w-4;x++){
        int i=y*w+x;
        if(g.closed[(y/4)*g.w+x/4])continue;
        float dx=0,dy=0;
        bool valid=true;
        for(int a:{0,1})for(int b:{0,1}){
            int u=x/2+(x%2?1:-1)*a,v=y/2+(y%2?1:-1)*b;
            const auto& p=parent[v*(w/2)+u];
            float k=(a?.25f:.75f)*(b?.25f:.75f);
            valid&=p.nx*p.nx+p.ny*p.ny<=1.f;
            dx+=k*(p.nx-src[i].nx);dy+=k*(p.ny-src[i].ny);
        }
        if(!valid)continue;
        float a=.80f/(1.f+14.f*(dx*dx+dy*dy));
        auto& d=f.residual[i];
        d.x=.5f*d.x+a*dx;d.y=.5f*d.y+a*dy;
    }
}
struct Stats {int modified=0,locked=0,total=0,levels=0;};
static void layer(Texture& t,const Level& dim,const Surface& f,const Gate& g,Kind kind,
                  bool normal,Stats& stats) {
    const int w=dim.w,h=dim.h;
    Byte* first=t.bytes.data()+dim.offset;
    std::vector<Byte> prior(first,first+size_t(w)*h/16*t.step);
    Counts proposals;
    apply(t,dim,f,normal,proposals,kind,true,true,normal?0:ToneFilter::Pyramid);
    int before=stats.modified;
    for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4){
        int offset=(y/4*(w/4)+x/4)*t.step;
        const Byte* orig=prior.data()+offset;
        Byte* block=first+offset;
        bool locked=x==0||y==0||x+4>=w||y+4>=h||g.keep(x,y,w,h);
        Pixel p[16];decode(orig,t.bc3,p);
        for(auto v:p){
            if(normal)locked|=norm2(v,t.bc3)>65025||(!t.bc3&&(v.b<115||v.a!=255));
            else locked|=v.a!=255||luma(v)<.045f;
        }
        stats.total++;
        stats.locked+=locked;
        if(locked)std::memcpy(block,orig,t.step);
    }
    // Restoring one neighbour may invalidate a previously accepted BC
    // fit. Roll back only changed blocks, until no edge needs restoring.
    bool retry;
    do{
        retry=false;
        stats.modified=before;
        for(int y=4;y+4<h;y+=4)for(int x=4;x+4<w;x+=4){
            int off=(y/4*(w/4)+x/4)*t.step;
            const Byte* orig=prior.data()+off;
            Byte* block=first+off;
            if(!std::memcmp(block,orig,t.step))continue;
            Pixel p[16];decode(orig,t.bc3,p);
            if(edgeOK(p,orig,block,w/4*t.step,t.step,normal))stats.modified++;
            else {std::memcpy(block,orig,t.step);retry=true;}
        }
    }while(retry);
    stats.levels+=stats.modified!=before;
}
static void process(int argc,char** argv){
    check(argc==6,"Expected source, destination, colour, normal, kind");
    int id=0;
    for(;id<4;id++)if(std::string(argv[3])==layouts[id].colour)break;
    check(id<4,"Unknown atlas");
    const auto& a=layouts[id];
    check(std::string(argv[4])==a.normal&&std::string(argv[5])==a.kind,"Wrong atlas profile");
    fs::path src=fs::canonical(argv[1]),out=fs::canonical(argv[2]);
    check(src!=out&&fs::is_directory(out)&&fs::is_empty(out),"Choose a fresh output");
    std::string ck=std::string(a.colour)+".tex",nk=std::string(a.normal)+".tex";
    Texture c(src/ck),n(src/nk);
    check(!c.bc3&&n.bc3==(id==Objects)&&c.levels[0].w==a.w&&c.levels[0].h==a.h&&
          n.levels[0].w==a.nw&&n.levels[0].h==a.nh,"Unexpected atlas layout");
    int size=id<=Objects?2048:512;
    int w=c.match(size).w,h=c.match(size).h;
    Gate g(w,h);
    std::vector<Sample> samples(w*h);
    read(c,size,false,g,samples);read(n,size,true,g,samples);
    borders(id,g,samples);
    auto field=reconstruct(id,w,h,key(a.colour),samples,g);
    if(id>=Terracotta)roofNormals(field,n,samples,g);
    Stats sc,sn;
    for(int l=std::max(a.w,a.h);l>=256;l/=2){
        if(id>=Terracotta&&l<size)break;
        if(l<size){
            field.reduce();
            // The rock colour already has twice the resolution of its
            // normal. Progressively integrate the added strata in the tail.
            if(id==Cliff)for(auto& d:field.residual)d=d*.55f;
        }
        layer(c,c.match(l),field,g,kindOf(a.kind),false,sc);
        if(l<=std::max(a.nw,a.nh))layer(n,n.match(l),field,g,kindOf(a.kind),true,sn);
    }
    check(sc.modified>=8&&sn.modified>=8,"Too few recoverable blocks");
    c.store(out/ck);n.store(out/nk);
    std::cout<<"{\"diffuse_blocks\":"<<sc.modified<<",\"normal_blocks\":"<<sn.modified
             <<",\"diffuse_tested\":"<<sc.total<<",\"normal_tested\":"<<sn.total
             <<",\"diffuse_locked\":"<<sc.locked<<",\"normal_locked\":"<<sn.locked
             <<",\"diffuse_levels\":"<<sc.levels<<",\"normal_levels\":"<<sn.levels<<"}\n";
}
} // namespace atlas
#ifndef ATLAS_TEST
int main(int argc,char** argv){
    try { atlas::process(argc,argv);return 0; }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
#endif
