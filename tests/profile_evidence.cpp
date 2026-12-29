// CPU diagnostics only. Reuse the production HD01 parser, BC decoder and
// geometric tests, with no change to the worker or the production allowlist.
#define main archived_worker_main
#include <worker.cpp>
#undef main
#include <iomanip>
#include <sstream>
using namespace rp::edge;

struct L8 {
    std::vector<Byte> bytes;
    std::vector<Level> levels;
    explicit L8(const fs::path& path) {
        check(!fs::is_symlink(path)&&fs::is_regular_file(path),"missing L8");
        const auto size=fs::file_size(path);
        check(size>20&&size<26000000,"invalid L8 length");
        bytes.resize(size);
        std::ifstream f(path,std::ios::binary);
        check(bool(f.read(reinterpret_cast<char*>(bytes.data()),size)),"short L8 read");
        auto p=bytes.data();
        check(!std::memcmp(p,"HD01",4)&&value(p+12,4)==50,"expected HD01 L8");
        U32 w=value(p+4,4),h=value(p+8,4),m=value(p+16,4);
        check(w&&h&&!(w&(w-1))&&!(h&(h-1))&&w<=4096&&h<=4096&&m&&m<=13,"bad L8 grid");
        size_t pos=20;
        for(U32 i=0;i<m;i++){
            levels.push_back({int(w),int(h),pos});
            pos+=w*h;
            check(pos<=size&&((w>1||h>1)||i+1==m),"bad L8 chain");
            w=std::max(1u,w/2);h=std::max(1u,h/2);
        }
        check(pos==size,"trailing L8 data");
    }
    Level match(int side)const {
        for(auto lv:levels) if(std::max(lv.w,lv.h)==side)return lv;
        throw std::invalid_argument("missing L8 scale");
    }
};

struct Source {
    int transparent=0,outside=0,unexpected=0;
    bool same=true,clean=true;
};
static Grid load(const Texture& c,const Texture& n,const L8& z,int side,Source& diagnostics){
    Level a=c.match(side),b=n.match(side),h=z.match(side);
    const int w=std::min({a.w,b.w,h.w}),v=std::min({a.h,b.h,h.h});
    check(w>=16&&v>=16&&w%2==0&&v%2==0,"grid too small");
    // Match equal UV rectangles by averaging *only* over integer footprints.
    // If BC grids differ, report the finding without claiming worker eligibility.
    diagnostics.same=a.w==b.w&&a.h==b.h&&w==a.w&&v==a.h;
    Grid g(w,v);
    auto read=[&](const Texture& tex,Level lv,bool normal){
        check(lv.w%w==0&&lv.h%v==0&&lv.w%4==0&&lv.h%4==0,"bad BC footprint");
        int fx=lv.w/w,fy=lv.h/v;
        const Byte* p=tex.bytes.data()+lv.offset;
        for(int y=0;y<lv.h;y+=4)for(int x=0;x<lv.w;x+=4,p+=tex.step){
            Pixel q[16];decode(p,tex.bc3,q);
            for(int j=0;j<16;j++){
                auto s=q[j];
                auto& out=g.samples[(y+j/4)/fy*w+(x+j%4)/fx];
                if(normal){
                    out.nx+=((tex.bc3?s.a:s.r)/127.5f-1)/(fx*fy);
                    out.ny+=(s.g/127.5f-1)/(fx*fy);
                    diagnostics.outside+=norm2(s,tex.bc3)>255*255;
                    diagnostics.unexpected+=tex.bc3?(s.r<247||std::abs(s.g-s.b)>14):s.b<115;
                }else{
                    diagnostics.transparent+=s.a!=255;
                    out.light+=luma(s)/(fx*fy);
                }
            }
        }
    };
    read(c,a,false);read(n,b,true);
    diagnostics.clean=!diagnostics.transparent&&100LL*diagnostics.outside<=3LL*b.w*b.h&&
                      100LL*diagnostics.unexpected<=1LL*b.w*b.h;
    check(h.w%w==0&&h.h%v==0,"bad L8 footprint");
    int dx=h.w/w,dy=h.h/v;
    for(int y=0;y<v;y++)for(int x=0;x<w;x++){
        int sum=0;
        for(int j=0;j<dy;j++)for(int i=0;i<dx;i++)
            sum+=z.bytes[h.offset+(y*dy+j)*h.w+x*dx+i];
        g.z[y*w+x]=float(sum)/(dx*dy);
    }
    return g;
}

