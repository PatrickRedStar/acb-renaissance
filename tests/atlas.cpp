// Fit synthetic islands under sanitizers. No game inputs or rendered images.
#define ATLAS_TEST
#include "../tools/atlas_surface.cpp"
#include <cassert>
using namespace atlas;
static void footprint(){
    Gate g(128,64);
    g.mark(68,32);
    for(int k:{1,2,4,8,16}){
        int w=256/k,h=128/k;
        for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4){
            bool covered=false;
            for(int j=32;j<36;j++)for(int i=68;i<72;i++)
                covered|=(i*2/k/4==x/4 && j*2/k/4==y/4);
            assert(g.keep(x,y,w,h)==covered);
        }
    }
}
static void isolation(int id){
    int w=512,h=256;
    std::vector<Sample> a(w*h,{.42f,0,0}),b=a;
    Gate ga(w,h),gb(w,h);
    for(int y=0;y<h;y++){
        ga.mark(256,y);gb.mark(256,y);
        for(int x=256;x<w;x++){
            a[y*w+x]={.53f,.12f,-.2f};
            b[y*w+x]={.29f,-.15f,.25f};
        }
    }
    borders(id,ga,a);
    borders(id,gb,b);
    auto p=reconstruct(id,w,h,149,a,ga),q=reconstruct(id,w,h,149,b,gb);
    assert(ga.closed==gb.closed);
    int seen=0;
    for(int y=0;y<h;y++)for(int x=0;x<w/2;x++){
        if(ga.keep(x/4*4,y/4*4,w,h))continue;
        int i=y*w+x;
        auto& m=p.residual[i];auto& n=q.residual[i];
        assert(m.tone==n.tone && m.warm==n.warm && m.x==n.x && m.y==n.y);
        assert(x<256-(id<=Objects?12:4));
        seen++;
    }
    assert(seen>5000);
}
int main(){
    footprint();
    for(int id=0;id<4;id++)isolation(id);
    Gate g(512,256);
    std::vector<Sample> src(512*256,{.35f,0,0});
    src[42*512+85].nx=.91f;
    borders(Cliff,g,src);
    assert(g.keep(84,40,512,256) && g.keep(96,52,512,256));
    assert(!g.keep(104,60,512,256));
    char app[]="test",bad[]="00000000";
    char* argv[]={app,bad,bad,bad,bad,bad};
    bool blocked=false;
    try{process(6,argv);}catch(std::runtime_error&){blocked=true;}
    assert(blocked);
    puts("PASS atlas footprints, cut isolation and unknown layout rejection");
}
