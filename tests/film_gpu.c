/* D3D9 comparison on a rectangular wet patch with the local BC1 mask,
   colour and wave texture. The previous frame and panorama are synthetic.
   No device interception, game meshes, screenshots or gameplay. */
#include "film_device.h"
#ifndef FILM_SIDE
#define FILM_SIDE 512
#endif
enum { COUNT=64, SIDE=FILM_SIDE, SHADERS=5 };
typedef IDirect3DTexture9 Texture;
typedef IDirect3DPixelShader9 Shader;
static Texture *t[7];
static Shader *base,*sh[SHADERS];
#ifdef FILM_INTEGRATION
#define DROP(x) do { if(x)IDirect3DPixelShader9_Release(x); } while(0)
static int frameNo;
static int ripe(void *p){return p && frameNo>=30;}
#define Log(...) do { fprintf(out,__VA_ARGS__); fputc('\n',out); } while(0)
#include "film_d9.h"

static void verifyFilm(void) {
    static DWORD copy[sizeof FilmP/sizeof *FilmP];
    UINT size=sizeof copy;
    OK(sh[1]->lpVtbl->GetFunction(sh[1],copy,&size));
    REQUIRE(size==sizeof copy && !memcmp(copy,FilmP,size));
    REQUIRE(!filmInput(copy,0,1) && !filmInput(copy,4,0));
    memcpy(copy,FilmP,sizeof copy);
    REQUIRE(!filmInput(copy,sizeof copy/4-1,1));
    REQUIRE(SetEnvironmentVariableA("ACB_FILM","0"));
    REQUIRE(filmSelect(d,sh[0],1,1)==sh[0] && film.mode==-1 && !film.shader[1]);
    filmRelease();
    REQUIRE(SetEnvironmentVariableA("ACB_FILM","1"));
    REQUIRE(filmSelect(d,sh[0],0,1)==sh[0] && !film.shader[1]);
    REQUIRE(filmSelect(d,sh[0],1,4)==sh[0] && !film.mode);
    for(int pos=1;pos<=3;pos++){
        frameNo=0;
        REQUIRE(filmSelect(d,sh[0],1,pos)==sh[0] && film.shader[pos]);
        frameNo=31;
        Shader *pick=filmSelect(d,sh[0],1,pos);
        REQUIRE(pick!=sh[0] && pick==film.shader[pos] && pick==filmSelect(d,sh[0],1,pos));
        REQUIRE(filmSelect(d,sh[0],0,pos)==sh[0]);
        size=sizeof copy;
        OK(pick->lpVtbl->GetFunction(pick,copy,&size));
        unsigned changed=0;
        REQUIRE(size==sizeof FilmP);
        for(unsigned j=0;j<size/4;j++) if(copy[j]!=FilmP[j]) {
            REQUIRE(FilmP[j]==0x80010005u && copy[j]==(0x80000005u|((unsigned)pos<<16)));
            changed++;
        }
        REQUIRE(changed==(pos==1 ? 0u:1u));
    }
    filmNote(0,1,1,0,0);filmNote(1,1,0,0,0);
    filmNote(1,1,1,E_FAIL,0);filmNote(1,1,1,0,E_FAIL);
    REQUIRE(!film.logged);
    IDirect3DPixelShader9_Release(sh[1]);
    sh[1]=film.shader[1];
    IDirect3DPixelShader9_AddRef(sh[1]);
}
#endif
static DWORD img[FW*FH],dry[FW*FH],blended[FW*FH];
static float k[7][4];
typedef struct {float xyzw[4]; DWORD colour,secondary; float uv[2],world[4];} Vertex;
static Vertex v[4];

