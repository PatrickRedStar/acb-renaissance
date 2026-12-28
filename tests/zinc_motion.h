/* Alternate mix callback for the full 512x128 strip. Explicit per-read
   LOD separates a UV pan from a change of footprint. Rendered only in lab. */
#include "zinc_program.h"
enum { ZA=512*128, ZT=7*ZA, ZPATHS=8 };
static const float zinc_lights[4][4]={
    {.90f,-.30f,.32f,.32f},{.28f,.64f,.71f,.32f},{-.90f,.30f,.32f,.32f},{.17f,-.87f,.46f,.32f}};
static void zinc_bind(Map *color,Map *normal) {
    for(int j=0;j<3;j++)
        OK(IDirect3DDevice9_SetTexture(dev,j,(IDirect3DBaseTexture9*)(j?color:normal)->texture));
}
static void zinc_transform(int view,int light,int preview,float* env) {
    float a[8]={1,0,0,0,0,1,0,0},b[8]={1,0,0,0,0,1,0,0};
    float bias[4]={0,(float)preview,0,0};
    if(view==1) {
        a[2]=4.f/512;a[6]=3.f/128;b[2]=-7.f/512;b[6]=-2.f/128;
    }else if(view==2) {
        b[0]=.5f;b[2]=.25f+23.f/512;b[5]=.5f;b[6]=.25f;bias[0]=-1.f;
    }else if(view==3) {
        b[0]=0;b[1]=-.25f;b[2]=.625f+19.f/512;b[4]=4;b[5]=0;b[6]=-1.5f;
    }
    const float* s=zinc_lights[light];
    float scale=1.f/sqrtf(s[0]*s[0]+s[1]*s[1]+s[2]*s[2]);
    for(int i=0;i<3;i++)env[i]=scale*s[i];
    env[3]=s[3];
    /* The fourth view of the light also offsets the eye off mirror. */
    env[4]=-env[0]+(light==3?.20f:0);env[5]=-env[1];env[6]=env[2];
    scale=1.f/sqrtf(env[4]*env[4]+env[5]*env[5]+env[6]*env[6]);
    for(int i=4;i<7;i++)env[i]*=scale;
    env[7]=light==3?72.f:32.f;
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,1,a,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,3,b,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,5,env,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,7,bias,1));
}

static double zinc_unit(double x) {return x<0?0:x>1?1:x;}
static void zinc_reference(Map maps[2][2]){
    Vertex q[4];make_quad(q,(Grid){2048,512});
    unsigned tested=0,specular=0,peak=0;
    for(int b=0;b<2;b++)for(int l=0;l<4;l++){
        float f[8];
        zinc_bind(&maps[b][0],&maps[b][1]);
        zinc_transform(1,l,0,f);
        draw(q,0,0,LIT,scratch.lit);
        for(int y=16;y<496;y+=4)for(int x=32;x<480;x+=4){
            int i=y*SIDE+x;
            DWORD a=nearFrame[b].normal[i+12*SIDE+16],n=nearFrame[b].normal[i-8*SIDE-28];
            DWORD color=nearFrame[b].color[i],gpu=scratch.lit[i];
            REQUIRE((a>>24)==255 && (n>>24)==255 && (gpu>>24)==255);
            double nx=(channel(a,16)+channel(n,16))/255.-1;
            double ny=(channel(a,8)+channel(n,8))/255.-1;
            double nz=sqrt(fabs(1-nx*nx-ny*ny)),len=sqrt(nx*nx+ny*ny+nz*nz);
            nx/=len;ny/=len;nz/=len;
            double nl=nx*f[0]+ny*f[1]+nz*f[2],nv=nx*f[4]+ny*f[5]+nz*f[6];
            double lv=(double)f[0]*f[4]+(double)f[1]*f[5]+(double)f[2]*f[6];
            double spec=pow(zinc_unit(2*nl*nv-lv),f[7])*(f[3]+(1-f[3])*pow(fabs(1-nv),5));
            double lit=.27+1.15*zinc_unit(nl);
            double gains[]={lit,spec,lit+spec};
            for(int j=0;j<3;j++){
                double sum=0;
                for(int k=0;k<3;k++){
                    int weight=k==0?54:k==1?183:19;
                    sum+=weight*zinc_unit(gains[j]*channel(color,16-8*k)/255.);
                }
                int value=(int)(255.*sum/256.+.5);
                unsigned diff=abs(value-channel(gpu,16-8*j));
                if(diff>peak)peak=diff;
                if(j==1&&value>8)specular++;
                if(gains[j]<=1.0)REQUIRE(fabs(value-gains[j]*pulse_luma(color))<=1.01);
            }
            tested++;
        }
    }
    printf("zinc reference=%u bright=%u peak=%u\n",tested,specular,peak);
    REQUIRE(tested==107520&&specular>0&&peak<=2);
}

