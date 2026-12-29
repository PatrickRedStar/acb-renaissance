/* Actual local VS, native packed charts, expanded charts and a diagnostic
   pixel shader. No live game or installed DLL is required by this test. */
#include "film_device.h"
#include "trim_metric.h"
#include "../next/paving/rp_road.h"
#include "../next/paving/paving_shader.h"
#include <stddef.h>

enum { Pixels=FW*FH, Frames=49, Native=0, Subdivided=1, Crown=2, Options=6 };
/* Primary profile first, plus a controlled height scan. */
static const float relief[Options]={0,0,.012f,.010f,.014f,.016f};
typedef struct {
    short p[4]; BYTE n[4],t[4]; short uv[2]; BYTE colour[4],light[4];
} Packed;
typedef struct {
    IDirect3DVertexBuffer9 *v,*aux;
    IDirect3DIndexBuffer9 *i;
    IDirect3DVertexDeclaration9 *layout;
    unsigned stride,count,faces;
} Chart;
_Static_assert(sizeof(Packed)==28 && sizeof(RpRoadVertex)==76,"check stream declarations");
static SwInput src;
static RpRoad road;
static SwU8 map[SW_SIDE*SW_SIDE];
static RpRoadVertex expanded[SW_NV];
static SwU16 indices[SW_NI];
static Chart charts[Options];
static IDirect3DTexture9 *tex[4];
static IDirect3DVertexShader9 *vs;
static IDirect3DPixelShader9 *ps;
static IDirect3DSurface9 *depth;
static FILE *record,*gallery;
static DWORD image[Pixels],before[Pixels],check[Pixels];
static uint32_t movie[3][Pixels];
static const float scales[3][4]={{1,1,1.25f,1},{-.875f,1.25f,1.6f,.87f},{1.25f,-1,1.2f,1.8f}};
static const float gain[3]={.75f,1,.625f},bias[3]={-.125f,-.15f,-.125f};
static const int layouts[3][2]={{8,8},{4,2},{16,8}};
static const char *names[3][2]={{"ec862f5e.tex","329d5179.tex"},{"a4ab8819.tex","25beef0d.tex"},
                               {"58cfcca4.tex","a81d52d0.tex"}};
static int family;
static float lateral;
static void lod(float value){
    DWORD bits=0,test=0;
    memcpy(&bits,&value,sizeof bits);
    OK(IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,bits));
    OK(IDirect3DDevice9_GetSamplerState(d,0,D3DSAMP_MIPMAPLODBIAS,&test));
    REQUIRE(bits==test);
}

