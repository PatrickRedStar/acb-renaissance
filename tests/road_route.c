/* Replay packed native input versus known CPU expansion and the incremental
   adapter on a real D3D9 device. No callbacks into a game or live renderer. */
#define main unused_road_main
#include "road_gpu.c"
#undef main
static int frameNo,fault;
static void Log(const char *fmt,...){(void)fmt;}
#include "../next/paving/rp_observe.h"
#define RP_ROAD_BIND_FAULT(step) (fault==(step))
#include "../next/paving/rp_road_device.h"

static IDirect3DPixelShader9 *wide;
static IDirect3DTexture9 *white;
static IDirect3DSurface9 *second,*copy;
static RpRoadCache cache;
static RpRoadRequest req;
static int emits,negative,checks,interrupted,failed,completed;
static DWORD auxImage[Pixels],reference[Pixels],refAux[Pixels],saved[Pixels],savedAux[Pixels];
static LARGE_INTEGER clockRate;
static double elapsed,hit[512];
static unsigned hits;
static const DWORD families[3][4]={
    {0x672b6a85,0xec862f5e,0x55b92664,0x329d5179},
    {0x672b6a85,0xa4ab8819,0x55b92664,0x25beef0d},
    {0x672b6a85,0x58cfcca4,0x55b92664,0xa81d52d0}};
static const UINT lightSlots[]={6,12,14,15};

static void pixel(UINT reg,float x,float y,float z,float w){
    float value[4]={x,y,z,w};
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,reg,value,1));
}
static void vert(UINT reg,float x,float y,float z,float w){
    float value[4]={x,y,z,w};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,reg,value,1));
}
static void openRoute(void){
    setup();
    REQUIRE(QueryPerformanceFrequency(&clockRate) && clockRate.QuadPart>0);
    wide=filmShader("wide.ps");
    OK(IDirect3DDevice9_SetPixelShader(d,wide));
    REQUIRE(rpRoadWide(d));
    OK(IDirect3DDevice9_CreateRenderTarget(d,FW,FH,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,
                                          0,FALSE,&second,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,FW,FH,D3DFMT_A8R8G8B8,
                                                    D3DPOOL_SYSTEMMEM,&copy,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(d,1,second));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,D3DCMP_LESSEQUAL));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE1,15));
    /* Constant auxiliary maps isolate the original two-material programme
       without reconstructing the game's shadow maps, fog or time of day. */
    OK(IDirect3DDevice9_CreateTexture(d,2,2,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&white,NULL));
    D3DLOCKED_RECT lock;
    OK(IDirect3DTexture9_LockRect(white,0,&lock,NULL,0));
    for(int y=0;y<2;y++) memset((BYTE*)lock.pBits+lock.Pitch*y,255,8);
    OK(IDirect3DTexture9_UnlockRect(white,0));
    for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,lightSlots[i],(IDirect3DBaseTexture9*)white));
    vert(18,0,0,0,-1);
    pixel(17,0,0,0,0);
    pixel(52,-.72f,.42f,-.55f,0);pixel(53,1.14f,1.08f,1,0);
    pixel(74,0,1,0,0);pixel(86,2,2,0,0);pixel(89,0,50,0,0);
    for(int i=24;i<=29;i++) pixel(i,.39f,.42f,.48f,1);
    pixel(131,.73f,.73f,.73f,1);pixel(132,.73f,.73f,.73f,1);
    pixel(216,1,1,1,1);
}
static void pose(int path,float t){
    float angle=path==0?52+20*t:path==1?65:path==2?69-21*t:57;
    float s=sinf(.01745329252f*angle),co=cosf(.01745329252f*angle);
    float x=path==0?0:path==1?.24f*(t-.5f):path==2?.09f:.18f*(.5f-t);
    float dist=path>=2?2.95f:3.45f;
    if(path>=2) pixel(52,.78f,-.35f,-.52f,0);
    else pixel(52,-.72f,.42f,-.55f,0);
    float view[16]={1.69f,0,0,-1.69f*x, 0,3*co,-3*s,0,
                    0,.96f*s,.96f*co,.96f*dist-1.6f, 0,s,co,dist};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    vert(12,x,-s*dist,-co*dist,1);
    pixel(12,x,-s*dist,-co*dist,1);
}
static void attach(int kind){
    Chart *c=charts+kind;
    OK(IDirect3DDevice9_SetVertexDeclaration(d,c->layout));
    OK(IDirect3DDevice9_SetStreamSource(d,0,c->v,0,c->stride));
    OK(IDirect3DDevice9_SetStreamSource(d,1,c->aux,0,c->aux?4:0));
    OK(IDirect3DDevice9_SetIndices(d,c->i));
}
static void prepare(void){
    native();
    tex[0]=loadMap("672b6a85.tex");tex[1]=loadMap(names[family][0]);
    tex[2]=loadMap("55b92664.tex");tex[3]=loadMap(names[family][1]);
    memset(&req,0,sizeof req);
    for(int i=0;i<4;i++){
        req.keys[i]=families[family][i];
        req.expected[i]=(IDirect3DBaseTexture9*)tex[i];
        OK(IDirect3DDevice9_SetTexture(d,i,req.expected[i]));
    }
    req.height=map;req.primitive=D3DPT_TRIANGLELIST;
    req.vertices=src.count;req.faces=src.faces;
    const float *u=scales[family];
    vert(100,u[0],u[1],0,0);
    pixel(128,u[2],u[3],0,0);
    pixel(129,gain[family],0,0,0);
    pixel(130,bias[family],0,0,0);
    /* Independent reference, from the synthetic chart before packing. */
    REQUIRE(rpRoadPlan(&src,&road,u[0],u[1],gain[family],bias[family]));
    REQUIRE(build(.012f)>0);
    static const D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,24,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_NORMAL,0},
        {0,40,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_TANGENT,0},
        {0,56,D3DDECLTYPE_FLOAT1,0,D3DDECLUSAGE_TEXCOORD,4},
        {0,60,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    upload(Crown,el,expanded,sizeof(*expanded),road.mesh.vertices,indices,road.mesh.indices/3);
    attach(Native);pose(0,.5f);
    hits=emits=checks=negative=interrupted=failed=completed=0;
}