static void zinc_position(Vertex *q,int path,int t,float *level) {
    static const float levels[ZPATHS]={0,1.5f,.25f,0,.875f,1.5f,2.5f,5};
    make_quad(q,(Grid){512,128});
    *level=levels[path]+(path==2?.5f:path<2?.25f:0)*t;
    float phase=path>=3?(t-4)*exp2f(*level):0.f;
    for(int k=0;k<4;k++){
        q[k].u+=phase*.375f/512;
        q[k].v+=1.5f-phase*.25f/128;
    }
}
static void zinc_series(Map maps[2][2],Map *initial,int view,int light,int path,FILE* report){
    static DWORD first[PIXELS],before[9][ZA],former[9][ZA];
    static BYTE hits[3][ZT],y[3][3][ZA];
    Pulse stats[3][3]={0};
    unsigned changed[3][3]={0},vs_initial[3]={0};
    float f[8];
    zinc_transform(view,light,0,f);
    memset(hits,0,sizeof(hits));
    for(int v=0;v<3;v++) {
        zinc_bind(&maps[v!=0][0],v==1?initial:&maps[v==2][1]);
        for(int t=0;t<=9;t++){
            float level;Vertex q[4];
            zinc_position(q,path,t%9,&level);
            draw(q,level,0,LIT,scratch.lit);
            if(!t)memcpy(first,scratch.lit,sizeof(first));
            if(t==9){
                REQUIRE(!memcmp(first,scratch.lit,sizeof(first)));
                break;
            }
            if(!v)memcpy(before[t],scratch.lit,sizeof(before[t]));
            if(v==1)memcpy(former[t],scratch.lit,sizeof(former[t]));
            if(path==7)REQUIRE(!memcmp(scratch.lit,before[t],sizeof(before[t])));
            if(v==2&&path==3)REQUIRE(!memcmp(scratch.lit,former[t],sizeof(former[t])));
            for(int i=0;i<ZA;i++){
                DWORD p=scratch.lit[i];
                REQUIRE((p>>24)==255);
                for(int k=0;k<3;k++){
                    int shift=16-8*k;
                    int value=channel(p,shift);
                    changed[k][v]+=channel(before[t][i],shift)!=value;
                    if(v==2)vs_initial[k]+=channel(former[t][i],shift)!=value;
                    y[k][t%3][i]=(BYTE)value;
                    if(t<2)continue;
                    unsigned h=pulse_height(y[k][(t-2)%3][i],y[k][(t-1)%3][i],value);
                    pulse_record(&stats[k][v],h);
                    if(h>=8)hits[k][(t-2)*ZA+i]|=(BYTE)(1u<<v);
                }
            }
        }
    }
    for(int k=0;k<3;k++){
        unsigned bins[8]={0};
        for(int i=0;i<ZT;i++)bins[hits[k][i]]++;
        REQUIRE(fprintf(report,"{\"view\":%d,\"light\":%d,\"path\":%d,\"channel\":%d,"
            "\"changed\":[%u,%u,%u],\"vs_initial\":%u,\"stats\":[",
            view,light,path,k,changed[k][0],changed[k][1],changed[k][2],vs_initial[k])>0);
        for(int v=0;v<3;v++){
            Pulse p=stats[k][v];
            REQUIRE(fprintf(report,"%s[%u,%u,%u]",v?",":"",p.count,p.sum,p.peak)>0);
        }
        REQUIRE(fprintf(report,"],\"bins\":[")>0);
        for(int i=0;i<8;i++)REQUIRE(fprintf(report,"%s%u",i?",":"",bins[i])>0);
        REQUIRE(fprintf(report,"]}\n")>0);
    }
}
static void zinc_gallery(Map maps[2][2],Map *initial){
    static const float levels[]={0,.75f,1.5f,2,2.5f,3,3.5f,4};
    FILE *f=fopen("planes.rgb","wb");
    REQUIRE(f);
    for(int l=0;l<4;l++)for(int view=0;view<4;view++){
        float env[8];
        zinc_transform(view,l,1,env);
        for(int m=0;m<8;m++)for(int v=0;v<3;v++){
            Vertex q[4];float unused;
            zinc_position(q,3,4,&unused);
            zinc_bind(&maps[v!=0][0],v==1?initial:&maps[v==2][1]);
            draw(q,levels[m],0,LIT,scratch.lit);
            if(!v)memcpy(scratch.color,scratch.lit,ZA*sizeof(DWORD));
            if(v==1)memcpy(scratch.normal,scratch.lit,ZA*sizeof(DWORD));
            if(m==0&&v==2)REQUIRE(!memcmp(scratch.normal,scratch.lit,ZA*sizeof(DWORD)));
            if(m==7&&view!=2)REQUIRE(!memcmp(scratch.color,scratch.lit,ZA*sizeof(DWORD)));
            for(int j=0;j<128;j++){
                BYTE rgb[512*3];
                for(int x=0;x<512;x++)for(int k=0;k<3;k++)
                    rgb[3*x+k]=(BYTE)channel(scratch.lit[j*512+x],16-k*8);
                REQUIRE(fwrite(rgb,1,sizeof(rgb),f)==sizeof(rgb));
            }
        }
    }
    REQUIRE(!fclose(f));
}
static void run_mix(Pair pair, Map maps[2][2]){
    REQUIRE(pair.diffuse==0xe8a3f3e4u && pair.normal==0xefd0a900u && pair.tail<=4);
    rpMode=RP_BASE;
    Map initial=upload(0xff00fe01u,0);
    REQUIRE(initial.size==maps[1][1].size&&
            !memcmp(initial.blob,maps[1][1].blob,initial.offset[1])&&
            !memcmp(initial.blob+initial.offset[4],maps[1][1].blob+initial.offset[4],
                    initial.size-initial.offset[4]));
    IDirect3DPixelShader9 *prior=NULL,*shader=NULL;
    OK(IDirect3DDevice9_GetPixelShader(dev,&prior));
    OK(IDirect3DDevice9_CreatePixelShader(dev,zinc_code,&shader));
    OK(IDirect3DDevice9_SetPixelShader(dev,shader));
    zinc_reference(maps);
    for(int j=0;j<3;j++){
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_SRGBTEXTURE,FALSE));
    }
    FILE* out=fopen("zinc.jsonl","w");
    REQUIRE(out);
    for(int light=0;light<4;light++)for(int view=0;view<4;view++)for(int path=0;path<ZPATHS;path++)
        zinc_series(maps,&initial,view,light,path,out);
    REQUIRE(!fclose(out));
    zinc_gallery(maps,&initial);
    OK(IDirect3DDevice9_SetPixelShader(dev,prior));
    IDirect3DPixelShader9_Release(prior);IDirect3DPixelShader9_Release(shader);
    IDirect3DTexture9_Release(initial.texture);
    HeapFree(GetProcessHeap(),0,initial.blob);
}
