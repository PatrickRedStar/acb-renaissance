/* Separate lab for simultaneous sites and activation of actual geometry.
   Reuse the two-target controls without editing the previous fixture. */
#define main_route unused_route
#include "road_route.c"
#undef main_route
static int failStep;
#define RP_RAMP_FAULT(i) (failStep==(i))
#include "../next/paving/rp_road_ramp.h"
static RpBank bank;
static const float seed[4]={-.45f,.13f,.64f,1.75f};
static RpRoadVertex level[SW_NV],blend[SW_NV];
static SwU16 faceIndex[SW_NI];
static DWORD priorRGB[Pixels],priorZ[Pixels],origin[Pixels],originZ[Pixels];
static DWORD tip[Pixels],tipZ[Pixels];
static int calls,transactions,hidden,programs;
static float actual;
static double wall,times[193];
static uint32_t track[4][3][Pixels];
static DWORD program[RP_ROAD_VS_WORDS];
static unsigned int serial;

static void inspectProgram(void){
    DWORD code[RP_ROAD_VS_WORDS],input[RP_ROAD_VS_WORDS];
    UINT length=0;
    OK(vs->lpVtbl->GetFunction(vs,NULL,&length));
    REQUIRE(length==458*4);
    OK(vs->lpVtbl->GetFunction(vs,input,&length));
    REQUIRE(length==458*4);
    memset(code,0,sizeof code);
    REQUIRE(!rpRoadProgram(code,RP_ROAD_VS_WORDS-1,input,458));
    REQUIRE(!rpRoadProgram(code,RP_ROAD_VS_WORDS,input,457));
    for(unsigned i=0;i<458;i++){
        input[i]^=1;
        REQUIRE(!rpRoadProgram(code,RP_ROAD_VS_WORDS,input,458));
        input[i]^=1;
    }
    for(unsigned i=0;i<RP_ROAD_VS_WORDS;i++)REQUIRE(!code[i]);
    REQUIRE(rpRoadProgram(program,RP_ROAD_VS_WORDS,input,458)==RP_ROAD_VS_WORDS);
    REQUIRE(rpRoadProgram(input,RP_ROAD_VS_WORDS,input,458)==RP_ROAD_VS_WORDS);
    REQUIRE(!memcmp(input,program,sizeof input));
    /* Only the digest of the local result is exported. */
    serial=rpHash(program,RP_ROAD_VS_WORDS);
    REQUIRE(serial && serial!=0xeccbb5a1u);
}
static void checkProgram(void){
    DWORD code[RP_ROAD_VS_WORDS];
    UINT length=sizeof code;
    OK(bank.shader->lpVtbl->GetFunction(bank.shader,code,&length));
    REQUIRE(length==sizeof code && !memcmp(code,program,sizeof code));
    programs++;
}

static void bindNative(void){
    attach(Native);
    lod(0);
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,255,seed,1));
}
static void place(float dist,float pivot){
    const float rad=.01745329252f*59.f,s=sinf(rad),co=cosf(rad);
    float v[16]={1.69f,0,0,0, 0,3*co,-3*s,0, 0,.96f*s,.96f*co,.96f*dist-1.6f, 0,s,co,dist};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,v,4));
    vert(8,1,0,0,pivot);
    vert(12,0,-s*dist,-co*dist,1);
    pixel(12,pivot,-s*dist,-co*dist,1);
}
static void begin(void){
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
}
static HRESULT emitRamp(Dev *device,UINT count,UINT faces){
    REQUIRE(rpEmission && device==d && count==(UINT)road.mesh.vertices &&
            faces==(UINT)road.mesh.indices/3 && rpEmission->submitted);
    float c[4],mip;
    DWORD bits=0;
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,255,c,1));
    OK(IDirect3DDevice9_GetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,&bits));
    memcpy(&mip,&bits,4);
    REQUIRE(mip==.125f*rpEmission->weight && c[0]==1-rpEmission->weight &&
            !memcmp(seed+1,c+1,3*sizeof(float)));
    calls++;
    if(failStep==5) return E_ABORT;
    return IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,count,0,faces);
}