typedef struct {
    IDirect3DVertexBuffer9 *v[2];
    IDirect3DIndexBuffer9 *i;
    IDirect3DVertexDeclaration9 *layout;
    IDirect3DVertexShader9 *vprog;
    IDirect3DPixelShader9 *pprog;
    IDirect3DBaseTexture9 *material[5];
    UINT offset[2],stride[2],freq[2];
    DWORD bias[4],z,func;
    float uv[4],parameters[12];
    BOOL deform;
    ULONG refs[11];
} State;
static void snapshot(State *s){
    memset(s,0,sizeof *s);
    for(int i=0;i<2;i++){
        OK(IDirect3DDevice9_GetStreamSource(d,i,s->v+i,s->offset+i,s->stride+i));
        if(s->v[i]) s->refs[i]=IDirect3DVertexBuffer9_Release(s->v[i]);
        OK(IDirect3DDevice9_GetStreamSourceFreq(d,i,s->freq+i));
    }
    OK(IDirect3DDevice9_GetIndices(d,&s->i));
    if(s->i) s->refs[2]=IDirect3DIndexBuffer9_Release(s->i);
    OK(IDirect3DDevice9_GetVertexDeclaration(d,&s->layout));
    if(s->layout) s->refs[3]=IDirect3DVertexDeclaration9_Release(s->layout);
    OK(IDirect3DDevice9_GetVertexShader(d,&s->vprog));
    if(s->vprog) s->refs[4]=IDirect3DVertexShader9_Release(s->vprog);
    OK(IDirect3DDevice9_GetPixelShader(d,&s->pprog));
    if(s->pprog) s->refs[5]=IDirect3DPixelShader9_Release(s->pprog);
    for(int i=0;i<5;i++){
        OK(IDirect3DDevice9_GetTexture(d,i==4?7:i,s->material+i));
        if(s->material[i]) s->refs[6+i]=IDirect3DBaseTexture9_Release(s->material[i]);
        if(i<4) OK(IDirect3DDevice9_GetSamplerState(d,i,D3DSAMP_MIPMAPLODBIAS,s->bias+i));
    }
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZWRITEENABLE,&s->z));
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZFUNC,&s->func));
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,100,s->uv,1));
    OK(IDirect3DDevice9_GetVertexShaderConstantB(d,15,&s->deform,1));
    OK(IDirect3DDevice9_GetPixelShaderConstantF(d,128,s->parameters,3));
}
static HRESULT submit(Dev *device,UINT nv,UINT faces){
    emits++;
    REQUIRE(device==d && nv==(UINT)road.mesh.vertices && faces==(UINT)road.mesh.indices/3);
    REQUIRE(cache.input.count==src.count && cache.input.faces==src.faces &&
            !memcmp(cache.input.v,src.v,src.count*sizeof(*src.v)) &&
            !memcmp(cache.input.ix,src.ix,src.faces*6));
    if(fault==6) return E_ABORT;
    return IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,nv,0,faces);
}
static int route(int want,int fresh){
    if(fresh) req.frame++;
    State old,now;
    snapshot(&old);
    HRESULT hr=E_INVALIDARG;
    int submitted=-1,previous=emits;
    LARGE_INTEGER a,b;
    REQUIRE(QueryPerformanceCounter(&a));
    int status=rpRoadRoute(&cache,d,&req,submit,&submitted,&hr);
    REQUIRE(QueryPerformanceCounter(&b));
    elapsed=micros(a,b,clockRate);
    snapshot(&now);
    REQUIRE(!memcmp(&old,&now,sizeof now));
    REQUIRE(emits==previous+submitted && (submitted==0 || submitted==1));
    checks++;
    if(status!=want) fprintf(out,"route mismatch f=%u wanted=%d actual=%d done=%u hr=%08lx\n",
                              req.frame,want,status,cache.done,(DWORD)hr);
    REQUIRE(status==want);
    if(want==RR_DRAW){
        REQUIRE(submitted && hr==S_OK);
        if(hits<sizeof(hit)/sizeof(*hit)) hit[hits++]=elapsed;
    } else if(want==RR_ERROR) REQUIRE(FAILED(hr));
    else REQUIRE(!submitted && hr==S_FALSE);
    return submitted;
}