static void readHeight(void){
    DWORD header[5];
    FILE *f=fopen("w_55b92664.tex","rb");
    REQUIRE(f && fread(header,sizeof header,1,f)==1 && header[0]==0x31304448 &&
            header[1]==1024 && header[2]==1024 && header[3]==D3DFMT_L8 && header[4]==11);
    REQUIRE(!fseek(f,1024*1024+512*512,SEEK_CUR) && fread(map,sizeof map,1,f)==1 && !fclose(f));
    rpRoadSmooth(map);
}
static IDirect3DTexture9 *loadMap(const char *file){
    FILE *f=fopen(file,"rb");
    DWORD h[5];
    REQUIRE(f && fread(h,sizeof h,1,f)==1 && h[0]==0x31304448 && h[1]==h[2] &&
            (h[1]==1024 || h[1]==2048 || h[1]==4096) && (1u<<(h[4]&31))==2*h[1] && h[4]<=13);
    if(h[3]==D3DFMT_DXT1){
        REQUIRE(!fclose(f));
        return filmMap(file,h[1]);
    }
    REQUIRE(h[3]==D3DFMT_DXT5);
    IDirect3DTexture9 *result=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,h[1],h[2],h[4],0,D3DFMT_DXT5,D3DPOOL_MANAGED,&result,NULL));
    for(unsigned m=0;m<h[4];m++){
        unsigned blocks=((h[1]>>m)+3)/4;
        D3DLOCKED_RECT lock;
        OK(IDirect3DTexture9_LockRect(result,m,&lock,NULL,0));
        REQUIRE(lock.pBits && lock.Pitch>=(int)blocks*16);
        for(unsigned j=0;j<blocks;j++)
            REQUIRE(fread((BYTE*)lock.pBits+j*lock.Pitch,blocks*16,1,f)==1);
        OK(IDirect3DTexture9_UnlockRect(result,m));
    }
    REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
    return result;
}
static void setup(void){
    readHeight();
    filmOpen();
    DWORD code[458];
    FILE *f=fopen("eccbb5a1.vs","rb");
    REQUIRE(f && fread(code,sizeof code,1,f)==1 && fgetc(f)==EOF && !ferror(f) && !fclose(f));
    REQUIRE(code[0]==D3DVS_VERSION(3,0) && code[457]==0xffff && rpHash(code,458)==0xeccbb5a1u);
    OK(IDirect3DDevice9_CreateVertexShader(d,code,&vs));
    ps=filmShader("road.bin");
    OK(IDirect3DDevice9_SetVertexShader(d,vs));
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    OK(IDirect3DDevice9_CreateDepthStencilSurface(d,FW,FH,D3DFMT_D24S8,D3DMULTISAMPLE_NONE,
                                                  0,TRUE,&depth,NULL));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,depth));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_CCW));
    const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float sun[4]={-.71f,.55f,-.44f,0};
    BOOL off=FALSE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,8,identity,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,81,identity,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,3,sun,1));
    for(int i=0;i<4;i++){
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
}
static void vertex(IDirect3DVertexBuffer9 **vb,const void *bytes,unsigned size){
    OK(IDirect3DDevice9_CreateVertexBuffer(d,size,0,0,D3DPOOL_MANAGED,vb,NULL));
    void *ptr=NULL;
    OK(IDirect3DVertexBuffer9_Lock(*vb,0,size,&ptr,0));
    memcpy(ptr,bytes,size);
    OK(IDirect3DVertexBuffer9_Unlock(*vb));
}
static void upload(int kind,const D3DVERTEXELEMENT9 *el,const void *data,unsigned stride,
                   unsigned count,const SwU16 *ix,unsigned faces){
    Chart *c=charts+kind;
    c->count=count;c->stride=stride;c->faces=faces;
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&c->layout));
    vertex(&c->v,data,count*stride);
    void *ptr=NULL;
    unsigned size=6*faces;
    OK(IDirect3DDevice9_CreateIndexBuffer(d,size,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&c->i,NULL));
    OK(IDirect3DIndexBuffer9_Lock(c->i,0,size,&ptr,0));
    memcpy(ptr,ix,size);
    OK(IDirect3DIndexBuffer9_Unlock(c->i));
}

static void native(void){
    D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},
        {0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
        {0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,20,D3DDECLTYPE_UBYTE4N,0,D3DDECLUSAGE_COLOR,0},
        {0,24,D3DDECLTYPE_UBYTE4N,0,D3DDECLUSAGE_TEXCOORD,4},D3DDECL_END()};
    int split=family!=1,nx=layouts[family][0],ny=layouts[family][1];
    static BYTE packed[SW_LIMIT*28],aux[SW_LIMIT*4];
    int stride=split?24:28;
    if(split){
        el[4].Type=el[5].Type=D3DDECLTYPE_D3DCOLOR;
        el[5].Stream=1;el[5].Offset=0;
    }
    memset(&src,0,sizeof src);
    for(int y=0;y<=ny;y++) for(int x=0;x<=nx;x++){
        int id=src.count++;
        int w=x*4<=nx*2 ? (x+y)%8 : (x*4<=nx*3 ? 115 : 252);
        Packed q={{28672*x/nx-14336,7168-14336*y/ny,0,family==1?-32:32},
                  {127,127,0,w},{254,127,127,210-5*x-3*y},
                  {128+1792*x/nx,576+896*y/ny},
                  {175+x*4,190+3*y,220-x,255},{163+5*x+2*y,210,120,255}};
        SwVertex *v=src.v+id;
        for(int i=0;i<3;i++) v->p[i]=q.p[i]*(32*3.81481368e-6f);
        v->p[3]=q.p[3]<0?-1:1;
        v->light=q.light[0]/255.f;
        for(int i=0;i<2;i++) v->uv[i]=q.uv[i]/32767.f;
        memcpy(v->normal,q.n,4);memcpy(v->tangent,q.t,4);memcpy(v->color,q.colour,4);
        if(split){
            BYTE tmp=q.light[0];q.light[0]=q.light[2];q.light[2]=tmp;
            tmp=q.colour[0];q.colour[0]=q.colour[2];q.colour[2]=tmp;
            memcpy(aux+4*id,q.light,4);
        }
        memcpy(packed+stride*id,&q,stride);
        if(x<nx && y<ny){
            int k=id+nx+1;
            SwU16 a[]={id,id+1,k,k,id+1,k+1},b[]={id,id+1,k+1,id,k+1,k};
            memcpy(src.ix+3*src.faces,((x+y+family)&1)?a:b,sizeof a);
            src.faces+=2;
        }
    }
    if(split) vertex(&charts[0].aux,aux,src.count*4);
    upload(Native,el,packed,stride,src.count,src.ix,src.faces);
}

