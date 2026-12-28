/* Where a climber can hold on. Ledges, frames and rustication are other draws of
   the same house, so their footprint on the plastered wall is collected here.
   No D3D calls. Four tiles of 128 x 128: axis x or y of the house, seen from
   its positive or negative side. Red = calm plaster margin,
   green = more holes: below a ledge, and on a front which would stay whole. Blue = where water runs down
   and leaves dirt, from a hand below a hold to two metres down. */
#ifndef PLASTER_HOLDS_H
#define PLASTER_HOLDS_H
#define PLH_N 128
#define PLH_KEEP .09f      /* full margin, metres */
#define PLH_SLOPE .22f     /* then a slope, long enough for a ragged edge: a straight one looks like a ledge */
typedef struct { float lo[3],hi[3]; } PlFrame;      /* house metres: along x, along y, height */
typedef BYTE PlBits[4][PLH_N][PLH_N/8];
static float plMin3(const float *a) { float m=a[0]<a[1]?a[0]:a[1]; return m<a[2]?m:a[2]; }
static float plMax3(const float *a) { float m=a[0]>a[1]?a[0]:a[1]; return m>a[2]?m:a[2]; }
static int plCell(float v,float lo,float hi) { v=(v-lo)/(hi-lo)*PLH_N; return v<0?-1:v>=PLH_N?PLH_N:(int)v; }
/* One triangle, p in house metres. wall = set for the plastered mesh itself:
   only its level faces, the tops of ledges and walls, can be held. Its
   upright faces are where plaster can fall off, they go to wall. */
static void plHold(PlBits hold,PlBits wall,const PlFrame *f,const float p[3][3]) {
    float a[3],b[3],n[3];
    for(int i=0;i<3;i++) { a[i]=p[1][i]-p[0][i]; b[i]=p[2][i]-p[0][i]; }
    n[0]=a[1]*b[2]-a[2]*b[1]; n[1]=a[2]*b[0]-a[0]*b[2]; n[2]=a[0]*b[1]-a[1]*b[0];
    float l=sq(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
    if(!(l>1e-7f)) return;
    for(int t=0;t<4;t++) {
        int u=t>>1,o=!u; float side=(t&1)?-n[o]:n[o];
        int level=wall && ab(n[2])>=.7f*l;
        if(!level && side<(wall?.7f:.25f)*l) continue;
        BYTE (*bits)[PLH_N/8]=wall && !level ? wall[t] : hold[t];
        float x[3]={p[0][u],p[1][u],p[2][u]},z[3]={p[0][2],p[1][2],p[2][2]};
        int x0=plCell(plMin3(x),f->lo[u],f->hi[u]),x1=plCell(plMax3(x),f->lo[u],f->hi[u]);
        int z0=plCell(plMin3(z),f->lo[2],f->hi[2]),z1=plCell(plMax3(z),f->lo[2],f->hi[2]);
        if(x1<0 || x0>=PLH_N || z1<0 || z0>=PLH_N) continue;
        x0=x0<0?0:x0; z0=z0<0?0:z0; x1=x1>=PLH_N?PLH_N-1:x1; z1=z1>=PLH_N?PLH_N-1:z1;
        float cx=(f->hi[u]-f->lo[u])/PLH_N,cz=(f->hi[2]-f->lo[2])/PLH_N;
        for(int j=z0;j<=z1;j++) for(int i=x0;i<=x1;i++) {
            float q=f->lo[u]+(i+.5f)*cx,r=f->lo[2]+(j+.5f)*cz; int in=1;
            /* Conservative: the cell is outside only when an edge clears all of it. */
            float s=(x[1]-x[0])*(z[2]-z[0])-(x[2]-x[0])*(z[1]-z[0])<0?-1.f:1.f;
            for(int k=0;k<3 && in;k++) {
                int m=(k+1)%3; float ex=(x[m]-x[k])*s,ez=(z[m]-z[k])*s;
                if(ex*(r-z[k])-ez*(q-x[k])+.5f*(ab(ex)*cz+ab(ez)*cx)<0) in=0;
            }
            if(in) bits[j][i>>3]|=(BYTE)(1<<(i&7));
        }
    }
}
static int plOpen[4];      /* per cent of each front which opens, for the log */
static int plStreaks=1;      /* ACB_STREAKS=0 leaves blue empty */
#define PLH_LEAST .11f     /* of a front falls off on every house that is not a clean one */
/* out = 256 x 256 R5G6B5, tile t at column t&1, row t>>1. house = plHouse(). more = what each front got on top. */
static void plHoldMap(PlBits bits,PlBits wall,const PlFrame *f,const float *house,unsigned short *out,int more[4]) {
    static BYTE row[PLH_N][PLH_N],margin[PLH_N][PLH_N],holes[PLH_N][PLH_N],wet[PLH_N][PLH_N];
    for(int t=0;t<4;t++) {
        float cx=(f->hi[t>>1]-f->lo[t>>1])/PLH_N,cz=(f->hi[2]-f->lo[2])/PLH_N;
        #define PLH_RAMP(d) ((d)<=PLH_KEEP ? 255.f : (d)>=PLH_KEEP+PLH_SLOPE ? 0.f : 255*(1-((d)-PLH_KEEP)/PLH_SLOPE))
        int rx=(int)((PLH_KEEP+PLH_SLOPE)/cx)+1,rz=(int)((PLH_KEEP+PLH_SLOPE)/cz)+1;
        /* The ramp only falls with distance: walk outward, the nearest hold decides. A small mesh has many cells in reach. */
        for(int j=0;j<PLH_N;j++) {
            const BYTE *b=bits[t][j]; int any=0;
            memset(row[j],0,PLH_N);
            for(int i=0;i<PLH_N/8;i++) any|=b[i];
            for(int i=0;any && i<PLH_N;i++) for(int k=0;k<=rx;k++)
                if((i>=k && b[(i-k)>>3]>>((i-k)&7)&1) || (i+k<PLH_N && b[(i+k)>>3]>>((i+k)&7)&1)) { row[j][i]=(BYTE)PLH_RAMP((k-1)*cx); break; }
        }
        for(int i=0;i<PLH_N;i++) {
            int last=-1,any=0;
            for(int j=0;j<PLH_N;j++) any|=row[j][i];
            for(int j=PLH_N-1;j>=0;j--) {
                float v=0,under=0,run=0;
                for(int k=0;any && k<=rz;k++) {
                    float r=PLH_RAMP((k-1)*cz); int q=j>=k?row[j-k][i]:0;
                    if(r<=v) break;
                    if(j+k<PLH_N && row[j+k][i]>q) q=row[j+k][i];
                    if(q>v) v=q<r?q:r;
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