static void warm(int report){
    rpRoadReset(&cache);
    route(RR_WAIT,1);
    REQUIRE(!cache.vb && cache.current.nv==src.count);
    double planTime=elapsed;
    route(RR_WAIT,1);
    REQUIRE(cache.vb && cache.ib && cache.decl && !cache.done);
    double allocTime=elapsed;
    if(report) fprintf(record,"\"plan_us\":%.2f,\"allocation_us\":%.2f,\"slice_us\":[",planTime,allocTime);
    while(cache.done<src.faces){
        UINT n=cache.done;
        route(RR_WAIT,1);
        REQUIRE(cache.done>n && (cache.done-n)*road.mesh.vpf<=RP_ROAD_SLICE);
        if(report) fprintf(record,"%s%.2f",n?",":"",elapsed);
        n=cache.done;
        route(RR_WAIT,0);
        REQUIRE(cache.done==n);
    }
    REQUIRE(cache.raised);
    if(report) fprintf(record,"],\"slices\":%u,\"raised\":%u,",cache.slices,cache.raised);
    /* Also compare both actual D3D buffers before issuing any draws. */
    void *p=NULL;
    OK(IDirect3DVertexBuffer9_Lock(cache.vb,0,0,&p,D3DLOCK_READONLY));
    REQUIRE(!memcmp(p,expanded,road.mesh.vertices*sizeof(*expanded)));
    OK(IDirect3DVertexBuffer9_Unlock(cache.vb));
    OK(IDirect3DIndexBuffer9_Lock(cache.ib,0,0,&p,D3DLOCK_READONLY));
    REQUIRE(!memcmp(p,indices,road.mesh.indices*sizeof(*indices)));
    OK(IDirect3DIndexBuffer9_Unlock(cache.ib));
    completed++;
}

