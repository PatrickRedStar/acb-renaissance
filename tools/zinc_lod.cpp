// Blend direction in the same RG space used by the two normal reads.
// No colour synthesis or resizing here. Keep the four-fold atlas rebuild.
#define main standard_single_pair
#include "reliefpack/worker.cpp"
#undef main
namespace zinc {
constexpr int W=512,H=128;
struct Shift {float dx,dy;};

// A tent projects the original sheet onto the pixel footprint. Ignore the
// trim at the bottom, upper crossbar, outer BC border and untrusted normals.
static bool inside(int x,int y,int size){
    return x>=0 && y>=12 && x+size<=W && y+size<=112;
}
static float weight(float x){
    return std::max(0.f,1.f-std::abs(x)/1.5f);
}
static bool average(const std::vector<Sample>& src,int x,int y,int s,Shift& result) {
    if(!inside((x-1)*s,(y-1)*s,3*s))return false;
    float a=0,b=0,w=0;
    for(int j=-s;j<2*s;j++)for(int i=-s;i<2*s;i++) {
        const auto& p=src[(y*s+j)*W+x*s+i];
        // Near a steep fold a BC1 endpoint can overshoot the unit
        // circle. Average the direction after the same z reconstruction
        // and normalization as the flat two-sample test with equal taps.
        float sq=p.nx*p.nx+p.ny*p.ny;
        if(sq>1.15f)return false;
        float inverse=1.f/std::sqrt(sq+std::abs(1.f-sq));
        float k=weight((i+.5f)/s-.5f)*weight((j+.5f)/s-.5f);
        a+=k*p.nx*inverse;b+=k*p.ny*inverse;w+=k;
    }
    result={a/w,b/w};
    return true;
}
static Shift limit(float a,float b) {
    float k=std::min(1.f,(17.f/127.5f)/std::max(.00001f,std::sqrt(a*a+b*b)));
    return {a*k,b*k};
}
static bool desired(const std::vector<Sample>& src,int x,int y,int s,const Pixel* p,Pixel* q) {
    Shift delta[16];float ax=0,ay=0;
    for(int k=0;k<16;k++){
        Shift target;
        if(p[k].a!=255||p[k].b<115||norm2(p[k],false)>65025||
           !average(src,x+k%4,y+k/4,s,target))return false;
        float a=p[k].r/127.5f-1,b=p[k].g/127.5f-1;
        delta[k]=limit((target.dx-a)*.84f,(target.dy-b)*.84f);
        ax+=delta[k].dx;ay+=delta[k].dy;
    }
    for(int k=0;k<16;k++){
        // Preserve the low-frequency inclination. At 64x16 each BC block
        // is exactly one fold wide. Avoid moving the entire plane.
        float keep=s==8?1.f:.35f;
        Shift d=limit(delta[k].dx-keep*ax/16,delta[k].dy-keep*ay/16);
        q[k]=update(p[k],{d.dx,d.dy,0,0},true,false);
    }
    return true;
}

static void filter(Texture& t,const std::vector<Sample>& src,int index){
    const auto& d=t.levels.at(index);
    int w=d.w,h=d.h,stride=w*2;
    auto* out=t.bytes.data()+d.offset;
    std::vector<Byte> prior(out,out+stride*h/4);
    int attempts=0,changed=0,seams=0;
    for(int y=4;y+4<h;y+=4)for(int x=4;x+4<w;x+=4){
        int i=y/4*stride+x*2;
        Pixel p[16],q[16];decode(prior.data()+i,false,p);
        if(!desired(src,x,y,1<<index,p,q))continue;
        attempts++;
        if(encode(out+i,p,q,false,true))changed++;
    }
    bool retry;
    do{
        retry=false;
        for(int y=4;y+4<h;y+=4)for(int x=4;x+4<w;x+=4){
            int i=y/4*stride+x*2;
            if(!std::memcmp(prior.data()+i,out+i,8))continue;
            Pixel p[16];decode(prior.data()+i,false,p);
            if(!edgeOK(p,prior.data()+i,out+i,stride,8,true)){
                std::memcpy(out+i,prior.data()+i,8);seams++;retry=true;
            }
        }
    }while(retry);
    std::cout<<(index==1?"":",")<<"{\"mip\":"<<index<<",\"eligible\":"<<attempts
             <<",\"seams\":"<<seams<<",\"changed\":"<<changed-seams<<"}";
}
static void run(int argc,char** argv){
    check(argc==3,"Expected a reviewed atlas and a fresh destination");
    auto src=fs::canonical(argv[1]),dest=fs::canonical(argv[2]);
    check(fs::is_directory(dest)&&fs::is_empty(dest)&&dest!=src,"Choose a fresh output");
    const char* c="e8a3f3e4.tex";const char* n="efd0a900.tex";
    Texture color(src/c),t(src/n);
    for(const Texture* p:{&color,&t}){
        check(!p->bc3&&p->levels.size()==10&&p->levels[0].w==W&&p->levels[0].h==H,"Wrong strip");
    }
    std::vector<Sample> samples(W*H);
    t.read(samples,t.levels[0],true);
    std::cout<<"[";
    for(int i=1;i<=3;i++)filter(t,samples,i);
    std::cout<<"]\n";
    t.store(dest/n);color.store(dest/c);
}
}
#ifndef ZINC_TEST
int main(int argc,char** argv){
    try {zinc::run(argc,argv);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
#endif