static int renderStep(unsigned frame,int readback){
    bindNative();
    begin();
    State left,right;
    snapshot(&left);
    int sent=-1,initial=calls;
    HRESULT hr=E_INVALIDARG;
    req.frame=frame;
    LARGE_INTEGER a,b;
    REQUIRE(QueryPerformanceCounter(&a));
    int status=rpRampRoute(&bank,d,&req,emitRamp,&sent,&hr,&actual);
    REQUIRE(QueryPerformanceCounter(&b));
    wall=micros(a,b,clockRate);
    snapshot(&right);
    float lanes[4];
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,255,lanes,1));
    REQUIRE(!memcmp(seed,lanes,sizeof lanes) && !memcmp(&left,&right,sizeof left) && !rpEmission);
    transactions++;
    REQUIRE(bank.spent<=RP_ROAD_SLICE && calls==initial+sent && (sent==1 || sent==0));
    if(status==RR_DRAW) REQUIRE(sent && hr==S_OK && actual>0 && actual<=1);
    else if(status==RR_ERROR) REQUIRE(FAILED(hr));
    else {
        REQUIRE((status==RR_WAIT || status==RR_SKIP) && !sent && !actual && hr==S_FALSE);
        if(readback) OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,src.count,0,src.faces));
        hidden++;
    }
    OK(IDirect3DDevice9_EndScene(d));
    if(readback)grab();
    return status;
}
static RpSite *ready(float pivot){
    for(int id=0;id<2;id++){
        RpSite *s=bank.site+id;
        if(s->mesh.current.nv && s->mesh.done==src.faces && s->world[3]==pivot) return s;
    }
    return NULL;
}
static unsigned rampWarm(unsigned start,int report){
    rpBankClose(&bank);
    place(3.45f,0);
    unsigned n=0;
    if(report) fputs("\"warm_us\":[",record);
    do {
        REQUIRE(renderStep(start+n,report)==RR_WAIT);
        if(report){
            fprintf(record,"%s%.2f",n?",":"",wall);
            REQUIRE(!memcmp(origin,image,sizeof image) && !memcmp(originZ,auxImage,sizeof auxImage));
        }
        unsigned old=bank.spent;
        REQUIRE(renderStep(start+n,0)==RR_WAIT && old==bank.spent);
        n++;
        REQUIRE(n<=32);
    } while(!ready(0));
    checkProgram();
    REQUIRE(n==ready(0)->mesh.slices+4);
    if(report) fputs("],",record);
    return start+n;
}

static void validateStreams(RpSite *s){
    REQUIRE(!build(0));
    memcpy(level,expanded,road.mesh.vertices*sizeof(*expanded));
    memcpy(faceIndex,indices,road.mesh.indices*sizeof(*indices));
    REQUIRE(build(.012f)>0);
    void *vp=NULL;
    OK(IDirect3DVertexBuffer9_Lock(s->mesh.vb,0,0,&vp,D3DLOCK_READONLY));
    REQUIRE(!memcmp(vp,expanded,road.mesh.vertices*sizeof(*expanded)));
    OK(IDirect3DVertexBuffer9_Unlock(s->mesh.vb));
    OK(IDirect3DVertexBuffer9_Lock(s->flat,0,0,&vp,D3DLOCK_READONLY));
    const RpFlatVertex *p=vp;
    for(int j=0;j<road.mesh.vertices;j++){
        const RpRoadVertex *v=level+j,*raised=expanded+j;
        REQUIRE(!memcmp(p[j].p,v->p,12) && !memcmp(p[j].n,v->normal,12) &&
                !memcmp(p[j].t,v->tangent,12));
        REQUIRE(v->normal[3]==raised->normal[3] && v->tangent[3]==raised->tangent[3] &&
                v->p[3]==raised->p[3] && v->light==raised->light &&
                !memcmp(v->uv,raised->uv,sizeof v->uv) && !memcmp(v->color,raised->color,sizeof v->color));
    }
    OK(IDirect3DVertexBuffer9_Unlock(s->flat));
}

/* Draw the same intermediate surface by mixing endpoints on the CPU and
   using the untouched shader. Include both unmodified endpoint programmes. */
