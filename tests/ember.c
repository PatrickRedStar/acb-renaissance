/* Test-only scene. All actual particle draws go through wfLight. A and B
   receive the same receiver pixels, INTZ, source, timestamp and camera.
   Save a fixed 320 by 180 region at native pixel density in both modes. */
#include <stdint.h>
enum { EW=320, EH=180, N=EW*EH, CAP=145 };
typedef IDirect3DTexture9 Texture;
typedef IDirect3DSurface9 Surface;
static Surface *screen,*baseFrame,*small,*readable,*background;
static Texture *intz,*maps[3][2];
static IDirect3DVertexShader9 *wallVS;
static IDirect3DPixelShader9 *wallPS;
static FILE *record,*gallery;
static LARGE_INTEGER clockRate;
static RECT box;
static int corner,centreY;
static DWORD film[3][3][N];

static float lightConst[8];
static WfVertex original[wfQuads*6];
static unsigned nOriginal;
static double elapsed[2][CAP];
static const char *namesHD[3][2]={{"0ee03349.tex","37b3f468.tex"},
    {"09b78fe1.tex","53d5ce92.tex"},{"570fea68.tex","f7b6c587.tex"}};

static Texture *material(int family,int index) {
    FILE *f=fopen(namesHD[family][index],"rb");
    DWORD h[5];
    REQUIRE(f && fread(h,sizeof h,1,f)==1 && h[0]==0x31304448 && h[1]==2048 &&
            h[2]==2048 && (h[3]==D3DFMT_DXT5 || h[3]==D3DFMT_DXT1) && h[4]==12);
    Texture *tex=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,h[1],h[2],h[4],0,h[3],D3DPOOL_MANAGED,&tex,NULL));
    for(unsigned i=0;i<12;i++){
        unsigned blocks=((2048>>i)+3)/4, pitch=blocks*(h[3]==D3DFMT_DXT1 ? 8:16);
        D3DLOCKED_RECT r;
        OK(IDirect3DTexture9_LockRect(tex,i,&r,NULL,0));
        REQUIRE(r.Pitch>=(int)pitch && r.pBits);
        for(unsigned j=0;j<blocks;j++) REQUIRE(fread((BYTE*)r.pBits+j*r.Pitch,1,pitch,f)==pitch);
        OK(IDirect3DTexture9_UnlockRect(tex,i));
    }
    REQUIRE(fgetc(f)==EOF && !fclose(f));
    return tex;
}
static void programme(void) {
    DWORD code[2048];
    for(int i=0;i<2;i++){
        FILE *f=fopen(i?"wall.ps":"wall.vs","rb");
        REQUIRE(f);
        unsigned size=fread(code,4,2048,f);
        REQUIRE(size>2 && size<2048 && code[size-1]==65535 && !fclose(f));
        if(i) OK(IDirect3DDevice9_CreatePixelShader(d,code,&wallPS));
        else OK(IDirect3DDevice9_CreateVertexShader(d,code,&wallVS));
    }
}

static void resolution(int scale) {
    aoW=W*scale;aoH=H*scale;
    aoT[2]=1.f/aoW;aoT[3]=1.f/aoH;
    OK(IDirect3DDevice9_CreateTexture(d,aoW,aoH,1,D3DUSAGE_DEPTHSTENCIL,
        (D3DFORMAT)MAKEFOURCC('I','N','T','Z'),D3DPOOL_DEFAULT,&intz,NULL));
    aoR->r[aZ]=intz;
    OK(IDirect3DTexture9_GetSurfaceLevel(intz,0,&screen));
    OK(IDirect3DDevice9_CreateRenderTarget(d,aoW,aoH,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&baseFrame,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,0,baseFrame));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,screen));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,bg,project(4.67f),0));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,1,aoT,1));
}
static void drop(void) {
    OK(IDirect3DDevice9_SetRenderTarget(d,0,target));
    IDirect3DSurface9_Release(baseFrame);
    IDirect3DSurface9_Release(screen);
    IDirect3DTexture9_Release(intz);
}

static void plane(int family,int front) {
    /* Quad UV values run from zero to one over the exact readback. */
    float units=(front ? 2.f:4.67f)*.9f/aoH;
    float wall[8]={EW*units,-EH*units,cmE[0],centreY*units,
                   family!=2,log2f(2048.f*.34f*units),front,nhs?.9f:.72f};
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,2,wall,2));
    for(int i=0;i<2;i++){
        OK(IDirect3DDevice9_SetTexture(d,i,(IDirect3DBaseTexture9*)maps[family][i]));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
    WfVertex v[4];
    for(int i=0;i<4;i++){
        float x=(i&1)?1:-1,y=(i&2)?-1:1;
        v[i]=(WfVertex){x-1.f/EW,y+1.f/EH,0,1,(i&1)!=0,(i&2)!=0};
    }
    OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,v,sizeof(*v)));
}

