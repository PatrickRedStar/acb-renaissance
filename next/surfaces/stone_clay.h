/* The local tile L8 has three roll caps across U and four joins down V.
   Fit only that layout. Failure leaves the field byte-for-byte unchanged.
   Coordinates below are texel centres, with periodic boundaries. */
#ifndef STONE_CLAY_H
#define STONE_CLAY_H
#define SW_CLAY_PROFILE 2
#if SW_SIDE != 256
#error Recalibrate the clay fit for this mip size
#endif
typedef struct {
    float seam[4][256];
    float centre[8][3];
} SwClay;
static inline int swClayStrip(const SwU8 *src,int x,int y) {
    const SwU8 *p=src+((unsigned)y&255u)*256;
    return p[(x-3)&255]+p[(x-1)&255]+p[x]+p[(x+1)&255]+p[(x+3)&255];
}
static inline int swClayFit(SwClay *fit,const SwU8 *src) {
    /* Follow the trough bracketed by higher samples on both sides.
       The drift penalty favours the nearest joint when several match. */
    int good=0;
    for(int k=0;k<4;k++){
        int pick[256];
        for(int x=0;x<256;x++){
            int best=0,shift=0;
            for(int t=-17;t<=15;t++){
                int y=k*64+t;
                int low=swClayStrip(src,x,y-1)+2*swClayStrip(src,x,y)+swClayStrip(src,x,y+1);
                int high=swClayStrip(src,x,y+9)+swClayStrip(src,x,y-8);
                int score=2*high-low-3*t*t;
                if(score>best){best=score;shift=t;}
            }
            pick[x]=shift;good+=best>900;
        }
        /* Triangular filter across the slope. A chip on one tile must
           not redirect its neighbours onto an unrelated dark patch. */
        for(int x=0;x<256;x++){
            int z=10*pick[x];
            for(int j=1;j<10;j++)z+=(10-j)*(pick[(x+j)&255]+pick[(x-j)&255]);
            fit->seam[k][x]=z*(1.f/100.f);
        }
    }
    if(good<480)return 0;
    /* Estimate three centres independently in each 32 texel band.
       A broad curved cap is higher than both shoulders together. */
    int solid=0;
    for(int k=0;k<8;k++){
        int sum[256]={0};
        for(int j=-12;j<=12;j++){
            const SwU8 *row=src+((k*32+16+j)&255)*256;
            for(int x=0;x<256;x++)sum[x]+=row[x];
        }
        for(int p=0;p<3;p++){
            int ref=32+(256*p+1)/3;
            int best=0,den=0,num=0;
            for(int t=-17;t<=17;t++){
                int x=ref+t;
                int top=sum[x-4]+sum[x-2]+sum[x]+sum[x+2]+sum[x+4];
                int side=sum[(x-18)&255]+sum[(x+18)&255];
                int score=2*top-5*side-12*t*t;
                if(score>best)best=score;
                if(score>0){
                    int w=(score>>5)*(score>>5);
                    num+=w*t;den+=w;
                }
            }
            solid+=best>6000;
            fit->centre[k][p]=ref+(den?(float)num/den:0.f);
        }
    }
    if(solid<16)return 0;
    for(int p=0;p<3;p++){
        float mean=0.f;
        for(int k=0;k<8;k++)mean+=fit->centre[k][p]*.125f;
        for(int k=0;k<8;k++){
            float r=fit->centre[k][p];
            float fixed=32+(256*p+1)/3;
            fit->centre[k][p]=.22f*r+.57f*mean+.21f*fixed;
        }
    }
    return 1;
}
static inline int swClayPrepare(SwU8 *map) {
    /* Single render thread, shared scratch like the gradient pass. */
    static SwClay fit;
    if(!swClayFit(&fit,map))return 0;
    for(int y=0;y<256;y++){
        float peak[3];
        int i=((y+240)&255)>>5;
        float z=swEase(((y+16)&31)*(1.f/32.f));
        for(int j=0;j<3;j++)
            peak[j]=fit.centre[i][j]+z*(fit.centre[(i+1)&7][j]-fit.centre[i][j]);
        for(int x=0;x<256;x++){
            int k=y>>6;
            float offset=(y&63)-fit.seam[k][x];
            if(offset<0){k=(k+3)&3;offset=(float)((y&63)+64)-fit.seam[k][x];}
            else if(offset>=64.f+fit.seam[(k+1)&3][x]-fit.seam[k][x]){
                k=(k+1)&3;offset=(float)((y&63)-64)-fit.seam[k][x];
            }
            float t=offset/(64.f+fit.seam[(k+1)&3][x]-fit.seam[k][x]);
            float w=x-peak[0];
            float b=x-peak[1],c=x-peak[2];
            if(w>128.f)w-=256.f;
            if(c< -128.f)c+=256.f;
            if(b*b<w*w)w=b;
            if(c*c<w*w)w=c;
            /* Smooth, compact cross-section with a recessed bed.
               The raised nose follows the curved joint, not a UV grid. */
            float arc=swUnit(1.f-w*w*(1.f/(32.f*32.f)));
            arc*=arc;
            float lap=swEase(t*15.f)*(1.f-swEase((t-.90f)*10.f));
            float fade=1.f-swEase((t-.14f)*2.4f);
            int n=y*256+x;
            float raw=map[n];
            float body=45.f+116.f*arc+76.f*fade+.10f*(raw-195.f);
            float rise=body*lap*(0.760f+0.240f*swEase((raw-40.f)/110.f));
            map[n]=(SwU8)(swUnit(rise/255.f)*255.f+.5f);
        }
    }
    return 1;
}
#endif