static Texture *plain(D3DFORMAT fmt,UINT width,UINT height) {
    Texture *a=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,width,height,1,0,fmt,D3DPOOL_MANAGED,&a,NULL));
    return a;
}
static DWORD rgb(int r,int g,int b) {
    return D3DCOLOR_ARGB(255,r,g,b);
}
static void environment(Texture *tx,int sky) {
    D3DLOCKED_RECT a;
    OK(IDirect3DTexture9_LockRect(tx,0,&a,NULL,0));
    for(int y=0;y<128;y++){
        DWORD *row=(DWORD*)((BYTE*)a.pBits+a.Pitch*y);
        for(int x=0;x<128;x++) {
            int u=abs(64-x)+abs(64-y);
            row[x]=sky ? rgb(110+u/2,152+u/2,210+u/4) :
                    (u<39 ? 0u : (x+y)%11<4 ? rgb(65,49,32):rgb(164,132,90));
        }
    }
    OK(IDirect3DTexture9_UnlockRect(tx,0));
}

/* One plane containing alternating lit and shaded window bays, plus a
   foreground post and a gap in the skyline. Colour and depth agree. */
static DWORD facade(float x,float z,int night,int post) {
    float a=fabsf(remainderf(x,2.4f));
    float b=fmodf(z+12.f,3.f);
    float h=fmaxf(0,b-1.6f);
    int open=a*a+h*h<.61f && b>.35f;
    if(post)return night?rgb(21,27,42):rgb(67,58,51);
    if(open){
        int bar=(a<.05f || fabsf(b-1.34f)<.058f);
        if(night) return bar ? rgb(56,34,21) : rgb(255,172,78);
        return bar ? rgb(108,96,79):rgb(25,34,45);
    }
    int light=(a>.92f || b<.2f)?30:0;
    int masonry=fmodf(b,.44f)<.023f?16:0;
    int u=light-masonry;
    if(night)return rgb(30+u/4,41+u/3,63+u/2);
    return rgb(198+u,152+u,106+u);
}

static void scene(int id,int frame,int holdout) {
    int night=id==2,distant=id==3;
    float step=id==0 ? 0.f : id==2?-.021f:.013f;
    if(holdout)step*=-1.38f;
    float x0=holdout?.331f:-.213f;
    float eye=x0+(frame-32)*step,prev=eye-step,eyeZ=holdout?1.77f:1.55f;
    float scale=holdout?1.06f:1.22f, sy=scale*FW/FH;
    float start=distant?12.4f:id==1?4.7f:2.9f;
    float wall=distant?24.f:12.6f;
    float span=holdout?4.2f:5.2f;
    for(int i=0;i<4;i++){
        int x=i%2,y=i/2;
        Vertex *p=v+i;
        p->xyzw[0]=x*FW-.5f;p->xyzw[1]=y*FH-.5f;
        p->xyzw[2]=.5f;p->xyzw[3]=1;
        p->colour=p->secondary=0xffffffff;
        p->uv[0]=x*.96f+.02f;
        p->uv[1]=.423f+y*.54f;
        p->world[0]=(x-.5f)*span;
        p->world[1]=start+(1-y)*span*FH/FW;
        p->world[2]=0;p->world[3]=1;
    }
    float c[][4]={
        {scale,0,0,-scale*prev},{0,0,sy,-sy*eyeZ},{0,1,0,0},
        {eye,0,eyeZ,(holdout?431.55f:11.20f)+frame/(holdout?41.f:60.f)},
        {1,-.1f,1,1},{.025f,.55f,1,1.f/45.f},{.45f,.56f,.73f,1}
    };
    memcpy(k,c,sizeof c);
    D3DLOCKED_RECT depth,colour;
    OK(IDirect3DTexture9_LockRect(t[1],0,&depth,NULL,0));
    OK(IDirect3DTexture9_LockRect(t[2],0,&colour,NULL,0));
    for(int y=0;y<SIDE;y++){
        DWORD *row=(DWORD*)((BYTE*)colour.pBits+colour.Pitch*y);
        float *dep=(float*)((BYTE*)depth.pBits+depth.Pitch*y);
        float dz=(1-(y+.5f)*2/SIDE)/sy;
        for(int x=0;x<SIDE;x++){
            float dx=((x+.5f)*2/SIDE-1)/scale;
            int post=fabsf(dx*(wall*.79f)+prev+.52f)<.107f;
            float w=post?wall*.79f:wall;
            float sx=prev+dx*w,sz=eyeZ+dz*w;
            int sky=sz>(post?7.4f:sx>3.f?4.2f:6.4f);
            dep[x]=1-.1f/(sky?580.f:w);
            row[x]=sky?(night?rgb(27,36,64):rgb(155,190,224)):facade(sx,sz,night,post);
        }
    }
    OK(IDirect3DTexture9_UnlockRect(t[2],0));
    OK(IDirect3DTexture9_UnlockRect(t[1],0));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,190,k[0],7));
}

