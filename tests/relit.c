/* Independent material checks over the same 320x180 target as the spark test.
   Only the two BC3 normal maps may differ on the comparison path. */
#include "ember.c"

enum { MODES=7 };
static IDirect3DPixelShader9 *control[3];
static DWORD sample[MODES][3][N];
typedef struct {
    unsigned aba8,aba16,aba32,spike8,spike16,step16,peak,lit,clipped;
    uint64_t energy;
} Stats;
static int maxval(int a,int b){return a>b?a:b;}
static int luma(DWORD x){return (54*channel(x,2)+183*channel(x,1)+19*channel(x,0)+128)>>8;}

static void inspectFrame(Stats *s,int slot,int step){
    const DWORD *a=sample[slot][(step+1)%3],*b=sample[slot][(step+2)%3],*c=sample[slot][step%3];
    for(int p=0;p<N;p++){
        REQUIRE((c[p]>>24)==163);
        int z=luma(c[p]);
        s->energy+=z;
        s->lit+=z>0;
        s->clipped+=channel(c[p],2)==255;
        if(!step)continue;
        int event=0,change=0;
        for(int j=0;j<3;j++){
            int u=channel(a[p],j),v=channel(b[p],j),w=channel(c[p],j);
            if(step>=2)event=maxval(event,bounce(u,v,w));
            change=maxval(change,abs(w-v));
        }
        s->step16+=change>=16;
        if(step<2)continue;
        s->aba8+=event>=8;s->aba16+=event>=16;s->aba32+=event>=32;
        int x=luma(a[p]),y=luma(b[p]);
        int excursion=maxval(0,maxval(y-maxval(x,z),-y-maxval(-x,-z)));
        s->spike8+=excursion>=8;s->spike16+=excursion>=16;
        s->peak=maxval(s->peak,excursion);
    }
}

static void probe(int family,int path,Texture **replacement) {
    Texture *old=maps[family][1],*colour=maps[family][0];
    IDirect3DPixelShader9 *mainPS=wallPS;
    Stats m[MODES]={{0}};
    int count=path==0?MODES:2;
    unsigned common=0,removed=0,created=0;
    for(int i=0;i<=60;i++){
        /* The first trajectory repeats the source position and lateral
           motion of the first 60 Hz flame test. Two other strips and a
           controlled 0.35-pixel oscillation were kept out of calibration. */
        static const int zigzag[4]={0,1,0,-1};
        float t=i/60.f-.5f;
        float eye=-.36f*t;offsetY=0;
        if(path==1){eye=-.29f;offsetY=.38f*t-.31f;}
        if(path==2){eye=.32f*t+.36f;offsetY=.23f*t+.15f;}
        if(path==3){eye=zigzag[i%4]*.35f*4.67f*.9f/aoH;offsetY=.21f;}
        for(int k=0;k<count;k++){
            wallPS=k>=2&&k<5?control[k-2]:mainPS;
            maps[family][1]=(k==1||k==5)?replacement[1]:old;
            maps[family][0]=(k==1||k==6)?replacement[0]:colour;
            receiver(family,1,eye,0);
            DWORD *current=sample[k][i%3];
            grabFrame(current);
            inspectFrame(m+k,k,i);
            if(k<2 && (i==30 || (path==0 && aoW!=1280 && (i==28||i==29||i==31||i==32))))
                REQUIRE(fwrite(current,4,N,gallery)==N);
        }
        if(i>=2)for(int p=0;p<N;p++){
            int event[2]={0};
            for(int k=0;k<2;k++)for(int j=0;j<3;j++)
                event[k]|=bounce(channel(sample[k][(i+1)%3][p],j),
                    channel(sample[k][(i+2)%3][p],j),channel(sample[k][i%3][p],j))>=16;
            common+=event[0]&&event[1];removed+=event[0]&&!event[1];created+=!event[0]&&event[1];
        }
    }
    REQUIRE(common+removed==m[0].aba16 && common+created==m[1].aba16);
    fprintf(record,"{\"family\":%d,\"width\":%u,\"path\":%d,\"common\":%u,\"removed\":%u,"
                   "\"created\":%u,\"cases\":[",family+1,aoW,path,common,removed,created);
    for(int k=0;k<count;k++){
        Stats *a=m+k;
        REQUIRE(a->lit>N*50u);
        fprintf(record,"%s{\"aba8\":%u,\"aba16\":%u,\"aba32\":%u,\"spike8\":%u,"
            "\"spike16\":%u,\"step16\":%u,\"peak\":%u,\"energy\":%llu,\"clipped\":%u}",
            k?",":"",a->aba8,a->aba16,a->aba32,a->spike8,a->spike16,a->step16,a->peak,a->energy,a->clipped);
    }
    fputs("]}\n",record);fflush(record);
    maps[family][0]=colour;
    maps[family][1]=old;
    wallPS=mainPS;
}
static void runRelit(void){
    phase="receiver";
    record=fopen("relit.jsonl","wb");gallery=fopen("relit.bgra","wb");
    REQUIRE(record && gallery);
    programme();
    const char *names[]={"colour.ps","normal.ps","light.ps"};
    for(int i=0;i<3;i++){
        FILE *f=fopen(names[i],"rb");
        DWORD code[2048];
        REQUIRE(f);
        unsigned size=fread(code,4,2048,f);
        REQUIRE(size>2 && size<2048 && code[size-1]==65535 && !fclose(f));
        OK(IDirect3DDevice9_CreatePixelShader(d,code,control+i));
    }
    Texture *trial[2][2];
    for(int j=0;j<2;j++){
        for(int k=0;k<2;k++)maps[j][k]=material(j,k);
        namesHD[j][1]=j?"wood.tex":"stone.tex";
        namesHD[j][0]=j?"board.tex":"block.tex";
        for(int k=0;k<2;k++)trial[j][k]=material(j,k);
    }
    OK(IDirect3DDevice9_CreateRenderTarget(d,EW,EH,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&small,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,EW,EH,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readable,NULL));
    for(int scale=1;scale<=4;scale*=2){
        resolution(scale);
        for(int f=0;f<2;f++)for(int path=0;path<4;path++)probe(f,path,trial[f]);
        drop();
    }
    IDirect3DPixelShader9_Release(wallPS);
    for(int i=0;i<3;i++)IDirect3DPixelShader9_Release(control[i]);
    IDirect3DVertexShader9_Release(wallVS);
    IDirect3DSurface9_Release(small);
    IDirect3DSurface9_Release(readable);
    for(int j=0;j<2;j++){
        for(int k=0;k<2;k++)IDirect3DTexture9_Release(maps[j][k]);
        for(int k=0;k<2;k++)IDirect3DTexture9_Release(trial[j][k]);
    }
    REQUIRE(!fclose(record) && !fclose(gallery));
}