static void manual(float weight){
    Chart *c=charts+Crown;
    for(int i=0;i<road.mesh.vertices;i++){
        blend[i]=expanded[i];
        for(int j=0;j<3;j++){
#define MORPH(field) blend[i].field[j]+=(1-weight)*(level[i].field[j]-expanded[i].field[j])
            MORPH(p);MORPH(normal);MORPH(tangent);
#undef MORPH
        }
    }
    void *vp=NULL;
    OK(IDirect3DVertexBuffer9_Lock(c->v,0,0,&vp,0));
    memcpy(vp,blend,road.mesh.vertices*sizeof(*blend));
    OK(IDirect3DVertexBuffer9_Unlock(c->v));
    attach(Crown);
    lod(weight*.125f);
    begin();
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,c->count,0,c->faces));
    OK(IDirect3DDevice9_EndScene(d));
    grab();
}
static void match(RpSite *s){
    fputs("\"cpu_vs_gpu\":[",record);
    for(int i=0;i<=4;i++){
        float w=i*.25f;
        manual(w);
        memcpy(reference,image,sizeof image);memcpy(refAux,auxImage,sizeof auxImage);
        bindNative();begin();
        int submitted=-1;
        OK(rpSendWeight(&bank,d,s,w,emitRamp,&submitted));
        REQUIRE(submitted);
        OK(IDirect3DDevice9_EndScene(d));
        grab();
        unsigned colour=countChanges(reference,image),z=countChanges(refAux,auxImage);
        unsigned high=0;
        for(int j=0;j<Pixels;j++){
            for(int k=0;k<4;k++){
                unsigned delta=abs((int)((reference[j]>>(8*k))&255)-(int)((image[j]>>(8*k))&255));
                if(delta>high) high=delta;
            }
        }
        if(!i) fprintf(out,"flat/native %u %u\n",countChanges(origin,image),countChanges(originZ,auxImage));
        if(i==4) REQUIRE(!memcmp(tip,image,sizeof image) && !memcmp(tipZ,auxImage,sizeof auxImage));
        fprintf(out,"CPU comparison %d %u %u peak %u\n",i,colour,z,high);
        fprintf(record,"%s[%u,%u,%u]",i?",":"",colour,z,high);
        REQUIRE(high<=1 && colour<=100 && z<=3);
    }
    fputs("],",record);
}

static void measure(const char *name,int n){
    fprintf(record,"\"%s\":[",name);
    for(int i=0;i<n;i++)fprintf(record,"%s%.2f",i?",":"",times[i]);
    fputs("],",record);
}

static unsigned sumDone(void){return bank.site[0].mesh.done+bank.site[1].mesh.done;}
static void neighbours(void){
    rpBankClose(&bank);
    unsigned frame=0,steps=0,maxSpent=0,last[2]={0};
    for(;frame<50;frame++){
        for(int i=0;i<2;i++){
            int id=i;
            /* Give the first site a fixed lead in draw order. */
            place(3.45f,3.8f*id);
            unsigned before=sumDone();
            int status=renderStep(frame,0);
            REQUIRE(status!=RR_ERROR);
            times[frame*2+i]=wall;
            unsigned after=sumDone();
            REQUIRE(after>=before);
            if(after>before){
                REQUIRE(bank.spent==(after-before)*(unsigned)road.mesh.vpf);
                REQUIRE(!i || last[0]!=frame+1);
                last[id]=frame+1;
                steps++;
                if(bank.spent>maxSpent)maxSpent=bank.spent;
            }
            float w=actual;
            REQUIRE(renderStep(frame,0)==status && w==actual && after==sumDone());
        }
        if(ready(0) && ready(3.8f))break;
    }
    REQUIRE(frame<40 && last[0] && last[1] && last[0]+2>=last[1] && last[1]+2>=last[0]);
    REQUIRE(steps==2*ready(0)->mesh.slices && frame+1==steps+8);
    measure("pair_us",2*(frame+1));
    fprintf(out,"pair frames %u slices %u max %u\n",frame+1,steps,maxSpent);
    fprintf(record,"\"pair_frames\":%u,\"pair_slices\":%u,\"max_spent\":%u,",frame+1,steps,maxSpent);
    /* Two visible placements cannot be evicted by a third. */
    place(3.45f,7.6f);
    REQUIRE(renderStep(++frame,0)==RR_SKIP && ready(0) && ready(3.8f));
    REQUIRE(renderStep(frame+10,0)==RR_WAIT && !(ready(0) && ready(3.8f)));
    rpBankClose(&bank);
}

