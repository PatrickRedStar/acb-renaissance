// Narrow, self-contained BC1/BC3 path for HD01. All byte counts are checked by the reader.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace rp {
using Byte = uint8_t;
using U32 = uint32_t;
struct Pixel { Byte r,g,b,a; };
static_assert(sizeof(Pixel)==4);
inline int clamp8(float n){return std::clamp(int(n+0.5f),0,255);}
inline U32 value(const Byte* src,int n){
    U32 r=0;
    for(int i=0;i<n;++i) r|=U32(src[i])<<(8*i);
    return r;
}
inline void emit(Byte* out,U32 r,int n){
    for(int i=0;i<n;++i) out[i]=Byte(r>>(i*8));
}
inline Pixel rgb(U32 v){
    U32 r=v>>11,g=(v>>5)&63,b=v&31;
    return {Byte((r<<3)|(r>>2)),Byte((g<<2)|(g>>4)),Byte((b<<3)|(b>>2)),255};
}
inline U32 quantize(float r,float g,float b){
    return (((clamp8(r)*31+127)/255)<<11)|(((clamp8(g)*63+127)/255)<<5)|((clamp8(b)*31+127)/255);
}
inline Pixel blend(Pixel a,Pixel b,int i,int j){
    return {Byte((i*a.r+j*b.r)/(i+j)),Byte((i*a.g+j*b.g)/(i+j)),Byte((i*a.b+j*b.b)/(i+j)),255};
}
inline void palette(Pixel* p,U32 a,U32 b,bool bc3){
    p[0]=rgb(a); p[1]=rgb(b);
    if(bc3||a>b) { p[2]=blend(p[0],p[1],2,1);p[3]=blend(p[0],p[1],1,2); }
    else {p[2]=blend(p[0],p[1],1,1);p[3]={0,0,0,0};}
}
inline void alpha(int a,int b,int* values){
    values[0]=a;values[1]=b;
    for(int k=1;k<7;++k)values[k+1]=((7-k)*a+k*b)/7;
    if(a<=b){
        for(int k=1;k<5;++k)values[k+1]=((5-k)*a+k*b)/5;
        values[6]=0;values[7]=255;
    }
}
inline void decode(const Byte* src,bool bc3,Pixel* p){
    const Byte* block=src+(bc3?8:0);
    Pixel q[4];palette(q,value(block,2),value(block+2,2),bc3);
    U32 mask=value(block+4,4);
    for(int k=0;k<16;++k)p[k]=q[(mask>>(k*2))&3];
    if(bc3){
        int vals[8];alpha(src[0],src[1],vals);
        for(int j=0;j<2;++j){
            U32 bits=value(src+2+3*j,3);
            for(int k=0;k<8;++k)p[j*8+k].a=Byte(vals[(bits>>(k*3))&7]);
        }
    }
}
inline int delta(Pixel a,Pixel b){
    int r=a.r-b.r,g=a.g-b.g,z=a.b-b.b;
    return r*r+2*g*g+z*z;
}
inline int dist(Pixel a,Pixel b,bool normal,bool bc3){
    int x=(bc3?a.a:a.r)-(bc3?b.a:b.r),y=a.g-b.g;
    return normal ? x*x+y*y : delta(a,b);
}
// Include the unchanged block as a candidate. Refit endpoints to the original
// partition, then a second partition along the dominant colour axis. Neither
// the BC3 opacity plane nor a BC1 cut-out may change on a diffuse map.
inline void fitRGB(Byte* dst,const Pixel* p,bool bc3,bool ag){
    if(!bc3 && value(dst,2)<=value(dst+2,2)){
        for(int i=0;i<16;++i)if(((dst[4+i/4]>>(2*(i%4)))&3)==3)return;
    }
    int best=0;
    Pixel table[4];palette(table,value(dst,2),value(dst+2,2),bc3);
    U32 mask=value(dst+4,4);
    for(int i=0;i<16;++i)best+=delta(p[i],table[(mask>>(i*2))&3]);
    if(best<12)return;
    auto test=[&](U32 a,U32 b){
        if(!bc3 && a<=b){
            if(a==b){if(a<65535)++a;else --b;}else std::swap(a,b);
        }
        palette(table,a,b,bc3); U32 bits=0; int total=0;
        for(int k=0;k<16;++k){
            int d=delta(p[k],table[0]),id=0;
            for(int j=1;j<4;++j){
                int e=delta(p[k],table[j]);
                if(e<d){d=e;id=j;}
            }
            total+=d;bits|=U32(id)<<(k*2);
        }
        if(total<best){
            best=total;emit(dst,a,2);emit(dst+2,b,2);emit(dst+4,bits,4);
        }
        return bits;
    };
    auto refine=[&](U32 bits){
        constexpr int weight[]={3,0,2,1};
        int aa=0,ab=0,bb=0,r=0,g=0,b=0,s=0,t=0,u=0;
        for(int i=0;i<16;++i){
            int x=weight[(bits>>(2*i))&3],y=3-x;
            aa+=x*x;ab+=x*y;bb+=y*y;
            r+=x*p[i].r;g+=x*p[i].g;b+=x*p[i].b;
            s+=y*p[i].r;t+=y*p[i].g;u+=y*p[i].b;
        }
        int det=aa*bb-ab*ab;
        if(!det)return;
        float z=3.f/det;
        test(quantize((r*bb-s*ab)*z,(g*bb-t*ab)*z,(b*bb-u*ab)*z),
             quantize((s*aa-r*ab)*z,(t*aa-g*ab)*z,(u*aa-b*ab)*z));
    };
    refine(mask);
    int lo=0,hi=0;
    auto luma=[&](int i){return ag?int(p[i].g):int(p[i].r)+p[i].g*2+p[i].b;};
    for(int i=1;i<16;++i){
        if(luma(i)<luma(lo))lo=i;
        if(luma(i)>luma(hi))hi=i;
    }
    auto enc=[&](int i){return quantize(p[i].r,p[i].g,p[i].b);};
    refine(test(enc(hi),enc(lo)));
}
inline void fitA(Byte* dst,const Pixel* p){
    int lo=255,hi=0;
    for(int i=0;i<16;++i){lo=std::min(lo,int(p[i].a));hi=std::max(hi,int(p[i].a));}
    int best=1<<29;
    auto test=[&](int a,int b){
        int table[8],cost=0;alpha(a,b,table);
        uint64_t bits=0;
        for(int i=0;i<16;++i){
            int d=256,sel=0;
            for(int j=0;j<8;++j){
                int e=std::abs(p[i].a-table[j]);
                if(e<d){sel=j;d=e;}
            }
            cost+=d*d;bits|=uint64_t(sel)<<(3*i);
        }
        if(cost<best){
            best=cost; dst[0]=Byte(a);dst[1]=Byte(b);
            for(int j=0;j<6;++j)dst[j+2]=Byte(bits>>(8*j));
        }
    };
    test(dst[0],dst[1]);test(hi,lo);
    if(hi-lo>=14){int inset=(hi-lo)/18;test(hi-inset,lo+inset);}
}
inline int norm2(Pixel a,bool bc3){
    int x=2*(bc3?a.a:a.r)-255,y=2*a.g-255;
    return x*x+y*y;
}
inline bool encode(Byte* dest,const Pixel* original,const Pixel* goal,bool bc3,bool normal){
    Byte trial[16];int size=bc3?16:8;
    std::memcpy(trial,dest,size);
    if(normal && bc3)fitA(trial,goal);
    fitRGB(trial+(bc3?8:0),goal,bc3,normal&&bc3);
    Pixel decoded[16];decode(trial,bc3,decoded);
    int initial=0,final=0;
    for(int i=0;i<16;++i){
        auto a=original[i],b=decoded[i];
        if(!normal && a.a!=b.a)return false;
        if(normal && norm2(b,bc3)>255*255 && norm2(b,bc3)>norm2(a,bc3))return false;
        if(dist(a,b,normal,bc3)>(normal?22*22:4*21*21))return false;
        initial+=dist(a,goal[i],normal,bc3);
        final+=dist(b,goal[i],normal,bc3);
    }
    if(final*10>=initial*9)return false;
    std::memcpy(dest,trial,size);
    return true;
}
} // namespace rp
