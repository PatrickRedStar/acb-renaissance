/* Compile with -Inext/dressing. For a header predating spikes, pass
   -DND_LEGACY_ROSETTE as well. Pure C, no D3D.
   This uses the same sine approximation as the 32-bit test. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint32_t DWORD;
typedef struct {float p[3]; DWORD n,t,c,uv,ao;} V;
static float sinf_(float x){
    float k=x*.15915494f;
    int i=(int)k;
    if(i>k)i--;
    x=(k-i)*2-1;
    float a=x<0?-x:x,y=4*x*(1-a);
    return -(.225f*(y*(y<0?-y:y)-y)+y);
}
static int nbn;
static int covered(const float*w,float x,float y,float z,float h){
    (void)w;(void)x;(void)y;(void)z;(void)h;
    abort();
}
#define ND_TEST
#include <dressing.h>
enum { N=4096, PREFIX=5*ND_MIN_GRASS, VCOUNT=ND_FLOWER*5, END=PREFIX+VCOUNT };
static const float identity[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static const int tri[9]={0,1,2,1,3,2,2,3,4};
static double maximum,extent,minimum=1.,height,pitch,margin=1.,area,minarea=1.;
static double gap2,lo=10.,hi,outerdrop,curvature,small=1.,average_width;
static unsigned groups[15],outside;
static uint32_t signature=2166136261u;
#ifndef ND_LEGACY_ROSETTE
#include "spikes_cpu.h"
#endif
static void check(unsigned ix,unsigned iy,int probe) {
    float x=(ix+.25f)/256.f,y=(iy+.25f)/256.f;
    V buf[END+1],safe[END+1];
    memset(buf,0x52,sizeof buf);
    for(int i=0;i<PREFIX;i++){
        int j=i%5;
        buf[i]=(V){{(x+(j&1?.005f:-.005f))*262136.f,y*262136.f,
                     (j==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                     0xffe6d3bc,0x663344ab,0x93950000};
    }
    NdRoot r;
    assert(ndRoot(&r,buf,0,0)>=0 && ndIsHerb(&r));
    signature=(signature^r.hash)*16777619u;
    memcpy(safe,buf,sizeof buf);
    assert(ndBuild(buf,END-1,ND_MIN_GRASS,0,0,identity)==0);
    assert(!memcmp(safe,buf,sizeof buf));
    assert(ndBuild(buf,END,ND_MIN_GRASS,0,0,identity)==ND_FLOWER);
    assert(ndBuild(safe,END,ND_MIN_GRASS,0,0,identity)==ND_FLOWER);
    assert(!memcmp(safe,buf,sizeof buf));
    for(int i=5;i<PREFIX;i++) assert(!memcmp(buf+i,buf+i%5,sizeof(V)));
    for(unsigned i=0;i<sizeof(V);i++) assert(((unsigned char*)(buf+END))[i]==0x52);
#ifndef ND_LEGACY_ROSETTE
    if(!probe)check_spikes(&r,buf);
#endif
    double peak=-1.,azimuth[14],surface=0;
    int outer=0;
    for(int j=0;j<14;j++){
        V *v=buf+PREFIX+5*j;
        double p[5][3];
        for(int i=0;i<5;i++){
            const V *a=v+i;
            p[i][0]=a->p[0]/262136.f-x;p[i][1]=a->p[1]/262136.f-y;p[i][2]=a->p[2]/262136.f-r.z;
            double radius=hypot(p[i][0],p[i][1]),z=p[i][2],nl=0;
            assert(isfinite(radius+z)&&z>=-.00901&&z<=r.height+.00001&&radius<.111);
            assert(a->uv==r.sample.uv && a->t==r.sample.t && (a->n>>24)==(r.sample.n>>24));
            assert(a->c>>24==r.sample.c>>24 && (a->ao&0xffff00ff)==(r.sample.ao&0xffff0000));
            for(int k=0;k<3;k++){
                double c=((int)((a->n>>(8*k))&255)-127)/127.;
                nl+=c*c;
            }
            assert(nl>.965&&nl<1.035);
            double hidden=(((a->ao>>8)&255)*.415/255)-z-.32*radius;
            margin=fmin(margin,hidden);assert(hidden>0);
            maximum=fmax(maximum,z);extent=fmax(extent,radius);peak=fmax(peak,z);
            if(i<2)assert(z<0);
        }
        for(int t=0;t<9;t+=3){
            double *a=p[tri[t]],*b=p[tri[t+1]],*c=p[tri[t+2]];
            double u[3],w[3];
            for(int k=0;k<3;k++){u[k]=b[k]-a[k];w[k]=c[k]-a[k];}
            double z=u[0]*w[1]-u[1]*w[0],x0=u[1]*w[2]-u[2]*w[1],y0=u[2]*w[0]-u[0]*w[2];
            double ar=.5*sqrt(x0*x0+y0*y0+z*z);
            assert(z<0 && ar>1e-7);surface+=ar;minarea=fmin(minarea,ar);
        }
        double mx=.5*(p[2][0]+p[3][0]),my=.5*(p[2][1]+p[3][1]);
        double tx=p[4][0],ty=p[4][1];
        azimuth[j]=atan2(tx,ty);
        double def=fabs(mx*ty-my*tx)/hypot(tx,ty);
        curvature+=def;
        average_width+=hypot(p[2][0]-p[3][0],p[2][1]-p[3][1]);
        if(p[4][2]<.60*r.height){
            assert(j==outer);outer++;outside++;
            double drop=p[2][2]-p[4][2];assert(drop>0);
            outerdrop+=drop;
        }
    }
    assert(outer==7||outer==8);
    groups[outer]++;
    const double circle=6.28318530718;
    for(int i=0;i<14;i++){
        int next=i==outer-1?0:i==13?outer:i+1;
        double gap=azimuth[next]-azimuth[i];
        if(gap<0)gap+=circle;
        assert(gap>.15&&gap<1.8);
        double diff=(gap-circle/(i<outer?outer:14-outer))*360./circle;
        gap2+=diff*diff;lo=fmin(lo,gap);hi=fmax(hi,gap);
    }
    height+=peak;
    minimum=fmin(minimum,peak);
    pitch+=peak/r.height;
    area+=surface;
    small=fmin(small,surface);
    if(probe)printf("fixture peak %.2f mm area %.1f cm2\n",peak*1e3,surface*1e4);
}
int main(void){
#ifndef ND_LEGACY_ROSETTE
    ndSpikesEnabled=0; /* Preserve the original 4096-rosette control. */