/* A placement rejected by the near test must never keep the other
   placement waiting. Exercise both orders and two passes of the same frame. */
static void outside(unsigned limit){
    const float start[2]={0,3.8f};
    for(int reverse=0;reverse<2;reverse++){
        rpBankClose(&bank);
        place(3.45f,0);
        REQUIRE(renderStep(0,0)==RR_WAIT);
        unsigned i=1;
        for(;i<=limit+1 && !ready(3.8f);i++){
            for(int j=0;j<2;j++){
                int k=j^reverse;
                place(k?3.45f:26.f,start[k]);
                REQUIRE(renderStep(i,0)==(k?RR_WAIT:RR_SKIP));
                REQUIRE(renderStep(i,0)==(k?RR_WAIT:RR_SKIP));
            }
        }
        REQUIRE(ready(3.8f) && i<=limit+2);
    }
    rpBankClose(&bank);
    fputs("\"outside_orders\":2,",record);
}

static void failureCases(void){
    /* All outer and inner calls before emission; then fail the draw itself. */
    for(int stage=1;stage<=10;stage++){
        unsigned next=rampWarm(0,0);
        REQUIRE(renderStep(next,0)==RR_SKIP);
        int n=calls;
        fault=stage<=5?stage:0;
        failStep=stage>5?stage-5:0;
        REQUIRE(renderStep(next+1,0)==RR_ERROR && bank.bad && calls==n+(stage==10));
        failStep=fault=0;
        REQUIRE(renderStep(next+2,0)==RR_ERROR && calls==n+(stage==10));
    }
    rpBankClose(&bank);
    REQUIRE(!bank.shader && !bank.layout && !bank.device && !bank.site[0].flat && !bank.site[1].flat);
    fprintf(record,"\"failures\":10,");
}
static void activation(unsigned next){
    fputs("\"weights\":[",record);
    for(int i=0;i<=32;i++){
        float t=i/32.f,goal=t*t*(3-2*t);
        int result=renderStep(next+i,1);
        times[i]=wall;
        REQUIRE(actual==goal && result==(i?RR_DRAW:RR_SKIP));
        if(!i) REQUIRE(!memcmp(origin,image,sizeof image) && !memcmp(originZ,auxImage,sizeof auxImage));
        if(i==32) REQUIRE(!memcmp(tip,image,sizeof image) && !memcmp(tipZ,auxImage,sizeof auxImage));
        fprintf(record,"%s%.9g",i?",":"",actual);
        REQUIRE(fwrite(image,sizeof image,1,gallery)==1 && fwrite(auxImage,sizeof auxImage,1,gallery)==1);
        memcpy(priorRGB,image,sizeof image);memcpy(priorZ,auxImage,sizeof auxImage);
        REQUIRE(renderStep(next+i,1)==result && actual==goal);
        REQUIRE(!memcmp(priorRGB,image,sizeof image) && !memcmp(priorZ,auxImage,sizeof auxImage));
    }
    fputs("],",record);
    measure("activation_us",33);
}
static void retreat(unsigned start){
    /* Move out and back along exactly the same line. Original and
       full-strength reference exposures share each camera position. */
    fputs("\"range\":[",record);
    float previous=1;
    TrimMetric m[4]={0};
    unsigned mismatches=0;
    DWORD trace[97]={0};
    unsigned zero=0,full=0;
    for(int i=0;i<=192;i++){
        float dist=3.45f+8.8f*(i<=96?i:192-i)/96.f;
        place(dist,0);
        render(0);
        memcpy(reference,image,sizeof image);memcpy(refAux,auxImage,sizeof auxImage);
        render(1);
        memcpy(saved,image,sizeof image);memcpy(savedAux,auxImage,sizeof auxImage);
        int result=renderStep(start+i,1);
        times[i]=wall;
        REQUIRE(result==(actual>0?RR_DRAW:RR_SKIP));
        REQUIRE(actual>=0 && actual<=1 && fabsf(actual-previous)<.051f);
        REQUIRE(i<=96 ? actual<=previous : actual>=previous);
        previous=actual;
        if(!actual){
            REQUIRE(!memcmp(image,reference,sizeof image) && !memcmp(auxImage,refAux,sizeof auxImage));
            zero++;
        }
        if(actual==1){
            REQUIRE(!memcmp(image,saved,sizeof image) && !memcmp(auxImage,savedAux,sizeof auxImage));
            full++;
        }
        fprintf(record,"%s%.8g",i?",":"",actual);
        DWORD stamp=rpHash(image,Pixels)^rpHash(auxImage,Pixels);
        if(i<=96) trace[i]=stamp;else mismatches+=trace[192-i]!=stamp;
        for(int k=0;k<4;k++){
            int source=k==3?(actual>=.5f?2:1):k;
            DWORD *rgb=source==0?image:source==1?reference:saved;
            DWORD *depthPlane=source==0?auxImage:source==1?refAux:savedAux;
            uint32_t *p=track[k][i%3];
            for(int j=0;j<Pixels;j++){
                DWORD v=rgb[j];
                unsigned lum=(54*((v>>16)&255)+183*((v>>8)&255)+19*(v&255)+128)>>8;
                unsigned z=depthPlane[j]&255;
                p[j]=(lum<<16)|((z?255:0)<<8)|z;
            }
            if(i>=2)tmAdd(&m[k],track[k][(i-2)%3],track[k][(i-1)%3],p,Pixels);
        }
    }
    REQUIRE(actual==1 && zero>=20 && full>=3);
    fprintf(out,"return zero %u full %u\n",zero,full);
    fprintf(record,"],\"zero\":%u,\"full\":%u,",zero,full);
    fprintf(record,"\"asymmetric\":%u,\"motion\":[",mismatches);
    for(int k=0;k<4;k++){
        if(k)fputc(',',record);
        tmPrint(record,m+k);
    }
    fputs("],",record);
    measure("range_us",193);
    REQUIRE(renderStep(start+197,1)==RR_SKIP && !actual && !memcmp(reference,image,sizeof image));
    int old=calls;
    BOOL on=TRUE,off=FALSE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&on,1));
    REQUIRE(renderStep(start+198,0)==RR_SKIP && calls==old);
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    place(26,0);
    REQUIRE(renderStep(start+199,0)==RR_SKIP && calls==old);
    place(3.45f,0);
    REQUIRE(renderStep(start+200,0)==RR_SKIP && !actual && calls==old);
}

