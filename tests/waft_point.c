/* Included in an isolated tests/atmos.c. Three simultaneous observations
   use one simulation clock and the same submitted particle stream. Only
   foreground depth changes. The physical receiver behind the plume is
   24 metres away so the 10-metre case also has a clear background. */
enum { CLEAR_VIEW, STATIC_EDGE, PASSING_EDGE, VIEWS, PANEL=12 };
static const char *labels[VIEWS]={"open","fixed","moving"};
static int view=-1;
static DWORD history[VIEWS][2][H][W];
static BYTE stream[74*3*24];
static UINT nstream;
static float constants[24];
static void check_stream(UINT count,const void *v,UINT stride) {
    if(view<0) return; /* seven reference scenes */
    UINT n=count*3*stride;
    REQUIRE(!draws && n<=sizeof(stream));
    if(view==CLEAR_VIEW) {
        memcpy(stream,v,n);
        nstream=n;
    } else REQUIRE(n==nstream && !memcmp(v,stream,n));
}

typedef struct {
    unsigned long long rgb;
    unsigned lit,ge8,ge16,peak,aba8,aba16;
} PointStats;

/* At most one event per pixel and frame, regardless of RGB coincidences.
   Both legs of a one-frame excursion must clear the threshold in the same
   channel, and that channel must return to within 2 levels of its start. */
static inline void observe(PointStats *s,int i,DWORD a,DWORD b,DWORD c) {
    if(c==bg && (!i || b==bg)) return;
    unsigned peak=0,aba=0;
    for(int k=0;k<24;k+=8) {
        int x=(int)((a>>k)&255),y=(int)((b>>k)&255),z=(int)((c>>k)&255);
        int base=(int)((bg>>k)&255);
        REQUIRE(z>=base);
        s->rgb+=(unsigned)(z-base);
        if(!i) continue;
        unsigned delta=(unsigned)abs(z-y);
        if(delta>peak) peak=delta;
        if(i>1 && delta>=8 && abs(x-z)<=2) {
            unsigned prev=(unsigned)abs(y-x),both=prev<delta?prev:delta;
            if(both>aba) aba=both;
        }
    }
    s->lit+=c!=bg;
    s->ge8+=peak>=8;
    s->ge16+=peak>=16;
    s->aba8+=aba>=8;
    s->aba16+=aba>=16;
    if(peak>s->peak) s->peak=peak;
}

static void check_counts(void) {
    PointStats s={0};
    observe(&s,0,0,0,bg);
    observe(&s,1,0,bg,bg+0x101010u);
    observe(&s,2,bg,bg+0x101010u,bg);
    REQUIRE(s.rgb==48 && s.lit==1 && s.peak==16);
    REQUIRE(s.ge8==2 && s.ge16==2 && s.aba8==1 && s.aba16==1);
    /* 14 on the second leg is not a return at 16. The following
       test cases reject a residual of 3 and mismatched channels. */
    observe(&s,2,bg,bg+16,bg+2);
    observe(&s,2,bg,bg+20,bg+3);
    observe(&s,2,bg,bg+16,bg+0x1010u);
    REQUIRE(s.aba8==2 && s.aba16==1);
    observe(&s,2,bg+8,bg,bg+8);
    REQUIRE(s.aba8==3 && s.aba16==1);
}