#endif
    int n=0;
    for(unsigned i=0;i<1024*1024 && n<N;i++){
        unsigned pos=(i*174317u+8401u)&1048575u;
        unsigned x=pos%1024,y=pos/1024;
        DWORD h=ndHash(x*73856093u ^ y*19349663u ^ 0x31995b3du);
        if((h&255)<34 && (h&0x300u)==0x300u){
            check(x,y,0);
            n++;
        }
    }
    assert(n==N);
#ifndef ND_LEGACY_ROSETTE
    report_spikes();
#endif
    printf("roots=%d signature=%08x 7+7=%u 8+6=%u peak mm min/avg/max=%.2f/%.2f/%.2f avg_fraction=%.3f radial max mm=%.2f full-fade min mm=%.3f\n",n,signature,groups[7],groups[8],minimum*1000,height*1000/N,maximum*1000,pitch/N,extent*1000,margin*1000);
    printf("gap RMS degrees=%.2f range=%.2f..%.2f bow mm=%.2f outer drop mm=%.2f mean width mm=%.2f area cm2 min/avg=%.2f/%.2f min_triangle_mm2=%.2f\n",sqrt(gap2/(14*N)),lo*57.2958,hi*57.2958,1e3*curvature/(14*N),1e3*outerdrop/outside,1e3*average_width/(14*N),small*1e4,area*1e4/N,minarea*1e6);
    check(968,20,1);
}