static void rejected(void){
    route(RR_SKIP,1);
    negative++;
}
static void guards(void){
    const float *u=scales[family];
    req.primitive=D3DPT_TRIANGLESTRIP;rejected();req.primitive=D3DPT_TRIANGLELIST;
    req.base=1;rejected();req.base=0;
    req.start=3;rejected();req.start=0;
    req.first=1;rejected();req.first=0;
    req.vertices--;rejected();req.vertices++;
    req.faces--;rejected();req.faces++;
    req.keys[1]^=1;rejected();req.keys[1]^=1;
    req.height=NULL;rejected();req.height=map;
    OK(IDirect3DDevice9_SetTexture(d,3,req.expected[0]));rejected();
    OK(IDirect3DDevice9_SetTexture(d,3,req.expected[3]));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));rejected();
    OK(IDirect3DDevice9_SetPixelShader(d,wide));
    BOOL deform=TRUE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&deform,1));rejected();
    deform=FALSE;OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&deform,1));
    vert(81,1,.5f,0,0);rejected();vert(81,1,0,0,0);
    vert(8,1.1f,0,0,0);rejected();vert(8,1,0,0,0);
    vert(3,0,0,1,-1);rejected();pose(0,.5f);
    vert(3,0,0,0,1);rejected();pose(0,.5f);
    pixel(12,0,0,30,1);rejected();pose(0,.5f);
    /* Projection and eye agree here. WIDE could still affect alpha. */
    pixel(12,0,0,-28,1);vert(3,0,0,1,28);rejected();pose(0,.5f);
    pixel(216,1,1,2,1);rejected();pixel(216,1,1,1,1);
    pixel(128,0,u[3],0,0);rejected();pixel(128,u[2],u[3],0,0);
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,FALSE));rejected();
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,TRUE));rejected();
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,FALSE));
    lod(-.25f);rejected();lod(0);
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPFILTER,D3DTEXF_POINT));rejected();
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    Chart *c=charts;
    OK(IDirect3DDevice9_SetStreamSource(d,0,c->v,4,c->stride));rejected();attach(Native);
    OK(IDirect3DDevice9_SetVertexDeclaration(d,charts[Crown].layout));rejected();attach(Native);
    IDirect3DVertexBuffer9 *bad=NULL;
    OK(IDirect3DDevice9_CreateVertexBuffer(d,c->stride*c->count,D3DUSAGE_WRITEONLY,0,
                                            D3DPOOL_MANAGED,&bad,NULL));
    OK(IDirect3DDevice9_SetStreamSource(d,0,bad,0,c->stride));rejected();attach(Native);
    REQUIRE(!IDirect3DVertexBuffer9_Release(bad));
    IDirect3DIndexBuffer9 *wrong=NULL;
    OK(IDirect3DDevice9_CreateIndexBuffer(d,c->faces*12,0,D3DFMT_INDEX32,D3DPOOL_MANAGED,&wrong,NULL));
    OK(IDirect3DDevice9_SetIndices(d,wrong));rejected();attach(Native);
    REQUIRE(!IDirect3DIndexBuffer9_Release(wrong));
    /* Invalid UV and layer constants must be refused even with a warm cache. */
    vert(100,0,u[1],0,0);rejected();vert(100,u[0],u[1],0,0);
    pixel(129,-1,0,0,0);rejected();pixel(129,gain[family],0,0,0);
    pixel(130,.4f,0,0,0);rejected();pixel(130,bias[family],0,0,0);
}
static void changeVertex(IDirect3DVertexBuffer9 *buffer,unsigned offset){
    void *p=NULL;
    OK(IDirect3DVertexBuffer9_Lock(buffer,offset,1,&p,0));
    *(BYTE*)p^=1;
    OK(IDirect3DVertexBuffer9_Unlock(buffer));
}
static void changeIndex(int invalid){
    void *p=NULL;
    OK(IDirect3DIndexBuffer9_Lock(charts[0].i,0,2,&p,0));
    *(SwU16*)p=invalid?(SwU16)src.count:src.ix[0];
    OK(IDirect3DIndexBuffer9_Unlock(charts[0].i));
}
static void restart(void){
    route(RR_WAIT,1);
    REQUIRE(cache.current.nv && !cache.vb && !cache.done);
    route(RR_WAIT,1);
    route(RR_WAIT,1);
    REQUIRE(cache.vb && cache.done && cache.done<src.faces);
    interrupted++;
}
static void invalidate(void){
    const float *u=scales[family];
    warm(0);
    /* Preserve input object identity while mutating actual bytes. */
    changeVertex(charts->v,15);
    route(RR_WAIT,1);
    REQUIRE(!cache.vb && !cache.done);
    changeVertex(charts->v,15);
    restart();
    IDirect3DVertexBuffer9 *ao=charts->aux?charts->aux:charts->v;
    unsigned off=charts->aux?2:24;
    changeVertex(ao,off);restart();
    changeVertex(ao,off);restart();
    vert(100,nextafterf(u[0],0),u[1],0,0);restart();
    vert(100,u[0],u[1],0,0);restart();
    pixel(130,nextafterf(bias[family],0),0,0,0);restart();
    pixel(130,bias[family],0,0,0);restart();
    pixel(128,-u[2],u[3],0,0);restart();
    pixel(128,u[2],u[3],0,0);restart();
    pixel(129,nextafterf(gain[family],0),0,0,0);restart();
    pixel(129,gain[family],0,0,0);restart();
    vert(81,.75f,.15f,0,0);restart();
    vert(81,1,0,0,0);restart();
    map[313]^=1;restart();map[313]^=1;restart();
    changeIndex(1);rejected();REQUIRE(!cache.current.nv && !cache.vb);
    changeIndex(0);
    rpRoadReset(&cache);
    REQUIRE(!cache.device && !cache.ib && !cache.vb && !cache.decl);
}
static void failures(void){
    for(int i=1;i<=6;i++){
        warm(0);
        fault=i;
        REQUIRE(route(RR_ERROR,1)==(i==6));
        REQUIRE(cache.poison);
        fault=0;
        REQUIRE(!route(RR_ERROR,1));
        failed++;
    }
    rpRoadReset(&cache);
}
static void render(int pass);
static void grab(void);
/* Validate the original fallback while building. Each frame has one
   attempted substitution. A duplicate attempt of the last pending frame
   was already tested by warm(). */