static int build(float amp){
    int raised=0;
    for(unsigned f=0;f<src.faces;f++){
        int n=rpRoadFace(&src,&road,map,f,amp,expanded+f*road.mesh.vpf,indices+f*road.mesh.ipf);
        REQUIRE(n>=0 && (!road.flat[f] || !n));
        raised+=n;
    }
    return raised;
}
static double micros(LARGE_INTEGER a,LARGE_INTEGER b,LARGE_INTEGER freq){
    return 1000000.*(double)(b.QuadPart-a.QuadPart)/freq.QuadPart;
}
static void cost(void){
    LARGE_INTEGER freq,a,b;
    REQUIRE(QueryPerformanceFrequency(&freq) && freq.QuadPart>0);
    fprintf(record,"\"build_us\":[");
    for(int i=0;i<11;i++){
        REQUIRE(QueryPerformanceCounter(&a));
        int n=build(relief[Crown]);
        REQUIRE(QueryPerformanceCounter(&b) && n>0);
        fprintf(record,"%s%.2f",i?",":"",micros(a,b,freq));
    }
    /* A complete source face is the smallest scheduling unit. Record
       the slowest slice using the existing 2600-vertex frame budget. */
    int step=2600/road.mesh.vpf;
    REQUIRE(step>0);
    fprintf(record,"],\"slice_faces\":%d,\"slices_us\":[",step);
    for(int f=0;f<(int)src.faces;f+=step){
        REQUIRE(QueryPerformanceCounter(&a));
        for(int i=f;i<f+step && i<(int)src.faces;i++){
            REQUIRE(rpRoadFace(&src,&road,map,i,relief[Crown],expanded+i*road.mesh.vpf,
                                indices+i*road.mesh.ipf)>=0);
        }
        REQUIRE(QueryPerformanceCounter(&b));
        fprintf(record,"%s%.2f",f?",":"",micros(a,b,freq));
    }
    fprintf(record,"],");
}
static void generate(void){
    static const D3DVERTEXELEMENT9 el[]={
#define ELEMENT(field,type,use,i) {0,offsetof(RpRoadVertex,field),D3DDECLTYPE_FLOAT##type,0,D3DDECLUSAGE_##use,i}
        ELEMENT(p,4,POSITION,0),ELEMENT(uv,2,TEXCOORD,0),ELEMENT(normal,4,NORMAL,0),
        ELEMENT(tangent,4,TANGENT,0),ELEMENT(light,1,TEXCOORD,4),ELEMENT(color,4,COLOR,0),
#undef ELEMENT
        D3DDECL_END()};
    float vsuv[4]={scales[family][0],scales[family][1],0,0};
    float mix[4]={gain[family],bias[family],scales[family][2],scales[family][3]};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,100,vsuv,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,2,mix,1));
    tex[0]=loadMap("672b6a85.tex");tex[1]=loadMap(names[family][0]);
    tex[2]=loadMap("55b92664.tex");tex[3]=loadMap(names[family][1]);
    for(int i=0;i<4;i++)
        OK(IDirect3DDevice9_SetTexture(d,i,(IDirect3DBaseTexture9*)tex[i]));
    native();
    REQUIRE(rpRoadPlan(&src,&road,vsuv[0],vsuv[1],mix[0],mix[1]));
    SwPlan *m=&road.mesh;
    REQUIRE(!build(0));
    upload(Subdivided,el,expanded,sizeof(*expanded),m->vertices,indices,m->indices/3);
    int raised=build(relief[Crown]);
    REQUIRE(raised>0);
    float peak=0;
    int flat=0;
    for(unsigned f=0;f<src.faces;f++) flat+=road.flat[f];
    for(int i=0;i<m->vertices;i++){
        float mm=-expanded[i].p[2]*125;
        if(mm>peak) peak=mm;
        REQUIRE(mm>=0 && mm<=16.001f);
    }
    upload(Crown,el,expanded,sizeof(*expanded),m->vertices,indices,m->indices/3);
    for(int i=Crown+1;i<Options;i++){
        REQUIRE(build(relief[i])==raised);
        upload(i,el,expanded,sizeof(*expanded),m->vertices,indices,m->indices/3);
    }
    fprintf(record,"{\"family\":%d,\"stride\":%u,\"faces\":%u,\"flat\":%d,\"div\":%d,"
                   "\"vertices\":%d,\"triangles\":%d,\"raised\":%d,\"peak_mm\":%.4f,",
            family+1,charts[0].stride,src.faces,flat,m->div,m->vertices,m->indices/3,raised,peak);
    fprintf(out,"family %d layout %d + %d raised %d peak %.3f\n",family+1,
            (int)charts[0].stride,charts[0].aux?4:0,raised,peak);
    cost();
}
static void release(void){
    OK(IDirect3DDevice9_SetStreamSource(d,0,NULL,0,0));
    OK(IDirect3DDevice9_SetStreamSource(d,1,NULL,0,0));
    OK(IDirect3DDevice9_SetIndices(d,NULL));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,NULL));
    for(int i=0;i<Options;i++){
        Chart *c=charts+i;
        IDirect3DVertexBuffer9_Release(c->v);
        if(c->aux) IDirect3DVertexBuffer9_Release(c->aux);
        IDirect3DIndexBuffer9_Release(c->i);
        IDirect3DVertexDeclaration9_Release(c->layout);
        memset(c,0,sizeof *c);
    }
    for(int i=0;i<4;i++){
        OK(IDirect3DDevice9_SetTexture(d,i,NULL));
        IDirect3DTexture9_Release(tex[i]);
    }
}