static void draw(Shader *ps,DWORD *dst) {
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,v,sizeof(Vertex)));
    OK(IDirect3DDevice9_EndScene(d));
    filmGrab(dst);
}
static void validate(Shader *ps){
    draw(base,blended);
    REQUIRE(!memcmp(dry,blended,sizeof dry));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE,7));
    draw(ps,blended);
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE,15));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,FALSE));
    int wet=0,unchanged=0,maxerr=0;
    for(int i=0;i<FW*FH;i++){
        int a=img[i]>>24;
        wet+=a>0;
        if(!a){REQUIRE(dry[i]==blended[i]);unchanged++;}
        for(int j=0;j<24;j+=8){
            int src=(img[i]>>j)&255, dst=(dry[i]>>j)&255;
            int ref=(src*a+dst*(255-a)+127)/255;
            int err=abs(ref-(int)((blended[i]>>j)&255));
            if(err>maxerr)maxerr=err;
        }
    }
    fprintf(out,"blend wet=%d dry=%d error=%d\n",wet,unchanged,maxerr);
    REQUIRE(unchanged>12000 && wet>18000 && maxerr<=2);
}

/* Fixture-only timings. Wait outside the measured interval. The mod
   never waits for a query. Alternate draw order to limit ordering bias. */
static void value(IDirect3DQuery9 *q,void *data,UINT size){
    DWORD ticks=GetTickCount();
    HRESULT hr;
    while((hr=IDirect3DQuery9_GetData(q,data,size,D3DGETDATA_FLUSH))==S_FALSE){
        REQUIRE(GetTickCount()-ticks<4000);
        Sleep(1);
    }
    REQUIRE(hr==S_OK);
}
static void cost(void){
    IDirect3DQuery9 *mark[4]={0};
    D3DQUERYTYPE types[]={D3DQUERYTYPE_TIMESTAMPDISJOINT,D3DQUERYTYPE_TIMESTAMPFREQ,
                          D3DQUERYTYPE_TIMESTAMP,D3DQUERYTYPE_TIMESTAMP};
    for(int i=0;i<4;i++){
        if(FAILED(IDirect3DDevice9_CreateQuery(d,types[i],&mark[i]))){
            for(int j=0;j<i;j++)IDirect3DQuery9_Release(mark[j]);
            fputs("unsupported\n",out);return;
        }
    }
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_COLORWRITEENABLE,7));
    for(int batch=0;batch<18;batch++)for(int s=0;s<2;s++){
        int program=s^(batch&1);
        OK(IDirect3DDevice9_BeginScene(d));
        OK(IDirect3DDevice9_SetPixelShader(d,sh[program]));
        OK(IDirect3DQuery9_Issue(mark[0],D3DISSUE_BEGIN));
        OK(IDirect3DQuery9_Issue(mark[1],D3DISSUE_END));
        OK(IDirect3DQuery9_Issue(mark[2],D3DISSUE_END));
        for(int i=0;i<32;i++)
            OK(IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,v,sizeof(Vertex)));
        OK(IDirect3DQuery9_Issue(mark[3],D3DISSUE_END));
        OK(IDirect3DQuery9_Issue(mark[0],D3DISSUE_END));
        OK(IDirect3DDevice9_EndScene(d));
        BOOL disjoint;
        UINT64 val[3];
        value(mark[0],&disjoint,sizeof disjoint);
        for(int i=0;i<3;i++)value(mark[i+1],&val[i],sizeof(UINT64));
        REQUIRE(!disjoint && val[0] && val[2]>val[1]);
        fprintf(out,"time %d %d %.6f\n",batch,program,(val[2]-val[1])*1.e6/val[0]/32.);
    }
    for(int i=0;i<4;i++)IDirect3DQuery9_Release(mark[i]);
}
int main(int argc,char **argv){
    REQUIRE(argc>=4 && argc<=2+SHADERS);
    int holdout=!strcmp(argv[1],"other");
    REQUIRE(holdout || !strcmp(argv[1],"main"));
    out=fopen("film.log","wb");REQUIRE(out);setvbuf(out,NULL,_IONBF,0);
    filmOpen();
    t[0]=filmMap("aea32aa1.tex",256); t[1]=plain(D3DFMT_R32F,SIDE,SIDE);
    t[2]=plain(D3DFMT_A8R8G8B8,SIDE,SIDE); t[3]=filmMap("2024434d.tex",2048);
    t[4]=filmMap("f0b2b110.tex",1024);
    for(int j=5;j<7;j++){
        t[j]=plain(D3DFMT_A8R8G8B8,128,128);environment(t[j],j==5);
    }
    for(int j=0;j<7;j++){
        OK(IDirect3DDevice9_SetTexture(d,j,(IDirect3DBaseTexture9*)t[j]));
        int wrap=j==3 || j==4, filter=j==1?D3DTEXF_POINT:D3DTEXF_LINEAR;
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_ADDRESSU,wrap?1:3));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_ADDRESSV,wrap?1:3));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_MINFILTER,filter));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_MAGFILTER,filter));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_MIPFILTER,wrap?2:0));
        OK(IDirect3DDevice9_SetSamplerState(d,j,D3DSAMP_SRGBTEXTURE,0));
    }
    OK(IDirect3DDevice9_SetFVF(d,D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_SPECULAR|
                              D3DFVF_TEX2|D3DFVF_TEXCOORDSIZE4(1)));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_SRCBLEND,D3DBLEND_SRCALPHA));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA));
    base=filmShader("ground.bin");
    for(int i=0;i<argc-2;i++)sh[i]=filmShader(argv[i+2]);
