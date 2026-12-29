// Encode finished RGBA mip levels as a complete HD01 texture. Unlike reliefpack there is
// no limit on the distance from an older map: the surface is new.
// pack bc1|bc3|bc3n WIDTH HEIGHT LEVELS < raw-rgba-levels > file.tex
#include "../reliefpack/bc.hpp"
#include <cstdio>
#include <string>
#include <vector>
int main(int c,char **v){
    if(c!=5) return 64;
    std::string mode=v[1]; bool bc3=mode!="bc1",normal=mode=="bc3n";
    int w=std::stoi(v[2]),h=std::stoi(v[3]),levels=std::stoi(v[4]),size=bc3?16:8;
    if((mode!="bc1"&&mode!="bc3"&&mode!="bc3n")||w<4||h<4||w>8192||h>8192||levels<1||levels>14) return 65;
    rp::Byte head[20]={'H','D','0','1'};
    rp::emit(head+4,w,4); rp::emit(head+8,h,4); std::memcpy(head+12,bc3?"DXT5":"DXT1",4); rp::emit(head+16,levels,4);
    if(std::fwrite(head,1,20,stdout)!=20) return 74;
    for(int n=0;n<levels;n++,w=std::max(1,w/2),h=std::max(1,h/2)){
        std::vector<rp::Pixel> p(size_t(w)*h);
        if(std::fread(p.data(),4,p.size(),stdin)!=p.size()) return 66;
        int bw=(w+3)/4,bh=(h+3)/4; std::vector<rp::Byte> out(size_t(bw)*bh*size);
        #pragma omp parallel for schedule(dynamic,8)
        for(int y=0;y<bh;y++) for(int x=0;x<bw;x++){
            rp::Pixel b[16];
            for(int i=0;i<16;i++) b[i]=p[size_t(std::min(h-1,y*4+i/4))*w+std::min(w-1,x*4+i%4)];
            rp::Byte *d=out.data()+(size_t(y)*bw+x)*size;
            if(bc3) rp::fitA(d,b);
            rp::fitRGB(d+(bc3?8:0),b,bc3,normal);
        }
        if(std::fwrite(out.data(),1,out.size(),stdout)!=out.size()) return 74;
    }
    return std::fgetc(stdin)==EOF?0:66;
}