static void pending(void){
    rpRoadReset(&cache);
    pose(0,.5f);
    render(0);
    memcpy(saved,image,sizeof image);
    memcpy(savedAux,auxImage,sizeof auxImage);
    unsigned n=0;
    do {
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        route(RR_WAIT,1);
        OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,src.count,0,src.faces));
        OK(IDirect3DDevice9_EndScene(d));
        grab();
        REQUIRE(!memcmp(saved,image,sizeof image) && !memcmp(savedAux,auxImage,sizeof auxImage));
        n++;
        REQUIRE(n<=32);
    } while(cache.done!=src.faces);
    REQUIRE(n==cache.slices+2);
    fprintf(record,"\"fallback_frames\":%u,",n);
    rpRoadReset(&cache);
}

static void grab(void){
    filmGrab(image);
    OK(IDirect3DDevice9_GetRenderTargetData(d,second,copy));
    D3DLOCKED_RECT l;
    OK(IDirect3DSurface9_LockRect(copy,&l,NULL,D3DLOCK_READONLY));
    REQUIRE(l.pBits && l.Pitch>=(int)(FW*sizeof(DWORD)));
    for(unsigned y=0;y<FH;y++) memcpy(auxImage+y*FW,(BYTE*)l.pBits+y*l.Pitch,4*FW);
    OK(IDirect3DSurface9_UnlockRect(copy));
}
/* Pass 0 is native. Pass 1 uses the direct reference, pass 2 the adapter.
   No ambient change, clipping or time variation between these draws. */