static void receiver(int family,int fire,float eye,int blocked) {
    centreY=(int)(aoH*(fire?.042f:-.014f));
    box.left=(int)aoW/2-EW/2;box.top=(int)aoH/2-EH/2-centreY;
    box.right=box.left+EW;box.bottom=box.top+EH;
    cmE[0]=eye;cmW[3]=-1.25f*eye;
    Hs[0]=(Hal){-eye,0,4,.34f};
    Ls[0]=(Lmp){{0,4,0,24},{1,.67f,.36f,.25f},.12f};
    nhs=fire;nls=!fire;
    /* Edge of a fixed vertical timber at 2 m. The whole INTZ plane, including
       samples outside the selected colour crop, is updated every time. */
    corner=blocked==2?(int)aoW:blocked?(int)floorf(aoW*.5f-eye*aoH/1.8f+.5f):0;
    D3DRECT panel={0,0,corner,(int)aoH};
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,screen));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_ZBUFFER,0,project(4.67f),0));
    if(corner) OK(IDirect3DDevice9_Clear(d,1,&panel,D3DCLEAR_ZBUFFER,0,project(2),0));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    D3DVIEWPORT9 vp={box.left,box.top,EW,EH,0,1};
    OK(IDirect3DDevice9_SetViewport(d,&vp));
    OK(IDirect3DDevice9_SetVertexShader(d,wallVS));
    OK(IDirect3DDevice9_SetPixelShader(d,wallPS));
    OK(IDirect3DDevice9_BeginScene(d));
    plane(family,0);
    if(corner>box.left){
        RECT crop=box;
        if(corner<box.right)crop.right=corner;
        OK(IDirect3DDevice9_SetScissorRect(d,&crop));
        OK(IDirect3DDevice9_SetRenderState(d,D3DRS_SCISSORTESTENABLE,TRUE));
        plane(1,1);
        OK(IDirect3DDevice9_SetRenderState(d,D3DRS_SCISSORTESTENABLE,FALSE));
    }
    OK(IDirect3DDevice9_EndScene(d));
    for(int j=0;j<2;j++){
        OK(IDirect3DDevice9_SetTexture(d,j,NULL));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_MIPFILTER,D3DTEXF_NONE));
    }
    OK(IDirect3DDevice9_SetVertexShader(d,NULL));
    OK(IDirect3DDevice9_SetPixelShader(d,NULL));
    D3DVIEWPORT9 full={0,0,aoW,aoH,0,1};
    OK(IDirect3DDevice9_SetViewport(d,&full));
}

static void grabFrame(DWORD *dest) {
    OK(IDirect3DDevice9_StretchRect(d,baseFrame,&box,small,NULL,D3DTEXF_NONE));
    OK(IDirect3DDevice9_GetRenderTargetData(d,small,readable));
    D3DLOCKED_RECT r;
    OK(IDirect3DSurface9_LockRect(readable,&r,NULL,D3DLOCK_READONLY));
    REQUIRE(r.Pitch>=4*EW);
    for(int i=0;i<EH;i++) memcpy(dest+i*EW,(BYTE*)r.pBits+r.Pitch*i,EW*4);
    OK(IDirect3DSurface9_UnlockRect(readable));
}
/* Maintain two independent, otherwise identical histories in one process. */
typedef struct {
    unsigned stamp,clock,age[wfMax];
    int count;
    float eye[3],forward[3];
    WfSource last[wfMax];
} Snapshot;
static Snapshot snapshots[2];
static void restore(int k) {
    Snapshot *s=snapshots+k;
    wfCount=s->count;wfStamp=s->stamp;wfClock=s->clock;
    memcpy(wfAge,s->age,sizeof wfAge);memcpy(wfLast,s->last,sizeof wfLast);
    memcpy(wfForward,s->forward,sizeof wfForward);memcpy(wfEye,s->eye,sizeof wfEye);
}
static void saveState(int k) {
    Snapshot *s=snapshots+k;
    s->count=wfCount;s->stamp=wfStamp;s->clock=wfClock;
    memcpy(s->age,wfAge,sizeof wfAge);memcpy(s->last,wfLast,sizeof wfLast);
    memcpy(s->forward,wfForward,sizeof wfForward);memcpy(s->eye,wfEye,sizeof wfEye);
}
static void check_stream(UINT count,const void *v,UINT stride) {
    if(!checking)return;
    REQUIRE(stride==24 && count>0 && count<=74);
    if(!sweep_enabled) {
        nOriginal=count*3;
        memcpy(original,v,nOriginal*stride);
    } else {
        REQUIRE(count*3==nOriginal && !memcmp(original,rawQuads,nOriginal*stride));
        WfVertex *q=(WfVertex*)v;
        for(unsigned j=0;j<nOriginal;j++){
            REQUIRE(q[j].z==original[j].z && q[j].u==original[j].u && q[j].v==original[j].v);
            REQUIRE(q[j].power*original[j].power>0 && wfAbs(q[j].power)<=wfAbs(original[j].power));
            if(sweepIds[j/6]<wfHaze) REQUIRE(!memcmp(q+j,original+j,sizeof(*q)));
        }
    }
}