int main(void){
    out=fopen("fade.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    record=fopen("fade.jsonl","wb");gallery=fopen("fade.bgra","wb");
    REQUIRE(record && gallery);
    openRoute();
    rpRoadFinishField(map);
    inspectProgram();
    for(family=0;family<3;family++){
        prepare();
        calls=transactions=hidden=programs=0;
        fprintf(out,"test %d\n",family+1);
        fprintf(record,"{\"family\":%d,\"shader\":\"%08x\",\"vertices\":%d,",family+1,serial,road.mesh.vertices);
        neighbours();
        outside((src.faces+(RP_ROAD_SLICE/road.mesh.vpf)-1)/(RP_ROAD_SLICE/road.mesh.vpf)+4);
        failureCases();
        place(3.45f,0);
        render(0);memcpy(origin,image,sizeof image);memcpy(originZ,auxImage,sizeof auxImage);
        render(1);memcpy(tip,image,sizeof image);memcpy(tipZ,auxImage,sizeof auxImage);
        unsigned next=rampWarm(100,1);
        validateStreams(ready(0));
        match(ready(0));
        activation(next);
        retreat(next+33);
        fprintf(record,"\"transactions\":%d,\"emitted\":%d,\"fallback\":%d,\"built\":%d}\n",
                transactions,calls,hidden,programs);
        rpBankClose(&bank);
        doneFamily();
    }
    closeRoute();
    REQUIRE(!fclose(record) && !fclose(gallery));
    fputs("PASS two-stream activation\n",out);
    return fclose(out)!=0;
}