static void render(int pass){
    Chart *c=charts+(pass==1?Crown:Native);
    attach(pass==1?Crown:Native);
    lod(pass==1?.125f:0);
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    if(pass==2) REQUIRE(route(RR_DRAW,1));
    else OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,c->count,0,c->faces));
    OK(IDirect3DDevice9_EndScene(d));
    grab();
}
static unsigned countChanges(const DWORD *a,const DWORD *b){
    unsigned n=0;
    for(int i=0;i<Pixels;i++) n+=(a[i]&0xffffff)!=(b[i]&0xffffff);
    return n;
}
static uint32_t sequences[2][3][Pixels];
static void scan(void){
    enum { FramesPerPath=33 };
    fputs("\"paths\":[",record);
    for(int path=0;path<4;path++){
        TrimMetric stat[2]={0};
        unsigned changed=0,depthChange=0,modified=0,lit=0;
        for(int i=0;i<FramesPerPath;i++){
            pose(path,(float)i/(FramesPerPath-1));
            render(0);
            memcpy(saved,image,sizeof image);
            memcpy(savedAux,auxImage,sizeof auxImage);
            render(1);
            memcpy(reference,image,sizeof image);
            memcpy(refAux,auxImage,sizeof auxImage);
            render(2);
            REQUIRE(!memcmp(reference,image,sizeof image) && !memcmp(refAux,auxImage,sizeof auxImage));
            unsigned colour=countChanges(saved,image),depthDiff=countChanges(savedAux,auxImage);
            changed+=colour;depthChange+=depthDiff;modified+=!!colour;
            for(int mode=0;mode<2;mode++){
                DWORD *pixels=mode?image:saved,*z=mode?auxImage:savedAux;
                for(int j=0;j<Pixels;j++){
                    DWORD v=pixels[j];
                    unsigned l=(54*((v>>16)&255)+183*((v>>8)&255)+19*(v&255)+128)>>8;
                    unsigned depthValue=z[j]&255;
                    lit+=l>4;
                    sequences[mode][i%3][j]=(l<<16)|((depthValue?255:0)<<8)|depthValue;
                }
                if(i>=2)tmAdd(&stat[mode],sequences[mode][(i-2)%3],sequences[mode][(i-1)%3],
                               sequences[mode][i%3],Pixels);
            }
            if(path<2 && i%8==0){
                REQUIRE(fwrite(saved,sizeof saved,1,gallery)==1 && fwrite(image,sizeof image,1,gallery)==1);
                REQUIRE(fwrite(savedAux,sizeof savedAux,1,gallery)==1 && fwrite(auxImage,sizeof auxImage,1,gallery)==1);
            }
        }
        fprintf(out,"path %d changed %u depth %u lit %u frames %u\n",path,changed,depthChange,lit,modified);
        REQUIRE(modified==FramesPerPath && changed>10000 && depthChange>1000 && lit>100000);
        if(path) fputc(',',record);
        fprintf(record,"{\"changed\":%u,\"depth_changed\":%u,\"lit\":%u,\"frames\":%u,\"input\":",
                changed,depthChange,lit,modified);
        tmPrint(record,stat);fputs(",\"adapter\":",record);tmPrint(record,stat+1);fputc('}',record);
    }
    REQUIRE(hits==132);
    fputs("],\"hit_us\":[",record);
    for(unsigned i=0;i<hits;i++) fprintf(record,"%s%.2f",i?",":"",hit[i]);
    fputs("],",record);
}