struct Correlation {
    Corr zx,zy,cx,cy;
    void add(Evidence e){
        zx.add(e.slope.x,e.height.x);zy.add(e.slope.y,e.height.y);
        cx.add(e.slope.x,e.tone.x);cy.add(e.slope.y,e.tone.y);
    }
    bool pass()const{return zx.get()>=.70&&zy.get()>=.70&&cx.get()>=.20&&cy.get()>=.20;}
    void print()const{
        std::cout<<"{\"n_height\":["<<zx.get()<<','<<zy.get()<<"],\"n_tone\":["
                 <<cx.get()<<','<<cy.get()<<"],\"aligned\":"<<pass()<<'}';
    }
};
static int tile(int x,int y,const Grid& g){return x*2/g.w+2*(y*4/g.h);}
struct LevelStats {
    Correlation global;
    std::array<Correlation,8> cells;
    explicit LevelStats(const Grid& g){
        for(int y=1;y<g.h-1;y++)for(int x=1;x<g.w-1;x++){
            Evidence e=g.at(y*g.w+x);
            global.add(e);
            cells[tile(x,y,g)].add(e);
        }
        check(global.pass()==g.aligned(),"Grid::aligned mismatch");
    }
};
struct Tally {
    int geometry=0,accepted=0,opposing=0;
    void add(bool a,bool reversed){
        geometry++;accepted+=a;opposing+=reversed;
    }
    void print()const{
        std::cout<<"\"geometry\":"<<geometry<<",\"tone_rejected\":"<<geometry-accepted
                 <<",\"tone_opposed\":"<<opposing<<",\"supported\":"<<accepted;
    }
};
struct Report {
    Tally total;
    std::array<Tally,8> cells;
    std::array<int,4> shifts{};
    int inverted_tone=0,inverted_normal=0;
};
static bool geometry(Evidence e){
    float n=length(e.slope);
    return n>=.1f&&n<=.92f&&length(e.height)>=4.f&&cosine(e.slope,e.height)>=.8f;
}
static bool opposed(Evidence e){
    return length(e.tone)>=3&&(dot(e.slope,e.tone)<0||dot(e.height,e.tone)<0);
}
static Vec offset(const Grid& grid,int x,int y,int dx,int dy){
    x=(x+dx+grid.w)%grid.w;y=(y+dy+grid.h)%grid.h;
    auto& p=grid.samples[y*grid.w+x];
    return {-p.nx,p.ny};
}
static Vec opposite(Vec p){return {-p.x,-p.y};}
static Report compare(const Grid& low,const Grid& high){
    check(low.w*2==high.w&&low.h*2==high.h,"different UV aspect at the two scales");
    Report r;
    for(int y=6;y<high.h-6;y++)for(int x=6;x<high.w-6;x++){
        Evidence a=low.at(y/2*low.w+x/2),b=high.at(y*high.w+x);
        if(cosine(a.height,b.height)<.75f)continue;
        if(geometry(a)&&geometry(b)){
            bool ok=a.aligned()&&b.aligned(),rev=opposed(a)||opposed(b);
            r.total.add(ok,rev);r.cells[tile(x,y,high)].add(ok,rev);
            auto i=a,j=b;i.tone=opposite(i.tone);j.tone=opposite(j.tone);
            r.inverted_tone+=i.aligned()&&j.aligned();
        }
        auto i=a,j=b;i.slope=opposite(i.slope);j.slope=opposite(j.slope);
        r.inverted_normal+=i.aligned()&&j.aligned();
        for(int k=0;k<4;k++){
            int dx=k&1?7:-7,dy=k&2?13:-13;
            i.slope=offset(low,x/2,y/2,dx,dy);
            j.slope=offset(high,x,y,2*dx,2*dy);
            r.shifts[k]+=i.aligned()&&j.aligned();
        }
    }
    return r;
}
static void source(const Grid& g,const Source& s,const Correlation& corr){
    std::cout<<"{\"w\":"<<g.w<<",\"h\":"<<g.h<<",\"same_uv_grid\":"<<s.same
             <<",\"clean\":"<<s.clean<<",\"diffuse_nonopaque\":"<<s.transparent
             <<",\"outside\":"<<s.outside<<",\"layout_outliers\":"<<s.unexpected<<",\"correlation\":";
    corr.print();std::cout<<'}';
}
static void report(const fs::path& dir,std::string color,std::string normal){
    Texture c(dir/(color+".tex")),n(dir/(normal+".tex"));L8 z(dir/("w_"+color+".tex"));
    Source s,t;
    Grid a=load(c,n,z,512,s),b=load(c,n,z,1024,t);
    LevelStats low(a),high(b);
    Report r=compare(a,b);
    int area=b.w*b.h;
    bool passes=low.global.pass()&&high.global.pass()&&r.total.accepted>=area/200&&r.total.accepted<=area/5;
    bool carved=false;
    int actual=0;
    try{
        (void)carve(a,b,actual);
        carved=true;
    }catch(const std::invalid_argument& e){
        check(std::string(e.what())=="No aligned edge support","unexpected carve error");
    }
    check(carved==passes&&(!carved||actual==r.total.accepted),"carve and diagnostic differ");
    auto shape=[](Level l){std::cout<<'['<<l.w<<','<<l.h<<']';};
    std::cout<<"{\"diffuse\":\""<<color<<"\",\"normal\":\""<<normal<<"\",\"normal_layout\":\""
             <<(n.bc3?"BC3_AG":"BC1_RG")<<"\",\"native_color\":";
    shape(c.levels.front());std::cout<<",\"native_normal\":";shape(n.levels.front());
    std::cout<<",\"native_L8\":";shape(z.levels.front());
    std::cout<<",\"coarse\":";source(a,s,low.global);std::cout<<",\"fine\":";source(b,t,high.global);
    std::cout<<",\"two_scale\":{";r.total.print();
    std::cout<<",\"field_pixels\":"<<area<<",\"support_pct\":"<<100.*r.total.accepted/area
             <<",\"shifted_normals\":["<<r.shifts[0]<<','<<r.shifts[1]<<','<<r.shifts[2]<<','<<r.shifts[3]<<']'
             <<",\"inverted_tone\":"<<r.inverted_tone<<",\"inverted_normal\":"<<r.inverted_normal
             <<",\"carve_pass\":"<<carved<<",\"input_guards\":"<<(s.clean&&s.same&&t.clean&&t.same)
             <<"},\"uv_tiles_2x4\":[";
    for(int k=0;k<8;k++){
        if(k)std::cout<<',';
        std::cout<<"{\"column\":"<<k%2<<",\"row\":"<<k/2<<',';
        r.cells[k].print();std::cout<<",\"coarse\":";low.cells[k].print();
        std::cout<<",\"fine\":";high.cells[k].print();std::cout<<'}';
    }
    std::cout<<"]}\n";
}
static Grid synthetic(int step){
    Grid g(160/step,128/step);
    auto ramp=[](float x){return std::clamp(x/8.f+.5f,0.f,1.f);};
    for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++){
        float a=(x+.5f)*step-48,b=(y+.5f)*step-80;
        int i=y*g.w+x;
        g.z[i]=32+64*ramp(a)+64*ramp(b);
        g.samples[i]={(60+52*ramp(a)+52*ramp(b))/255.f,std::abs(a)<4?-.36f:0,std::abs(b)<4?.39f:0};
    }
    return g;
}
static void selftest(){
    Grid a=synthetic(2),b=synthetic(1);
    auto r=compare(a,b);
    int actual=0;
    (void)carve(a,b,actual);
    check(actual==r.total.accepted&&actual>0&&r.inverted_normal==0&&r.inverted_tone==0,"bad positive control");
    check(*std::max_element(r.shifts.begin(),r.shifts.end())<actual/5,"shifted evidence not rejected");
    for(auto g:{&a,&b})for(auto& sample:g->samples)sample.light=1-sample.light;
    auto inv=compare(a,b);
    check(!a.aligned()&&!b.aligned()&&inv.total.accepted==0&&inv.total.geometry==r.total.geometry&&
          inv.inverted_tone==actual&&inv.total.opposing>0,"tone inversion failed");
    std::cout<<"{\"synthetic\":true,\"real_support\":"<<actual<<",\"reversed_tone_support\":0}\n";
}
int main(int argc,char** argv){
    try{
        check(argc==2,"expected an HD01 root directory or --self-test");
        std::cout<<std::boolalpha<<std::setprecision(7);
        if(std::string(argv[1])=="--self-test")selftest();
        else{
            report(argv[1],"99ec77c0","d584afbc");
            report(argv[1],"0c66edee","2adde00a");
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