#ifdef FILM_INTEGRATION
    verifyFilm();
#endif
    for(int id=0;id<4;id++){
        char name[32];snprintf(name,sizeof name,"view-%d.raw",id);
        FILE *f=fopen(name,"wb");REQUIRE(f);
        snprintf(name,sizeof name,"mix-%d.raw",id);
        FILE *mixed=fopen(name,"wb");REQUIRE(mixed);
        for(int frame=0;frame<COUNT;frame++){
            scene(id,frame,holdout);
            if(!frame){
                draw(base,dry);
                REQUIRE(fwrite(dry,sizeof dry,1,f)==1);
            }
            for(int i=0;i<argc-2;i++){
                draw(sh[i],img);
                REQUIRE(fwrite(img,sizeof img,1,f)==1);
                if(frame<16 || frame==COUNT-1){
                    validate(sh[i]);
                    REQUIRE(fwrite(blended,sizeof blended,1,mixed)==1);
                }
            }
        }
        REQUIRE(!fclose(f) && !fclose(mixed));fprintf(out,"scene=%d frames=%d programs=%d\n",id,COUNT,argc-2);
    }
    cost();
    OK(IDirect3DDevice9_SetPixelShader(d,NULL));
#ifdef FILM_INTEGRATION
    filmNote(1,1,2,0,0);REQUIRE(film.logged);
    filmRelease();
    REQUIRE(!film.mode && !film.shader[1] && !film.shader[2] && !film.shader[3]);
#endif
    for(int i=0;i<argc-2;i++)IDirect3DPixelShader9_Release(sh[i]);
    IDirect3DPixelShader9_Release(base);
    for(int j=0;j<7;j++){
        OK(IDirect3DDevice9_SetTexture(d,j,NULL));
        IDirect3DTexture9_Release(t[j]);
    }
    filmClose();fprintf(out,"PASS\n");REQUIRE(!fclose(out));
    return 0;
}