/* Depth planes are drawn with no Z writes and GREATER against the previous
   D24S8 contents. They do not use the interpolated colour or height result. */
static void draw(int kind,int mode,float angle,float plane){
    Chart *c=charts+kind;
    int probe=mode==3;
    float rad=.01745329252f*angle,s=sinf(rad),q=cosf(rad);
    float zoom=angle==0?.937f:(1.10f+1.23f*s);
    float view[16]={.522f,0,0,lateral, 0,zoom*q,-zoom*s,0, 0,.22f*s,.22f*q,.5f-plane*.22f, 0,0,0,1};
    float opt[4]={mode,0,0,0};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,1,opt,1));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,c->layout));
    OK(IDirect3DDevice9_SetStreamSource(d,0,c->v,0,c->stride));
    OK(IDirect3DDevice9_SetStreamSource(d,1,c->aux,0,c->aux?4:0));
    OK(IDirect3DDevice9_SetIndices(d,c->i));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,probe?D3DCMP_GREATER:D3DCMP_LESSEQUAL));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,!probe));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|(probe?0:D3DCLEAR_ZBUFFER),0,1.f,0));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,c->count,0,c->faces));
    OK(IDirect3DDevice9_EndScene(d));
    filmGrab(image);
}
static int depthCount(float mm){
    draw(Native,3,0,.001f*mm);
    int count=0;
    for(int j=0;j<Pixels;j++){
        REQUIRE(image[j]==0 || image[j]==0xffffffffu);
        count+=!!image[j];
    }
    return count;
}
static void compare(void){
    int touched=0,blend=0,peak[8]={0},moved=0,overlap=0;
    for(int mode=1;mode<=2;mode++){
        draw(Native,mode,0,0);memcpy(before,image,sizeof image);
        draw(Subdivided,mode,0,0);memcpy(check,image,sizeof image);
        draw(Crown,mode,0,0);
        for(int j=0;j<Pixels;j++){
            REQUIRE(!!before[j]==!!check[j] && !!before[j]==!!image[j]);
            for(int i=0;i<4;i++){
                int a=(before[j]>>(8*i))&255, b=(check[j]>>(8*i))&255, c=(image[j]>>(8*i))&255;
                int diff=abs(a-b);
                if(mode==1 || i!=1){
                    if(diff<abs(a-c)) diff=abs(a-c);
                    REQUIRE(b==c);
                }
                int at=4*(mode-1)+i;
                if(diff>peak[at]) peak[at]=diff;
            }
            if(mode==2 && before[j]){
                int lift=(image[j]>>8)&255,v=(image[j]>>16)&255;
                touched++;
                moved+=lift>0;
                blend+=v>0;
                overlap+=(v>0 && lift>0);
            }
        }
    }
    fprintf(out,"pixels %d lifted %d blend %d overlap %d errors",touched,moved,blend,overlap);
    fprintf(record,"\"pixels\":%d,\"lifted\":%d,\"blend\":%d,\"overlap\":%d,\"delta\":[",
            touched,moved,blend,overlap);
    for(int i=0;i<8;i++){
        fprintf(out," %d",peak[i]);
        fprintf(record,"%s%d",i?",":"",peak[i]);
    }
    fputc('\n',out);
    REQUIRE(touched>35000 && moved>2500 && blend>5000 && !overlap);
    int high=depthCount(9),low=depthCount(4),cap=depthCount(relief[Crown]*1000+.1f);
    draw(Subdivided,2,0,0);
    int control=depthCount(.1f);
    fprintf(out,"depth 4=%d 9=%d over=%d level=%d\n",low,high,cap,control);
    fprintf(record,"],\"above4\":%d,\"above9\":%d,\"over\":%d,\"level\":%d,",low,high,cap,control);
    REQUIRE(high>500 && low>high && low<=moved && !cap && !control);
}
static void sweep(void){
    const float angles[3]={0,56,74};
    /* A fractional adjustment only to the stone normal. Neither albedo
       nor the secondary normal has its sampler touched during the scan. */
    const float shifts[3]={0,.125f,.25f};
    FILE *samples=fopen(family==0?"detail-grass.bgra":family==1?"detail-dirt.bgra":"detail-sand.bgra","wb");
    REQUIRE(samples);
    for(int a=0;a<3;a++) for(int s=0;s<3;s++){
        lod(shifts[s]);
        draw(Crown,0,angles[a],0);
        REQUIRE(fwrite(image,sizeof image,1,samples)==1);
    }
    REQUIRE(!fclose(samples));
    lod(0);
    for(int a=0;a<3;a++) for(int v=0;v<3;v++){
        int kind=v?Crown:Native,mode=v==2?4:0;
        draw(kind,mode,angles[a],0);
        REQUIRE(fwrite(image,sizeof image,1,gallery)==1);
        memcpy(before,image,sizeof image);
        draw(kind,mode,angles[a],0);
        REQUIRE(!memcmp(before,image,sizeof image));
    }
    fputs("\"mm\":[",record);
    for(int k=0;k<Options;k++) fprintf(record,"%s%.0f",k?",":"",1000*relief[k]);
    fputs("],\"motion\":[",record);
    for(int path=0;path<4;path++) for(int k=0;k<Options+2;k++){
        int geometry=k<Options?k:Crown;
        lod(k<Options?0:shifts[k-Options+1]);
        TrimMetric stat={0};
        for(int i=0;i<Frames;i++){
            float t=(float)i/(Frames-1);
            float sun[4]={-.71f,.55f,-.44f,0};
            if(path==2){
                sun[0]=.31f;sun[1]=-.88f;sun[2]=-.35f;
            }
            if(path==3){
                sun[0]=.865f;sun[1]=.158f;sun[2]=-.476f;
            }
            OK(IDirect3DDevice9_SetPixelShaderConstantF(d,3,sun,1));
            lateral=path==1?(t-.5f)*.143f:path==3?(.5f-t)*.096f:0;
            draw(geometry,5,path==0?50.f+.5f*i:path==1?69.f:path==2?40+25.f*t:71-18*t,0);
            memcpy(movie[i%3],image,sizeof image);
            if(i>=2)tmAdd(&stat,movie[(i-2)%3],movie[(i-1)%3],movie[i%3],Pixels);
        }
        REQUIRE(stat.invalid==0 && stat.covered.n>1000000);
        if(path || k)fputc(',',record);
        tmPrint(record,&stat);
    }
    lateral=0;
    lod(0);
    const float sun[4]={-.71f,.55f,-.44f,0};
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,3,sun,1));
    fputs("]}\n",record);
}
int main(void){
    out=fopen("status.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    record=fopen("road.jsonl","wb");gallery=fopen("road.bgra","wb");
    REQUIRE(record && gallery);
    setup();
    for(family=0;family<3;family++){
        generate();
        compare();
        sweep();
        release();
    }
    OK(IDirect3DDevice9_SetVertexShader(d,NULL));
    OK(IDirect3DDevice9_SetPixelShader(d,NULL));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,NULL));
    IDirect3DSurface9_Release(depth);
    IDirect3DVertexShader9_Release(vs);
    IDirect3DPixelShader9_Release(ps);
    filmClose();
    REQUIRE(!fclose(record) && !fclose(gallery));
    fprintf(out,"PASS mixed road\n");
    return fclose(out)!=0;
}