static void doneFamily(void){
    rpRoadReset(&cache);
    OK(IDirect3DDevice9_SetStreamSource(d,0,NULL,0,0));
    OK(IDirect3DDevice9_SetStreamSource(d,1,NULL,0,0));
    OK(IDirect3DDevice9_SetIndices(d,NULL));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,NULL));
    for(int i=0;i<=Crown;i+=Crown){
        Chart *c=charts+i;
        REQUIRE(!IDirect3DVertexBuffer9_Release(c->v));
        if(c->aux) REQUIRE(!IDirect3DVertexBuffer9_Release(c->aux));
        REQUIRE(!IDirect3DIndexBuffer9_Release(c->i));
        IDirect3DVertexDeclaration9_Release(c->layout);
        memset(c,0,sizeof *c);
    }
    for(int i=0;i<4;i++){
        OK(IDirect3DDevice9_SetTexture(d,i,NULL));
        REQUIRE(!IDirect3DTexture9_Release(tex[i]));
    }
}
static void closeRoute(void){
    OK(IDirect3DDevice9_SetRenderTarget(d,1,NULL));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    OK(IDirect3DDevice9_SetVertexShader(d,NULL));
    OK(IDirect3DDevice9_SetPixelShader(d,NULL));
    for(int i=0;i<4;i++) OK(IDirect3DDevice9_SetTexture(d,lightSlots[i],NULL));
    IDirect3DTexture9_Release(white);
    IDirect3DSurface9_Release(depth);IDirect3DSurface9_Release(second);IDirect3DSurface9_Release(copy);
    IDirect3DVertexShader9_Release(vs);IDirect3DPixelShader9_Release(ps);IDirect3DPixelShader9_Release(wide);
    filmClose();
}
#ifndef main_route
#define main_route main
#endif
int main_route(void){
    out=fopen("route.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    record=fopen("route.jsonl","wb");gallery=fopen("route.bgra","wb");
    REQUIRE(record && gallery);
    openRoute();
    rpRoadFinishField(map);
    for(family=0;family<3;family++){
        prepare();
        int top=0,mid=0;
        for(int i=0;i<road.mesh.vertices;i++){
            float h=-expanded[i].p[2]*125;
            REQUIRE(h>=0 && h<=12.001f);
            top+=h>9;mid+=h>4;
        }
        REQUIRE(top>500 && mid>top);
        fprintf(out,"family %d source vertices %u faces %u\n",family+1,src.count,src.faces);
        fprintf(record,"{\"family\":%d,\"stride\":%u,\"faces\":%u,\"vertices\":%d,\"triangles\":%d,",
                family+1,charts[0].stride,src.faces,road.mesh.vertices,road.mesh.indices/3);
        fprintf(record,"\"vertices_above4\":%d,\"vertices_above9\":%d,",mid,top);
        invalidate();fprintf(out,"interrupted %d\n",interrupted);
        warm(0);guards();fprintf(out,"fallback %d\n",negative);
        failures();fprintf(out,"forced %d\n",failed);
        pending();warm(1);scan();
        fprintf(record,"\"snapshots\":%d,\"reject\":%d,\"interrupt\":%d,"
                       "\"forced\":%d,\"cold\":%d,\"submissions\":%d}\n",
                checks,negative,interrupted,failed,completed,emits);
        doneFamily();
    }
    closeRoute();
    REQUIRE(!fclose(record) && !fclose(gallery));
    fputs("PASS mixed mesh substitution\n",out);
    return fclose(out)!=0;
}