static void overlay(int i,DWORD *dest,int k,int night,int stale) {
    sweep_enabled=k; draws=0;
    restore(k);
    aoZf=stale?0:frameNo;
    LARGE_INTEGER a,b;
    OK(IDirect3DDevice9_BeginScene(d));
    REQUIRE(QueryPerformanceCounter(&a));
    REQUIRE(!wfLight(d,baseFrame,(float)night));
    REQUIRE(QueryPerformanceCounter(&b));
    elapsed[k][i]=(double)(b.QuadPart-a.QuadPart)*1e6/clockRate.QuadPart;
    OK(IDirect3DDevice9_EndScene(d));
    saveState(k);
    REQUIRE(draws==(unsigned)(night && !stale) && (int)draws==wfCount);
    DWORD state;
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ALPHABLENDENABLE,&state));
    REQUIRE(!state);
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_COLORWRITEENABLE,&state));
    REQUIRE(state==15);
    if(draws){
        float c[8];
        OK(IDirect3DDevice9_GetPixelShaderConstantF(d,4,c,2));
        if(!k)memcpy(lightConst,c,sizeof c);
        else REQUIRE(!memcmp(lightConst,c,sizeof c));
    }
    grabFrame(dest);
}

typedef struct {
    uint64_t rgb,energy;
    unsigned peak,hot,clipped,pixels,step8,step16,aba8,aba16,new16,gone16,net8,net16;
} Measure;
static unsigned channel(DWORD a,int j){return (a>>(8*j))&255;}
static int bounce(int a,int b,int c){
    int u=abs(a-b),v=abs(c-b);
    return abs(a-c)<=2 ? (u<v?u:v):0;
}
static void recordFrame(int i,Measure *m,int blocked){
    const DWORD *base=film[0][i%3],*old=film[0][(i+2)%3],*first=film[0][(i+1)%3];
    unsigned sum[3]={0};
    for(int p=0;p<N;p++){
        int bgEvent=0;
        for(int k=0;k<3;k++){
            DWORD a=film[k][(i+1)%3][p],b=film[k][(i+2)%3][p],c=film[k][i%3][p];
            REQUIRE((c>>24)==(base[p]>>24) && (base[p]>>24)==163);
            if(box.left+p%EW<corner || blocked==2) REQUIRE(c==base[p]);
            if(!k && i<2)continue;
            Measure *m0=m+k;
            int step=0,event=0,net=0,dy=0;
            if(k && c==base[p] && (!i || b==old[p]) && (i<2 || a==first[p])){
                m0->aba8+=bgEvent>=8;
                m0->aba16+=bgEvent>=16;
                continue;
            }
            for(int j=0;j<3;j++){
                int x=channel(a,j),y=channel(b,j),z=channel(c,j);
                int added=z-(int)channel(base[p],j);
                REQUIRE(added>=0);
                if(k){
                    m0->rgb+=added;
                    dy+=added*(j==2?54:j==1?183:19);
                    m0->clipped+=added>0 && z==255;
                    if((unsigned)added>m0->hot)m0->hot=added;
                    if(i){
                        int change=abs(added-y+(int)channel(old[p],j));
                        if(change>step)step=change;
                    }
                    if(i>=2){
                        int v=bounce(x-(int)channel(first[p],j),y-(int)channel(old[p],j),added);
                        if(v>net)net=v;
                    }
                }
                if(i>=2){
                    int v=bounce(x,y,z);
                    if(v>event)event=v;
                }
            }
            if(!k)bgEvent=event;
            sum[k]+=(dy+128)>>8;
            m0->pixels+=c!=base[p];
            m0->step8+=step>=8;m0->step16+=step>=16;
            m0->net8+=net>=8;m0->net16+=net>=16;
            m0->aba8+=event>=8;m0->aba16+=event>=16;
            m0->new16+=event>=16 && bgEvent<16;
            m0->gone16+=event<16 && bgEvent>=16;
        }
    }
    for(int k=1;k<=2;k++){
        if(sum[k]>m[k].peak)m[k].peak=sum[k];
        m[k].energy+=sum[k];
    }
}
static void printSeries(const Measure *m,int n,int k){
    fprintf(record,"{\"aba8\":%u,\"aba16\":%u",m->aba8,m->aba16);
    if(k){
        fprintf(record,",\"rgb\":%llu,\"energy\":%llu,\"peak\":%u,\"hot\":%u,\"clipped\":%u,"
          "\"pixels\":%u,\"step8\":%u,\"step16\":%u,\"new16\":%u,\"gone16\":%u,"
          "\"net8\":%u,\"net16\":%u,\"cpu_us\":[",m->rgb,m->energy,m->peak,m->hot,m->clipped,
          m->pixels,m->step8,m->step16,m->new16,m->gone16,m->net8,m->net16);
        for(int j=0;j<n;j++)fprintf(record,"%s%.2f",j?",":"",elapsed[k-1][j]);
        fputc(']',record);
    }
    fputc('}',record);
}

