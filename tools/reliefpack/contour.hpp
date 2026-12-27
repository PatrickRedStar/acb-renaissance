// Narrow mixed-surface trim and panel treatment. Keep colour, normals and
// the independent height reference on the same UV footprint at both scales.
#pragma once
#include "signal.hpp"

namespace rp::edge {
struct Vec {float x,y;};
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y;}
inline float length(Vec a){return std::sqrt(dot(a,a));}
inline float cosine(Vec a,Vec b){return dot(a,b)/std::max(1.e-8f,length(a)*length(b));}
struct Evidence {
    Vec slope,height,tone;
    bool aligned()const{
        float n=length(slope),t=length(tone);
        return n>=.10f&&n<=.92f&&length(height)>=4.f&&t>=3.f&&t<=32.f&&
               cosine(slope,height)>=.80f&&cosine(tone,height)>=.60f&&cosine(slope,tone)>=.60f;
    }
};
struct Corr {
    double x=0,y=0,xx=0,yy=0,xy=0,num=0;
    void add(double a,double b){
        x+=a;y+=b;xx+=a*a;yy+=b*b;xy+=a*b;num++;
    }
    double get()const{
        double var=(num*xx-x*x)*(num*yy-y*y);
        return var>1.e-8?(num*xy-x*y)/std::sqrt(var):0.;
    }
};
struct Grid {
    int w,h;
    std::vector<Sample> samples;
    std::vector<float> z;
    Grid(int width,int height):w(width),h(height),samples(w*h),z(w*h){}
    Evidence at(int i)const{
        return {{-samples[i].nx,samples[i].ny},
                {.5f*(z[i+1]-z[i-1]),.5f*(z[i+w]-z[i-w])},
                {127.5f*(samples[i+1].light-samples[i-1].light),
                 127.5f*(samples[i+w].light-samples[i-w].light)}};
    }
    bool aligned()const{
        Corr a,b,c,d;
        for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
            Evidence e=at(y*w+x);
            a.add(e.slope.x,e.height.x);b.add(e.slope.y,e.height.y);
            c.add(e.slope.x,e.tone.x);d.add(e.slope.y,e.tone.y);
        }
        return a.get()>=.70&&b.get()>=.70&&c.get()>=.20&&d.get()>=.20;
    }
};
inline Surface carve(const Grid& coarse,const Grid& fine,int& supported) {
    if(coarse.w*2!=fine.w||coarse.h*2!=fine.h||!fine.aligned()||!coarse.aligned())
        throw std::invalid_argument("No aligned edge support");
    int w=fine.w,h=fine.h;
    Surface out{w,h,std::vector<Detail>(w*h)};
    // Each measured transition contributes a cross-section to its two
    // shoulders. Blend overlapping strokes before differentiating the
    // relief, so adjacent samples cannot produce a row of isolated spikes.
    std::vector<float> amount(w*h),sum(w*h);
    supported=0;
    for(int y=6;y<h-6;y++)for(int x=6;x<w-6;x++){
        int i=y*w+x,j=(y/2)*coarse.w+x/2;
        Evidence e=fine.at(i),p=coarse.at(j);
        if(!e.aligned()||!p.aligned()||cosine(p.height,e.height)<.75f)continue;
        supported++;
        // Narrow bevel along measured slopes. Use a little of the coarser
        // direction at the same UV to suppress single-level quantization.
        Vec n{.76f*e.slope.x+.24f*p.slope.x,.76f*e.slope.y+.24f*p.slope.y};
        float k=unit((1.f-length(e.slope))/.55f)*(.60f+.40f*smooth(length(e.height)/20.f));
        float len=length(n);
        if(len<.05f)continue;
        float gain=k*smooth((len-.035f)*3.2f);
        for(int dy=-4;dy<=4;dy++)for(int dx=-4;dx<=4;dx++){
            int u=i+dy*w+dx;
            float across=(dx*n.x+dy*n.y)/len;
            float along=(dy*n.x-dx*n.y)/len;
            float r2=across*across/16.f+along*along/6.25f;
            if(r2>=1.f)continue;
            // Do not carry highlights across a painted boundary or a
            // discontinuous step in the height reference.
            float light=fine.samples[u].light-fine.samples[i].light;
            float dz=fine.z[u]-fine.z[i];
            float limit=(1-smooth((std::abs(light)-.24f)*5.f))*
                        (1-smooth((std::abs(dz)-92.f)/52.f));
            float shape=std::clamp(.65f*across+.025f*dz,-1.f,1.f);
            if(dz*across< -3.f)limit=0;
            float weight=(1.f-r2)*(1.f-r2)*limit;
            amount[u]+=gain*weight*shape;
            sum[u]+=weight;
        }
    }
    if(supported<w*h/200 || supported>w*h/5)
        throw std::invalid_argument("No aligned edge support");
    for(int i=0;i<w*h;i++)
        amount[i]=std::clamp(amount[i]/std::max(.45f,sum[i]),-1.f,1.f);
    for(int y=2;y<h-2;y++)for(int x=2;x<w-2;x++){
        int i=y*w+x;
        float dx=.21f*(amount[i-1]-amount[i+1]),dy=.21f*(amount[i+w]-amount[i-w]);
        float norm=1.f/std::sqrt(1.f+48.f*(dx*dx+dy*dy));
        auto& d=out.residual[i];
        d.x=dx*norm;d.y=dy*norm;
        d.tone=std::clamp(amount[i]*20.f,-15.f,12.f);
    }
    return out;
}
} // namespace rp::edge
