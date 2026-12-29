// Build a common UV-space field from the recorded surface, then integrate its
// residuals over the individual texel footprints. Never resize either source.
#pragma once
#include "bc.hpp"
#include <vector>
#include <string>
#include <stdexcept>

namespace rp {
enum Kind { Tile,Masonry,Stone,Marble,Wood,Plaster,Ground,Metal,Ceramic,Profile };
struct Recipe {
    const char* name;
    float relief, tint, wear, valley, scale;
};
constexpr Recipe presets[]={
    {"tile",.51f,6.1f,5.6f,8.0f,1.0f},
    {"masonry",.64f,7.1f,6.3f,9.1f,1.3f},
    {"stone",.56f,6.4f,5.3f,7.9f,1.2f},
    {"marble",.25f,3.8f,3.0f,4.0f,1.4f},
    {"wood",.38f,6.8f,4.6f,6.9f,1.0f},
    {"plaster",.42f,5.2f,4.3f,6.4f,1.0f},
    {"ground",.70f,7.2f,5.5f,8.3f,1.4f},
    {"metal",.18f,3.0f,4.3f,3.8f,.9f},
    {"ceramic",.23f,3.1f,3.4f,3.6f,1.3f},
    {"profile",.77f,3.6f,6.1f,8.6f,1.f}
};
inline Kind kindOf(const std::string& name){
    for(int i=0;i<10;++i)if(name==presets[i].name)return Kind(i);
    throw std::invalid_argument("No selected recipe");
}
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float smooth(float x){x=unit(x);return x*x*(3-2*x);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float lattice(int x,int y,U32 seed){
    U32 s=U32(x)*0xd1b54a35u+U32(y)*0x9e3779b9u+seed;
    s^=s>>16;s*=0x2c1b3c6du;s^=s>>12;s*=0x297a2d39u;s^=s>>15;
    return float(s>>8)*(2.f/16777215.f)-1.f;
}
inline float field(float x,float y,U32 seed){
    int i=int(std::floor(x)),j=int(std::floor(y));
    float a=smooth(x-i),b=smooth(y-j);
    return mix(mix(lattice(i,j,seed),lattice(i+1,j,seed),a),
               mix(lattice(i,j+1,seed),lattice(i+1,j+1,seed),a),b);
}
struct Sample { float light,nx,ny; };
struct Detail {
    float x=0,y=0,tone=0,warm=0;
    Detail& operator+=(const Detail& a){x+=a.x;y+=a.y;tone+=a.tone;warm+=a.warm;return *this;}
    Detail operator*(float f)const{return {x*f,y*f,tone*f,warm*f};}
};
struct Surface {
    int w,h;
    std::vector<Detail> residual;
    Detail sample(int x,int y,int width,int height)const{
        if(width==w && height==h)return residual[y*w+x];
        float fx=std::clamp((x+.5f)*w/width-.5f,0.f,float(w-1));
        float fy=std::clamp((y+.5f)*h/height-.5f,0.f,float(h-1));
        int a=std::min(int(fx),w-2),b=std::min(int(fy),h-2),i=b*w+a;
        fx-=a;fy-=b;
        Detail out=residual[i]*((1-fx)*(1-fy));
        out+=residual[i+1]*(fx*(1-fy));out+=residual[i+w]*((1-fx)*fy);
        out+=residual[i+w+1]*(fx*fy);
        return out;
    }
    void reduce(){
        if((w&1)||(h&1)||w<4||h<4)throw std::invalid_argument("Odd field");
        for(int y=0;y<h/2;++y)for(int x=0;x<w/2;++x){
            int i=2*y*w+2*x;
            Detail v=residual[i];v+=residual[i+1];v+=residual[i+w];v+=residual[i+w+1];
            residual[y*(w/2)+x]=v*.25f;
        }
        w/=2;h/=2;residual.resize(w*h);
    }
};
inline float luma(Pixel p){return (.2126f*p.r+.7152f*p.g+.0722f*p.b)/255;}
inline Surface sculpt(int w,int h,Kind kind,U32 seed,const std::vector<Sample>& src){
    const auto& m=presets[kind];
    Surface result{w,h,std::vector<Detail>(w*h)};
    std::vector<float> z(w*h);
    const int edge=std::min(12,std::min(w,h)/8);
    if(edge<4||src.size()!=size_t(w*h))throw std::invalid_argument("Bad field dimensions");
    auto at=[&](int x,int y)->const Sample&{return src[y*w+x];};
    const int radius=std::min(edge,std::max(3,std::max(w,h)/256));
    float freq=1.f/m.scale;
    for(int y=edge;y<h-edge;++y)for(int x=edge;x<w-edge;++x){
        const auto p=at(x,y);
        if(p.nx*p.nx+p.ny*p.ny>.95f || p.light<=.003f)continue;
        float falloff=smooth((std::min({x,y,w-1-x,h-1-y})-edge)/float(edge));
        float a=0,local=0,dx=0,dy=0,movement=0;
        for(int r:{2,radius}){
            const auto &l=at(x-r,y),&t=at(x,y-r),&b=at(x,y+r),&q=at(x+r,y);
            a+=q.nx-l.nx-(b.ny-t.ny);
            local+=l.light+t.light+q.light+b.light;
            dx+=std::abs(q.light-l.light)+.22f*(std::abs(q.nx-l.nx));
            dy+=std::abs(b.light-t.light)+.22f*(std::abs(b.ny-t.ny));
            if(r==2)movement=std::max(std::abs(q.light-l.light),std::abs(b.light-t.light));
        }
        // Avoid paintings, UV cut-outs and abrupt boundaries between atlas cells.
        float trust=(1.f-smooth((movement-.25f)*4.f))*falloff;
        float nearTone=std::clamp((p.light-local*.125f)*5.f,-1.f,1.f);
        float crest=smooth(a*.73f),pit=smooth(-a*.73f);
        float worn=crest*(.65f+.35f*nearTone),cavity=pit*(.72f-.28f*nearTone);
        float u=x*freq,v=y*freq;
        float bed=field(u/59.f,v/59.f,seed);
        float grain=field(u/12.f+.31f*bed,v/12.f,seed+7);
        float fines=field(u/4.2f+.21f*grain,v/4.2f-.37f*grain,seed+13);
        float pits=smooth((-fines-.43f)*2.5f);
        float shape=0,col=0,warm=0;
        switch(kind){
        case Tile: {
            // Fired clay: patches of uneven slip, kiln mottling and tiny chips
            // concentrated along the rolled lip. Respect existing grout.
            float chip=pits*(.2f+1.55f*worn);
            float slip=field(u/21.f+grain*.19f,v/7.f,seed+57);
            shape=.48f*grain+.39f*fines-.76f*chip+.17f*slip;
            col=.38f*slip+.51f*bed+.42f*grain-.50f*chip;
            warm=1.6f*bed+1.2f*slip+1.35f*worn;
            break;
        }
        case Masonry: case Stone: case Ground: {
            float vein=field((u+.42f*v)/29.f+grain*.6f,v/8.f+bed,seed+39);
            float flake=smooth((grain+fines*.34f-.42f)*2.9f)*(1.f-.7f*cavity);
            float amount=kind==Ground?1.12f:kind==Masonry?.88f:.63f;
            shape=.24f*grain+.43f*fines+amount*(.54f*flake-.69f*pits)+.29f*vein;
            col=.41f*bed+.33f*vein+.30f*fines+.38f*flake-.55f*pits;
            warm=(kind==Masonry?2.1f:1.35f)*bed+.72f*vein;
            break;
        }
        case Wood: case Metal: {
            // Two smoothly weighted directions avoid 90-degree grid flips.
            float axis=unit(.5f+(dx-dy)/(.16f+dx+dy));
            float rate=kind==Metal?.55f:1.f;
            float f1=field((u+2*bed)/4.3f,v/54.f,seed+14);
            float f2=field(u/54.f,(v+2*bed)/4.3f,seed+19);
            float g=mix(f2,f1,axis);
            float split=smooth((-g-.42f)*2.2f);
            shape=.41f*g-.64f*split+.13f*fines;
            col=.63f*g-.48f*split+.33f*bed*rate;
            warm=kind==Metal?-.45f*g:1.39f*g+.57f*bed;
            break;
        }
        case Plaster:
            shape=.24f*grain+.37f*fines-.74f*pits*(.44f+worn);
            col=.52f*bed+.30f*grain+.22f*fines-.63f*pits;
            warm=1.06f*bed-.52f*grain;break;
        case Marble: case Ceramic:
            // Soft stone clouds and polish. Do not cut veins into the mesh.
            shape=.21f*grain+.16f*fines-.49f*worn*pits;
            col=.65f*bed+.28f*grain-.2f*pits;
            warm=(kind==Marble?-.72f:1.12f)*bed;break;
        case Profile:
            // Mixed trims: no simulated grain or assumed substance. The
            // existing ridges determine the bevel, colour and recesses.
            shape=.62f*(worn-cavity)+.26f*nearTone*(worn+cavity);
            col=.54f*nearTone*(worn+cavity);warm=0;break;
        }
        int i=y*w+x;
        float fade=trust*unit((1.f-p.nx*p.nx-p.ny*p.ny)*1.45f);
        z[i]=fade*m.relief*(shape*(1.f-.62f*cavity)+.20f*(worn-cavity));
        auto& d=result.residual[i];
        d.tone=trust*std::clamp(col*m.tint+worn*m.wear-cavity*m.valley,-15.f,14.f);
        d.warm=warm*trust;
    }
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x){
        int i=y*w+x;
        float gx=.5f*(z[i-1]-z[i+1]),gy=.5f*(z[i+w]-z[i-w]);
        float t=1.f/std::sqrt(1.f+48.f*(gx*gx+gy*gy));
        result.residual[i].x=gx*t;result.residual[i].y=gy*t;
    }
    return result;
}
} // namespace rp