static void frame(int family,int fire,float eye,int blocked,int i,int night,int stale) {
    if(!background) OK(IDirect3DDevice9_CreateRenderTarget(d,EW,EH,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&background,NULL));
    ++frameNo;
    cmF=aoF=aoZf=hsF=lsF=frameNo;
    receiver(family,fire,eye,blocked);
    OK(IDirect3DDevice9_StretchRect(d,baseFrame,&box,background,NULL,D3DTEXF_NONE));
    grabFrame(film[0][i%3]);
    overlay(i,film[1][i%3],0,night,stale);
    OK(IDirect3DDevice9_StretchRect(d,background,NULL,baseFrame,&box,D3DTEXF_NONE));
    overlay(i,film[2][i%3],1,night,stale);
    REQUIRE(!memcmp(snapshots,snapshots+1,sizeof snapshots[0]));
    if(!night || stale || blocked==2)
        for(int k=1;k<=2;k++) REQUIRE(!memcmp(film[0][i%3],film[k][i%3],4*N));
}

static void sequence(int family,int fire,int hz,int blocked,int repeat,int reverse) {
    Measure m[3]={{0}};
    memset(snapshots,0,sizeof snapshots);
    changedQuads=0;
    phase=blocked?"corner":"open";
    int n=hz+1;
    unsigned start=reverse?(fire?130729:18234):(fire?39380:80520);
    static DWORD key[3][N];
    for(int i=0;i<n;i++){
        sim_ms=start+(i*1000+hz/2)/hz;
        float eye=(i/(float)hz-.5f)*(blocked?.60f:-.36f)*(reverse?-1.f:1.f);
        frame(family,fire,eye,blocked,i,1,0);
        if(!i) REQUIRE(!memcmp(film[1][0],film[2][0],4*N));
        recordFrame(i,m,blocked);
        if(!reverse && aoW==2560 && fire && hz==30 && !blocked){
            if(i%5==0 && !repeat){
                for(int k=0;k<3;k++)REQUIRE(fwrite(film[k][i%3],4,N,gallery)==N);
            }
            if(i==17)for(int k=0;k<3;k++){
                if(repeat) REQUIRE(!memcmp(key[k],film[k][i%3],4*N));
                else memcpy(key[k],film[k][i%3],4*N);
            }
        }
    }
    REQUIRE(m[1].rgb && m[2].rgb);
    if(repeat)return;
    fprintf(record,"{\"family\":%d,\"reverse\":%d,\"fire\":%d,\"hz\":%d,\"panel\":%d,\"width\":%u,"
           "\"changed\":%u,\"frames\":%d,\"modes\":[",family+1,reverse,fire,hz,blocked,aoW,changedQuads,n);
    for(int k=0;k<3;k++){
        if(k)fputc(',',record);
        printSeries(m+k,n,k);
    }
    fputs("]}\n",record);
    fflush(record);
}

/* Timestamp batches are strictly bench-only. No readbacks or waits inside
   the measured batch. Each group uses a fresh source and alternating order. */
