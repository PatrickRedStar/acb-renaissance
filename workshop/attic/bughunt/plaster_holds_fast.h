#ifndef PLASTER_HOLDS_FAST_H
#define PLASTER_HOLDS_FAST_H
static void plHoldMapFast(PlBits bits,PlBits wall,const PlFrame *f,const float *house,unsigned short *out,int more[4]) {
    static BYTE row[PLH_N][PLH_N],margin[PLH_N][PLH_N],holes[PLH_N][PLH_N],wet[PLH_N][PLH_N];
    for(int t=0;t<4;t++) {
        float cx=(f->hi[t>>1]-f->lo[t>>1])/PLH_N,cz=(f->hi[2]-f->lo[2])/PLH_N;
        #define PLH_RAMP(d) ((d)<=PLH_KEEP ? 255.f : (d)>=PLH_KEEP+PLH_SLOPE ? 0.f : 255*(1-((d)-PLH_KEEP)/PLH_SLOPE))
        int rx=(int)((PLH_KEEP+PLH_SLOPE)/cx)+1,rz=(int)((PLH_KEEP+PLH_SLOPE)/cz)+1;
        for(int j=0;j<PLH_N;j++) { int any=0; for(int i=0;i<PLH_N/8;i++) any|=bits[t][j][i]; if(!any) { memset(row[j],0,PLH_N); continue; }
        for(int i=0;i<PLH_N;i++) {
            float v=0;
            /* the ramp only falls with distance: the nearest set bit decides */
            for(int k=0;k<=rx;k++) if((i>=k && (bits[t][j][(i-k)>>3]>>((i-k)&7)&1)) || (i+k<PLH_N && (bits[t][j][(i+k)>>3]>>((i+k)&7)&1))) {
                float d=(k-1)*cx; v=PLH_RAMP(d); break;
            }
            row[j][i]=(BYTE)v;
        } }
        for(int i=0;i<PLH_N;i++) {
            int last=-1,any=0; for(int j=0;j<PLH_N;j++) any|=row[j][i];
            for(int j=PLH_N-1;j>=0;j--) {
                float v=0,under=0,run=0;
                if(any) for(int k=0;k<=rz;k++) {
                    float d=(k-1)*cz,r=PLH_RAMP(d),q; if(r<=v) break;      /* nothing farther can raise v */
                    if(j>=k) { q=r<row[j-k][i]?r:row[j-k][i]; if(q>v) v=q; }
                    if(j+k<PLH_N) { q=r<row[j+k][i]?r:row[j+k][i]; if(q>v) v=q; }
                }
                if(v>0 && v<255) {      /* the slope wanders by about 10 cm, the full margin and the far end stay */
                    float q=v*(1.f/255),r=1-q,k=plValue(2*i,2*j,23,40+t); k=k*k*(3-2*k);
                    v=255*(q*q*q*(1-k)+(1-r*r*r)*k);
                }
                if(bits[t][j][i>>3]>>(i&7)&1) last=j;
                if(last>=0) { float d=(last-j)*cz; under=d<.6f || d>2.2f ? 0 : 255*(1-(d-.6f)*(1/1.6f));
                    run=d<.12f || d>1.95f ? 0 : d<.27f ? (d-.12f)*(1/.15f) : 1-(d-.27f)*(1/1.68f); }
                margin[j][i]=(BYTE)v; holes[j][i]=(BYTE)(under*(1-v*(1.f/255))*PLH_UNDER); wet[j][i]=(BYTE)(plStreaks ? run*(255-v) : 0);
            }
        }
        more[t]=plOpen[t]=0;
        if(house[0]<0) goto pack;
        {      /* How much would open here: the mask without its small detail, over the front. */
        int hist[256]={0},n=0,k=256,x,y,all=0;
        for(y=0;y<PLH_N;y++) for(x=0;x<PLH_N;x++) {
            if(!(wall[t][y][x>>3]>>(x&7)&1)) continue;
            float q=plBroadAt(f->lo[t>>1]+(x+.5f)*cx+house[1+(t>>1)],f->lo[2]+(y+.5f)*cz)
                    +holes[y][x]*(PLH_GAIN/255)-margin[y][x]*(PLH_STOP/255);
            hist[q<0?0:q>=1?255:(int)(q*256)]++; all++;
        }
        if(all*cx*cz<4) goto pack;      /* square metres */
        while(k>1 && n<(int)(PLH_LEAST*all)) n+=hist[--k];
        float add=(1-house[0]-k*(1.f/256))*(255/PLH_GAIN);
        if(add>0) more[t]=(int)add;
        if(add>0) for(y=0;y<PLH_N;y++) for(x=0;x<PLH_N;x++) {
            int a=holes[y][x]+(int)(add*(1-margin[y][x]*(1.f/255)));
            holes[y][x]=(BYTE)(a>255?255:a);
        }
        n=0;
        for(y=0;y<PLH_N;y++) for(x=0;x<PLH_N;x++) if(wall[t][y][x>>3]>>(x&7)&1)
            n+=plBroadAt(f->lo[t>>1]+(x+.5f)*cx+house[1+(t>>1)],f->lo[2]+(y+.5f)*cz)
               +holes[y][x]*(PLH_GAIN/255)-margin[y][x]*(PLH_STOP/255)>=1-house[0];
        plOpen[t]=100*n/all;
        }
pack:
        for(int j=0;j<PLH_N;j++) for(int i=0;i<PLH_N;i++)
            out[((t>>1)*PLH_N+j)*2*PLH_N+(t&1)*PLH_N+i]=(unsigned short)((margin[j][i]+4)*31/259<<11|(holes[j][i]+2)*63/257<<5|(wet[j][i]+4)*31/259);
        #undef PLH_RAMP
    }
}
#endif