static void sample_view(PointStats *s,int i,int hz,int depth_m,double angle,int day) {
    int radius=depth_m==4 ? PANEL : PANEL/2;
    double theta=angle*(3.141592653589793/180.0);
    double nx=cos(theta),ny=sin(theta);
    double edge=view==STATIC_EDGE ? 0 : (2*i-hz)*(1.5*radius/hz);
    D3DRECT bars[2*PANEL];
    unsigned rows=0;
    BYTE mask[2*PANEL][2*PANEL]={{0}};
    if(view!=CLEAR_VIEW) for(int y=-radius;y<radius;y++) {
        int left=radius,right=-radius;
        for(int x=-radius;x<radius;x++) {
            if((x+.5)*nx+(y+.5)*ny<=edge+.00001) {
                mask[y+radius][x+radius]=1;
                if(left>x) left=x;
                right=x+1;
            }
        }
        if(right>left) bars[rows++]=(D3DRECT){W/2+left,H/2+y,W/2+right,H/2+y+1};
    }
    ++frameNo;
    cmF=aoF=aoZf=hsF=lsF=frameNo;
    draws=0;
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,depth));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,bg,project(24),0));
    if(rows) OK(IDirect3DDevice9_Clear(d,rows,bars,D3DCLEAR_ZBUFFER,0,project(2),0));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    OK(IDirect3DDevice9_BeginScene(d));
    REQUIRE(!wfLight(d,target,wfNight(1.f,0,day?.5f:0.f)));
    OK(IDirect3DDevice9_EndScene(d));
    if(day) REQUIRE(!draws && !wfCount);
    else {
        REQUIRE(draws==1 && wfCount==1 && wfLast[0].fire==nhs);
        float values[24];
        OK(IDirect3DDevice9_GetPixelShaderConstantF(d,0,values,6));
        if(view==CLEAR_VIEW) memcpy(constants,values,sizeof(values));
        else REQUIRE(!memcmp(constants,values,sizeof(values)));
    }

    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    int same=i==0 ? CLEAR_VIEW : 2*i==hz ? STATIC_EDGE : -1;
    int dark=day || (view==PASSING_EDGE && i==hz);
    for(int y=0;y<H;y++) {
        const DWORD *line=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*y);
        if(view==same) memcpy(reference[y],line,sizeof(reference[y]));
        if(view==PASSING_EDGE && same>=0) REQUIRE(!memcmp(reference[y],line,sizeof(reference[y])));
        DWORD *ac=history[view][i&1][y];
        const DWORD *b=history[view][1-(i&1)][y];
        int panel=y>=H/2-radius && y<H/2+radius;
        for(int x=0;x<W;x++) {
            DWORD p=line[x];
            REQUIRE((p>>24)==(bg>>24));
            if(dark) REQUIRE(p==bg);
            /* Exclude the full swept square from every member of the
               triplet, even with no foreground: same region every frame. */
            if(panel && x>=W/2-radius && x<W/2+radius) {
                if(mask[y-H/2+radius][x-W/2+radius]) REQUIRE(p==bg);
                continue;
            }
            observe(s,i,ac[x],b[x],p);
            ac[x]=p;
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
}

static void sequence(int depth_m,unsigned start,double angle,int hz) {
    PointStats stats[VIEWS]={{0}};
    /* Discard the previous sequence's history. Each view is a separate
       D3D submission with exactly the same timestamp for the given i. */
    frameNo+=3;
    for(int i=0;i<=hz;i++) {
        sim_ms=start+(unsigned)((1000*i+hz/2)/hz);
        for(view=0;view<VIEWS;view++) sample_view(&stats[view],i,hz,depth_m,angle,0);
    }
    for(int j=0;j<VIEWS;j++) {
        const PointStats *s=&stats[j];
        REQUIRE(s->lit && s->rgb && s->ge8>=s->ge16 && s->aba8>=s->aba16);
        fprintf(out,"POINT fire=%d z=%d hz=%d start=%u deg=%.2f mode=%s frames=%d "
                "rgb=%llu lit=%u ge8=%u ge16=%u peak=%u aba8=%u aba16=%u\n",
                nhs,depth_m,hz,start,angle,labels[j],hz+1,s->rgb,s->lit,s->ge8,
                s->ge16,s->peak,s->aba8,s->aba16);
    }
}

static void points(void) {
    phase="point";
    check_counts();
    const unsigned offsets[]={0,12750,25400,54200,72000,93650};
    const int rates[]={30,60,144};
    const double directions[][2]={{0,67.5},{33.75,123.75}};
    const double *angles=directions[POINT_HOLDOUT];
    unsigned rows=0,frames=0,day=0;
    for(int fire=0;fire<2;fire++) for(int z=4;z<=10;z+=6) {
        nhs=fire; nls=!fire;
        Hs[0]=(Hal){0,0,(float)z,.34f};
        Ls[0]=(Lmp){{0,(float)z,0,24},{1,.67f,.36f,.25f},0};
        sim_ms=POINT_START;
        for(view=0;view<VIEWS;view++) {
            PointStats control={0};
            sample_view(&control,15,30,z,angles[0],1);
            REQUIRE(!control.rgb && !control.lit);
            day++;
        }
        /* Each direction has its own three clocks, so an open sequence
           is never counted twice. All rates share both time endpoints. */
        for(int k=0;k<6;k++) for(int r=0;r<3;r++) {
            sequence(z,POINT_START+offsets[k],angles[k%2],rates[r]);
            rows+=VIEWS;
            frames+=(rates[r]+1)*VIEWS;
        }
    }
    REQUIRE(rows==216 && frames==17064 && day==12);
    fprintf(out,"POINTS holdout=%d base=%u rows=%u frames=%u day=%u\n",
            POINT_HOLDOUT,POINT_START,rows,frames,day);
}