static void readClock(IDirect3DQuery9 *q,void *data,UINT size){
    DWORD begin=GetTickCount();
    HRESULT hr;
    while((hr=IDirect3DQuery9_GetData(q,data,size,D3DGETDATA_FLUSH))==S_FALSE){
        REQUIRE(GetTickCount()-begin<4000);
        Sleep(1);
    }
    REQUIRE(hr==S_OK);
}
static void timing(FILE *cost) {
    IDirect3DQuery9 *mark[4]={0};
    D3DQUERYTYPE types[]={D3DQUERYTYPE_TIMESTAMPDISJOINT,D3DQUERYTYPE_TIMESTAMPFREQ,
                          D3DQUERYTYPE_TIMESTAMP,D3DQUERYTYPE_TIMESTAMP};
    for(int q=0;q<4;q++)OK(IDirect3DDevice9_CreateQuery(d,types[q],mark+q));
    checking=0;
    phase="timestamps";
    for(int batch=0;batch<18;batch++)for(int s=0;s<2;s++){
        int k=s^(batch&1);
        sweep_enabled=k;
        receiver(0,1,0,0);
        wfCount=0;draws=0;
        OK(IDirect3DDevice9_BeginScene(d));
        OK(IDirect3DQuery9_Issue(mark[0],D3DISSUE_BEGIN));
        OK(IDirect3DQuery9_Issue(mark[1],D3DISSUE_END));
        OK(IDirect3DQuery9_Issue(mark[2],D3DISSUE_END));
        LARGE_INTEGER a,b;
        REQUIRE(QueryPerformanceCounter(&a));
        for(int i=0;i<32;i++){
            ++frameNo;
            cmF=aoF=aoZf=hsF=lsF=frameNo;
            cmE[0]=-.18f+i*.012f;cmW[3]=-1.25f*cmE[0];Hs[0].x=-cmE[0];
            sim_ms=49005u+(i*1000u+15u)/30u;
            REQUIRE(!wfLight(d,baseFrame,1));
        }
        REQUIRE(QueryPerformanceCounter(&b));
        OK(IDirect3DQuery9_Issue(mark[3],D3DISSUE_END));
        OK(IDirect3DQuery9_Issue(mark[0],D3DISSUE_END));
        OK(IDirect3DDevice9_EndScene(d));
        BOOL lost;
        UINT64 val[3];
        readClock(mark[0],&lost,sizeof lost);
        for(int i=0;i<3;i++)readClock(mark[i+1],&val[i],sizeof(UINT64));
        REQUIRE(draws==32 && !lost && val[0] && val[2]>val[1]);
        fprintf(cost,"%u,%d,%d,%.5f,%.5f\n",aoW,batch,k,
            (b.QuadPart-a.QuadPart)*1.e6/clockRate.QuadPart/32.,(val[2]-val[1])*1.e6/val[0]/32.);
    }
    for(int q=0;q<4;q++)IDirect3DQuery9_Release(mark[q]);
    checking=1;
}

static void runEmber(void) {
    FILE *cost=fopen("cost.csv","wb");
    REQUIRE(cost);
    checking=1;
    record=fopen("ember.jsonl","wb");gallery=fopen("ember.bgra","wb");
    REQUIRE(record && gallery && QueryPerformanceFrequency(&clockRate));
    programme();
    for(int j=0;j<3;j++)for(int k=0;k<2;k++)maps[j][k]=material(j,k);
    OK(IDirect3DDevice9_CreateRenderTarget(d,EW,EH,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&small,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,EW,EH,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readable,NULL));
    for(int scale=1;scale<=4;scale*=4){
        resolution(scale);
        for(int f=0;f<3;f++){
            fprintf(out,"resolution %u family %d\n",aoW,f+1);
            phase="controls";
            frame(f,1,0,2,0,1,0);
            frame(f,1,0,0,0,0,0);
            frame(f,1,0,0,0,1,1);
            int rates[]={30,60,144};
            for(int r=0;r<3;r++)for(int fire=0;fire<2;fire++)for(int wall=0;wall<2;wall++)
                for(int back=0;back<2;back++)sequence(f,fire,rates[r],wall,0,back);
            if(scale==4)sequence(f,1,30,0,1,0);
        }
        timing(cost);
        drop();
    }
    IDirect3DPixelShader9_Release(wallPS);
    IDirect3DVertexShader9_Release(wallVS);
    IDirect3DSurface9_Release(background);
    IDirect3DSurface9_Release(small);
    IDirect3DSurface9_Release(readable);
    for(int j=0;j<3;j++)for(int k=0;k<2;k++)IDirect3DTexture9_Release(maps[j][k]);
    REQUIRE(!fclose(record) && !fclose(gallery) && !fclose(cost));
}
