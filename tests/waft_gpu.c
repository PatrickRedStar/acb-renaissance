/* Included in the private copy of tests/atmos.c by waft_gpu.py.
   One rate/phase pair uses the same stream twice. The sole A/B control
   bypasses the multiplier on c[4..6] immediately before submission. */
enum { CAP=96 };
typedef struct { unsigned rgb,change,pixels,high,sum,brightest; } Motion;
typedef struct { unsigned tris; BYTE bytes[74*3*24]; } Quads;
static Quads stream[CAP][3];
static int sample=-1;
static DWORD pixels[H][W],prior[H][W],keyframe[2][H][W];
static Motion stats[2][CAP];
static void check_stream(unsigned call,UINT count,const void *v,UINT stride) {
    if(sample<0) return; /* initial INTZ checks */
    REQUIRE(sample<CAP && call<3 && stride==24 && count<=74);
    Quads *q=&stream[sample][call];
    if(!filtered) {
        q->tris=count;
        memcpy(q->bytes,v,count*3*stride);
    } else {
        REQUIRE(count==q->tris && !memcmp(q->bytes,v,count*3*stride));
    }
}
static void image(const char *kind,int t) {
    char name[96];
    int n=snprintf(name,sizeof(name),"swap-%s-%s-%+d.ppm",kind,filtered?"after":"before",t);
    REQUIRE(n>0 && n<(int)sizeof(name));
    FILE *f=fopen(name,"wb");
    REQUIRE(f && fprintf(f,"P6\n%d %d\n255\n",W,H)>0);
    for(int y=0;y<H;y++) {
        BYTE line[W*3];
        for(int x=0;x<W;x++) for(int c=0;c<3;c++)
            line[3*x+c]=(BYTE)(pixels[y][x]>>(16-8*c));
        REQUIRE(fwrite(line,1,sizeof(line),f)==sizeof(line));
    }
    REQUIRE(!fclose(f));
}
static void sources(int fire,int t,int remove) {
    float ratio=1.1202f;
    if(t<0) ratio=1.1198f+(t<-40?(t+40)*.00055f:0);
    const float weak=.47f+.53f*1.7f*.2f;
    nhs=fire?(remove?2:4):0; nls=fire?0:(remove?2:4);
    for(int i=0;i<4;i++) {
        float x=i<2?0:i==2?-1.8f:1.8f,y=i<2?(i?.65f:-.65f):0;
        float g=i<2?1.f:i==2?weak:weak*ratio;
        int j=(sample&1)?(i^1):i; /* preserve the two anchors on removal */
        Hs[j]=(Hal){x,y,4.2f,(g-.47f)/(.53f*1.7f)};
        Ls[j]=(Lmp){{x,4.2f,y,24},{1,.67f,.36f,.25f},0};
        Ls[j].amb=lum3(Ls[j].c)/g-.1f;
    }
}
enum { LIVE, OCCLUDED, GONE };
static void draw_sample(int fire,int t,unsigned start,int mask) {
    sources(fire,t,mask==GONE);
    sim_ms=start+(unsigned)t;
    ++frameNo;
    cmF=aoF=aoZf=hsF=lsF=frameNo;
    draws=0;
    /* Two stationary leaders remain in the ranking. Their four probes
       land on the narrow central wall. Only the changing source can
       contribute to readback. Its centre is 171 px away from that wall. */
    D3DRECT walls[2]={{W/2-16,0,W/2+16,H},{W/2+154,H/2-17,W/2+189,H/2+17}};
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,depth));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,bg,project(9),0));
    OK(IDirect3DDevice9_Clear(d,mask==OCCLUDED?2:1,walls,D3DCLEAR_ZBUFFER,0,project(2),0));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    OK(IDirect3DDevice9_BeginScene(d));
    REQUIRE(wfLight(d,target,1)==0);
    OK(IDirect3DDevice9_EndScene(d));
    REQUIRE(draws==(mask==GONE?2u:3u) && wfCount==(int)draws);
    if(mask!=GONE) {
        REQUIRE(wfLast[2].fire==fire);
        REQUIRE(t<0?wfLast[2].world[0]<-1.7f:wfLast[2].world[0]>1.7f);
    }
    DWORD state;
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ALPHABLENDENABLE,&state));
    REQUIRE(!state);
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_COLORWRITEENABLE,&state));
    REQUIRE(state==15);
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    for(int y=0;y<H;y++) memcpy(pixels[y],(BYTE*)lock.pBits+lock.Pitch*y,sizeof(pixels[y]));
    OK(IDirect3DSurface9_UnlockRect(copy));
}
static Motion measure(int t,int mask) {
    Motion m={0};
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        DWORD val=pixels[y][x],old=prior[y][x];
        REQUIRE((val>>24)==(bg>>24));
        if(mask!=LIVE || (t<0?x>=W/2:x<W/2)) REQUIRE(val==bg);
        if(val==bg && old==bg) continue;
        unsigned peak=0;
        for(int b=0;b<24;b+=8) {
            int current=(int)((val>>b)&255),base=(int)((bg>>b)&255);
            REQUIRE(current>=base);
            m.rgb+=current-base;
            if(sample>0) {
                unsigned step=(unsigned)abs(current-(int)((old>>b)&255));
                if(step>peak) peak=step;
                m.change+=step;
            }
        }
        m.pixels+=peak>0; m.high+=peak>=8;
        if(peak>m.brightest) m.brightest=peak;
    }
    if(sample>0) m.sum=(unsigned)abs((int)m.rgb-(int)stats[filtered][sample-1].rgb);
    memcpy(prior,pixels,sizeof(prior));
    return m;
}
static void run_swap(int fire,int hz,unsigned start) {
    const char *kind=fire?"fire":"lamp";
    int warm=(hz*320+999)/1000,stop=hz/6+1,n=warm+stop+1;
    REQUIRE(n+2<CAP);
    phase=kind;
    for(filtered=0;filtered<=1;filtered++) {
        /* Discontinuous frame number discards all history between streams. */
        frameNo+=3;
        int recovered=0;
        unsigned peak=0,high=0,changed=0,sum=0,brightest=0;
        for(int i=-warm;i<=stop;i++) {
            int t=i<0?-((-i*1000+hz/2)/hz):((i*1000+hz/2)/hz);
            sample=warm+i;
            draw_sample(fire,t,start,LIVE);
            Motion m=measure(t,LIVE);
            stats[filtered][sample]=m;
            if(m.change>peak) peak=m.change;
            if(m.pixels>changed) changed=m.pixels;
            if(m.high>high) high=m.high;
            if(m.sum>sum) sum=m.sum;
            if(m.brightest>brightest) brightest=m.brightest;
            if(!sample || (t>=100 && !recovered)) {
                int k=sample?1:0;
                REQUIRE(m.rgb>0);
                if(!filtered) memcpy(keyframe[k],pixels,sizeof(pixels));
                else REQUIRE(!memcmp(keyframe[k],pixels,sizeof(pixels)));
                if(k) recovered=t;
            }
            if(hz==60 && start==37000u && (i==-1 || i==0 || i==3 || i==6))
                image(kind,t);
        }
        REQUIRE(recovered>=100 && recovered<=105);
        for(int mask=OCCLUDED;mask<=GONE;mask++) {
            sample=n+mask-1;
            draw_sample(fire,210+mask*17,start,mask);
            stats[filtered][sample]=measure(210+mask*17,mask);
            REQUIRE(!stats[filtered][sample].rgb);
        }
        Motion s=stats[filtered][warm];
        fprintf(out,"SWAP %s hz=%d ms=%u mode=%s frames=%d switch_rgb=%u switch_px=%u "
            "switch_ge8=%u peak_rgb=%u peak_sum=%u peak_px=%u peak_ge8=%u max_channel=%u "
            "match_ms=%d blocked=0 gone=0\n",kind,hz,start,filtered?"after":"before",n,
            s.change,s.pixels,s.high,peak,sum,changed,high,brightest,recovered);
    }
    REQUIRE(stats[0][warm-1].rgb>0 && stats[0][warm].rgb>0);
    REQUIRE(stats[1][warm].change<stats[0][warm].change);
    REQUIRE(stats[1][warm].pixels<stats[0][warm].pixels);
}
static void swaps(void) {
    const int rates[]={30,60,144};
    const unsigned clocks[]={37000u,130900u};
    for(int f=1;f>=0;f--) for(int j=0;j<3;j++) for(int k=0;k<2;k++)
        run_swap(f,rates[j],clocks[k]);
}
