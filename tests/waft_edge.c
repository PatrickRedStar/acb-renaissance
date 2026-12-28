/* Included by waft_edge.py inside an isolated copy of tests/atmos.c.
   The moving foreground strip covers only a 32x32 square around the source.
   Outside that square depth is constant, so a change in the stationary plume
   measures emitter visibility alone. Also report the full-image RGB step. */
#include "control.h"
enum { EDGE=16, START=-13, STOP=13, ANGLES=32 };
#ifdef EDGE_HOLDOUT
#define EDGE_PHASE 51500u
#define EDGE_OFFSET .5
#else
#define EDGE_PHASE 37000u
#define EDGE_OFFSET 0.
#endif
static IDirect3DPixelShader9 *programs[2];
static DWORD prior[2][H][W];
static int variant=-1;
static unsigned char stream[74*3*24];
static float constants[8];
static UINT nstream;
static void check_stream(UINT count,const void *v,UINT stride) {
    if(variant<0) return; /* initial seven controls */
    UINT n=count*3*stride;
    REQUIRE(n<=sizeof(stream) && !draws);
    if(!variant) { nstream=n; memcpy(stream,v,n); }
    else REQUIRE(n==nstream && !memcmp(stream,v,n));
}

typedef struct { unsigned rgb,peak,whole,channel,ge4,ge8,ge16; } Delta;
static void raise_max(unsigned *peak,unsigned val) { if(val>*peak) *peak=val; }

static void capture(int frame,int angle,Delta *m) {
    /* The only difference between the two runs is the PS binary. */
    ltR->r[wfPS]=programs[variant];
    ++frameNo;
    cmF=aoF=aoZf=hsF=lsF=frameNo;
    draws=0;
    double theta=(angle+EDGE_OFFSET)*(6.283185307179586/ANGLES);
    double nx=cos(theta),ny=sin(theta);
    D3DRECT bars[2*EDGE];
    unsigned rows=0;
    unsigned char mask[2*EDGE][2*EDGE];
    for(int y=-EDGE;y<EDGE;y++) {
        int left=EDGE,right=-EDGE;
        for(int x=-EDGE;x<EDGE;x++) {
            int blocked=(x+.5)*nx+(y+.5)*ny<=frame+.00001;
            mask[y+EDGE][x+EDGE]=(unsigned char)blocked;
            if(blocked) {
                if(left>x) left=x;
                right=x+1;
            }
        }
        if(right>left) bars[rows++]=(D3DRECT){W/2+left,H/2+y,W/2+right,H/2+y+1};
    }
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,depth));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,bg,project(9),0));
    if(rows) OK(IDirect3DDevice9_Clear(d,rows,bars,D3DCLEAR_ZBUFFER,0,project(2),0));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    OK(IDirect3DDevice9_BeginScene(d));
    REQUIRE(!wfLight(d,target,1));
    OK(IDirect3DDevice9_EndScene(d));
    REQUIRE(draws==1 && wfCount==1 && wfLast[0].fire==nhs);
    float values[8];
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,4,values,2));
    if(!variant) memcpy(constants,values,sizeof(values));
    else REQUIRE(!memcmp(constants,values,sizeof(values)));
    D3DLOCKED_RECT lock;
    OK(IDirect3DDevice9_GetRenderTargetData(d,target,copy));
    OK(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY));
    unsigned rgb=0,step=0,whole=0;
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        int local=x>=W/2-EDGE && x<W/2+EDGE && y>=H/2-EDGE && y<H/2+EDGE;
        DWORD p=((DWORD*)((BYTE*)lock.pBits+lock.Pitch*y))[x];
        DWORD last=prior[variant][y][x];
        prior[variant][y][x]=p;
        if(!variant) reference[y][x]=p;
        else if(frame==START || frame==STOP) REQUIRE(p==reference[y][x]);
        REQUIRE((p>>24)==(bg>>24));
        if(frame==STOP || (local && mask[y-H/2+EDGE][x-W/2+EDGE])) REQUIRE(p==bg);
        if(p==bg && (last==bg || frame==START)) continue;
        for(int b=0;b<24;b+=8) {
            int value=(int)((p>>b)&255),base=(int)((bg>>b)&255);
            REQUIRE(value>=base);
            if(!local) rgb+=(unsigned)(value-base);
            if(frame!=START) {
                unsigned diff=(unsigned)abs(value-(int)((last>>b)&255));
                whole+=diff;
                if(!local) {
                    step+=diff;
                    raise_max(&m->channel,diff);
                    m->ge4+=diff>=4;
                    m->ge8+=diff>=8;
                    m->ge16+=diff>=16;
                }
            }
        }
    }
    OK(IDirect3DSurface9_UnlockRect(copy));
    if(frame==START) REQUIRE(rgb>100);
    raise_max(&m->peak,step);
    raise_max(&m->whole,whole);
    m->rgb=rgb;
}

