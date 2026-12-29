/* Offline D3D9 replay. The camera, diffuse PS and charts are synthetic.
   No device, shaders, gameplay or frame data from a running game. */
#include "film_device.h"
#include "profile_grid.h"
#include "../next/surfaces/stone_moulding.h"
#include "../next/surfaces/stone_vs.h"
#include "trim_metric.h"
enum { Count=FW*FH, Frames=65, Bands=3, Grids=3, Paths=4 };
static const int layouts[Grids][2]={{19,2},{2,1},{10,10}};
static const int rows[Bands]={44,96,180};
static const float anchors[Bands]={103.5f,160.f,232.f};
static const float radians=.017453292519943295f;
static int second;
static SwU8 fitted[SW_SIDE*SW_SIDE];
static IDirect3DVertexBuffer9 *vb[2];
static IDirect3DIndexBuffer9 *ib;
static IDirect3DVertexDeclaration9 *decl;
static IDirect3DVertexShader9 *vs[2];
static IDirect3DPixelShader9 *ps;
static IDirect3DSurface9 *ds;
static IDirect3DTexture9 *textures[2];
static DWORD image[Count];
static uint32_t stream[2][3][Count],baseImage[Count];
static FILE *record,*gallery;

static IDirect3DTexture9 *normalMap(void){
    DWORD h[5];
    FILE *f=fopen("d8486d16.tex","rb");
    REQUIRE(f && fread(h,sizeof h,1,f)==1 && h[0]==0x31304448 && h[1]==2048 &&
            h[2]==2048 && h[3]==D3DFMT_DXT5 && h[4]==12);
    IDirect3DTexture9 *tex=NULL;
    OK(IDirect3DDevice9_CreateTexture(d,2048,2048,12,0,D3DFMT_DXT5,D3DPOOL_MANAGED,&tex,NULL));
    for(unsigned m=0;m<12;m++){
        unsigned blocks=((2048>>m)+3)/4;
        D3DLOCKED_RECT lock;
        OK(IDirect3DTexture9_LockRect(tex,m,&lock,NULL,0));
        REQUIRE(lock.pBits && lock.Pitch>=(int)blocks*16);
        for(unsigned j=0;j<blocks;j++)
            REQUIRE(fread((BYTE*)lock.pBits+j*lock.Pitch,blocks*16,1,f)==1);
        OK(IDirect3DTexture9_UnlockRect(tex,m));
    }
    REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
    return tex;
}
static IDirect3DVertexShader9 *program(int color){
    DWORD original[420],adapted[SW_PROGRAM_WORDS];
    unsigned n=417+3*color;
    FILE *f=fopen(color?"4d76bef0.vs":"3ca97557.vs","rb");
    REQUIRE(f && fread(original,4,n,f)==n && fgetc(f)==EOF && !fclose(f));
    unsigned h=2166136261u;
    for(unsigned i=0;i<4*n;i++) h=(h^((BYTE*)original)[i])*16777619u;
    REQUIRE(h==(color?0x4d76bef0u:0x3ca97557u));
    REQUIRE(swVertexProgram(adapted,SW_PROGRAM_WORDS,original,n,color,1)==n+124);
    IDirect3DVertexShader9 *shader=NULL;
    OK(IDirect3DDevice9_CreateVertexShader(d,adapted,&shader));
    return shader;
}
static void setup(void){
    filmOpen();
    OK(IDirect3DDevice9_CreateDepthStencilSurface(d,FW,FH,D3DFMT_D24S8,D3DMULTISAMPLE_NONE,0,TRUE,&ds,NULL));
    OK(IDirect3DDevice9_SetDepthStencilSurface(d,ds));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,D3DZB_TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZWRITEENABLE,TRUE));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,D3DCMP_LESSEQUAL));
    OK(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_CCW));
    static const D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,24,D3DDECLTYPE_FLOAT1,0,D3DDECLUSAGE_TEXCOORD,4},
        {0,28,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,32,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
        {0,36,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,6},
        {0,48,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    OK(IDirect3DDevice9_CreateVertexDeclaration(d,el,&decl));
    OK(IDirect3DDevice9_SetVertexDeclaration(d,decl));
    ps=filmShader("trim.bin");
    OK(IDirect3DDevice9_SetPixelShader(d,ps));
    textures[0]=filmMap("9f798707.tex",2048);
    textures[1]=normalMap();
    for(unsigned i=0;i<2;i++){
        vs[i]=program(i);
        OK(IDirect3DDevice9_SetTexture(d,i,(IDirect3DBaseTexture9*)textures[i]));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(d,i,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
    }
    BOOL off=FALSE;
    OK(IDirect3DDevice9_SetVertexShaderConstantB(d,15,&off,1));
    float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,8,identity,4));
    raw_map(".",SW_MOULD_KEY);
    memcpy(fitted,map,sizeof map);
    REQUIRE(swMouldPrepare(SW_MOULD_KEY,fitted));
}
static void prepare(int grid,int band){
    chart(layouts[grid][0],layouts[grid][1]);
    for(unsigned i=0;i<mesh.count;i++) mesh.v[i].uv[1]+=8.f*rows[band]/32767.f;
    swPrepareTilt(&mesh,&plan,gradient);
    REQUIRE(plan.grad && swMat[6].key==SW_MOULD_KEY && swMat[6].form==SW_TRIM);
    plan.trim=1;
    const UINT bytes=plan.vertices*sizeof(SwVertex),indexBytes=plan.indices*sizeof(SwU16);
    void *p=NULL,*idata=NULL;
    for(int version=0;version<2;version++){
        for(unsigned f=0;f<mesh.faces;f++)
            REQUIRE(!swFace(&mesh,&plan,version?fitted:map,f,swMat[6].height,
                            vertices+plan.vpf*f,indices+plan.ipf*f));
        OK(IDirect3DDevice9_CreateVertexBuffer(d,bytes,0,0,D3DPOOL_MANAGED,vb+version,NULL));
        OK(IDirect3DVertexBuffer9_Lock(vb[version],0,0,&p,0));
        memcpy(p,vertices,bytes);
        OK(IDirect3DVertexBuffer9_Unlock(vb[version]));
        if(!version){
            OK(IDirect3DDevice9_CreateIndexBuffer(d,indexBytes,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&ib,NULL));
            OK(IDirect3DIndexBuffer9_Lock(ib,0,0,&idata,0));
            memcpy(idata,indices,indexBytes);
        } else {
            REQUIRE(!memcmp(idata,indices,indexBytes));
            OK(IDirect3DIndexBuffer9_Unlock(ib));
        }
    }
    OK(IDirect3DDevice9_SetIndices(d,ib));
}
static void pose(int band,int path,int frame,int preview){
    /* All three points (target, eye, near plane) are in model units.
       Keep the same screen footprint on path 2 to isolate a weight ramp. */
    float u=frame/(Frames-1.f),v=2*u-1,side=second?-1.f:1.f;
    float z=mesh.v[0].p[2];
    float tilt=side*radians*(path==1?54+18*v:path==2?68:path==3?36:55);
    float s=sinf(tilt),c=cosf(tilt),h=band==1;
    float aimX=(path==0?.108f*v:0)+(second?-.23f:.03f);
    float aimY=(.5f-(anchors[band]-rows[band])/112.f)*1.5f+(path==0?.044f*v:0);
    float dist=second?1.95f:1.75f;
    float focal=second?415.f:470.f;
    float a=2*focal/FW,b=2*focal/FH;
    float view[16]={
        a*(h?c:1),0,-a*s*h, -a*((h?c:1)*aimX-s*h*z),
        0,b*(h?1:c),-b*s*(1-h),-b*((h?1:c)*aimY-s*(1-h)*z),
        s*h,s*(1-h),c,0,
        s*h,s*(1-h),c,0};
    view[15]=dist-s*h*aimX-s*(1-h)*aimY-c*z;
    view[11]=view[15]-.08f;
    const float eye[]={aimX-s*h*dist,aimY-s*(1-h)*dist,z-c*dist,1};
    float ramp=path==2?5+5*u:5;
    float weight=swEase((swMat[6].outer-ramp)/swMat[6].ramp);
    const float blend[]={weight,weight*SW_SLOPE,0,0};
    float azimuth=(path==3?135*v:second?156:28)*radians;
    float sun[]={cosf(azimuth)*.92f,sinf(azimuth)*.92f,-.39191836f,0};
    float settings[]={z,1/swMat[6].height,(float)preview,0};
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,view,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,12,eye,1));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,255,blend,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,1,sun,1));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(d,2,settings,1));
}
static void draw(int band,int path,int step,int preview){
    pose(band,path,step,preview);
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,plan.vertices,0,plan.indices/3));
    OK(IDirect3DDevice9_EndScene(d));
    filmGrab(image);
}
static void measure(int grid,int band,int path,int color,int version){
    TrimMetric m={0},shape={0};
    OK(IDirect3DDevice9_SetStreamSource(d,0,vb[version],0,sizeof(SwVertex)));
    OK(IDirect3DDevice9_SetVertexShader(d,vs[color]));
    unsigned digest=2166136261u,peak=0,visible=0,nonzero=0;
    for(int f=0;f<Frames;f++){
        draw(band,path,f,0);
        uint32_t *p=stream[0][f%3],*q=stream[1][f%3];
        for(int i=0;i<Count;i++){
            unsigned val=image[i],h=val&255;
            p[i]=val; q[i]=(val&65535u)|((val>>24)<<16);
            digest=(digest^val)*16777619u;
            if(h>peak)peak=h;
            visible+=!!(val&0xff00u);
            nonzero+=!!h;
        }
        if(f>=2){
            tmAdd(&m,stream[0][(f+1)%3],stream[0][(f+2)%3],p,Count);
            tmAdd(&shape,stream[1][(f+1)%3],stream[1][(f+2)%3],q,Count);
        }
        if(path==2 && f==Frames-1){
            if(!version)memcpy(baseImage,p,sizeof baseImage);
            else REQUIRE(!memcmp(baseImage,p,sizeof baseImage));
            for(int i=0;i<Count;i++) REQUIRE(!(p[i]&255));
        }
        if(!grid && color && f%4==0){
            draw(band,path,f,1);
            REQUIRE(fwrite(image,sizeof image,1,gallery)==1);
        }
    }
    draw(band,path,Frames-1,0);
    REQUIRE(!memcmp(image,stream[0][(Frames-1)%3],sizeof image));
    REQUIRE(m.invalid==0 && m.covered.n>Count*4u && m.covered.n==shape.covered.n && visible && nonzero);
    fprintf(record,"{\"grid\":%d,\"band\":%d,\"path\":%d,\"color\":%d,\"fit\":%d,"
            "\"div\":%d,\"verts\":%d,\"faces\":%d,\"digest\":\"%08x\",\"peak\":%u,"
            "\"visible\":%u,\"nonzero\":%u,\"material\":",grid,band,path,color,version,
            plan.div,plan.vertices,plan.indices/3,digest,peak,visible,nonzero);
    tmPrint(record,&m);
    fputs(",\"shape\":",record);tmPrint(record,&shape);
    fputs("}\n",record);
    REQUIRE(!fflush(record));
}
int main(int argc,char **argv){
    REQUIRE(argc==2 && (!strcmp(argv[1],"primary") || !strcmp(argv[1],"other")));
    second=!strcmp(argv[1],"other");
    out=fopen("status.txt","w");record=fopen("sweep.jsonl","w");gallery=fopen("sample.bgra","wb");
    REQUIRE(out && record && gallery);
    setup();
    for(int grid=0;grid<Grids;grid++)for(int band=0;band<Bands;band++){
        prepare(grid,band);
        for(int path=0;path<Paths;path++)for(int color=0;color<2;color++)for(int v=0;v<2;v++)
            measure(grid,band,path,color,v);
        fprintf(out,"%d %d %d\n",grid,band,plan.div);
        REQUIRE(!fflush(out));
        OK(IDirect3DDevice9_SetStreamSource(d,0,NULL,0,0));
        OK(IDirect3DDevice9_SetIndices(d,NULL));
        IDirect3DIndexBuffer9_Release(ib);
        for(int i=0;i<2;i++)IDirect3DVertexBuffer9_Release(vb[i]);
    }
    for(int i=0;i<2;i++){
        OK(IDirect3DDevice9_SetTexture(d,i,NULL));
        IDirect3DTexture9_Release(textures[i]);
        IDirect3DVertexShader9_Release(vs[i]);
    }
    IDirect3DPixelShader9_Release(ps);
    IDirect3DVertexDeclaration9_Release(decl);
    IDirect3DSurface9_Release(ds);
    filmClose();
    REQUIRE(!fclose(record) && !fclose(gallery));
    fprintf(out,"PASS\n");
    return fclose(out)!=0;
}