static int sweep(int fire,int moving,int distance) {
    nhs=fire; nls=!fire;
    Hs[0]=(Hal){0,0,(float)distance,.34f};
    Ls[0]=(Lmp){{0,(float)distance,0,24},{1,.67f,.36f,.25f},0};
    unsigned worst[2]={0},total[2]={0},whole[2]={0},spike[2]={0};
    int wins=0,main_wins=0;
    unsigned ge4[2]={0},ge8[2]={0},ge16[2]={0};
    for(int angle=0;angle<ANGLES;angle++) {
        Delta m[2]={{0}};
        for(int i=START;i<=STOP;i++) {
            sim_ms=EDGE_PHASE+(moving?(unsigned)((i-START)*1000+30)/60:0u);
            for(variant=0;variant<2;variant++) {
                unsigned previous=m[variant].rgb;
                capture(i,angle,&m[variant]);
                if(i!=START && !moving) REQUIRE(m[variant].rgb<=previous);
            }
        }
        for(int k=0;k<2;k++) {
            REQUIRE(m[k].peak>0 && !m[k].rgb);
            raise_max(&worst[k],m[k].peak);
            raise_max(&whole[k],m[k].whole);
            raise_max(&spike[k],m[k].channel);
            total[k]+=m[k].peak;
            ge4[k]+=m[k].ge4;
            ge8[k]+=m[k].ge8;
            ge16[k]+=m[k].ge16;
        }
        int better=m[1].peak<m[0].peak;
        wins+=better;
        if(!(angle%4)) main_wins+=better;
        fprintf(out,"ANGLE fire=%d motion=%d deg=%.2f outer=%u,%u whole=%u,%u channel=%u,%u\n",
            fire,moving,(angle+EDGE_OFFSET)*(360./ANGLES),m[0].peak,m[1].peak,
            m[0].whole,m[1].whole,m[0].channel,m[1].channel);
    }
    fprintf(out,"EDGE fire=%d motion=%d frames=%d wins=%d/%d main=%d/8 "
        "peak=%u,%u mean=%.2f,%.2f whole=%u,%u channel=%u,%u blocked=0\n",
        fire,moving,(STOP-START+1)*ANGLES*2,wins,ANGLES,main_wins,
        worst[0],worst[1],(double)total[0]/ANGLES,(double)total[1]/ANGLES,
        whole[0],whole[1],spike[0],spike[1]);
    fprintf(out,"TAIL distance=%d ge4=%u,%u ge8=%u,%u ge16=%u,%u\n",distance,
            ge4[0],ge4[1],ge8[0],ge8[1],ge16[0],ge16[1]);
    return worst[1]<worst[0] && total[1]<total[0] && main_wins==8;
}

static void edges(void) {
    phase="edge";
    programs[1]=ltR->r[wfPS];
    OK(IDirect3DDevice9_CreatePixelShader(d,OldPixelCode,&programs[0]));
    int pass=1;
    for(int distance=4;distance<=8;distance+=4)
        for(int fire=0;fire<2;fire++) for(int moving=0;moving<2;moving++)
            pass &= sweep(fire,moving,distance);
    ltR->r[wfPS]=programs[1];
    IDirect3DPixelShader9_Release(programs[0]);
    REQUIRE(pass);
}
