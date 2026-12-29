/* Select parameters on the direct mesh, never by changing a running game.
   This fixture uses the same charts, pixel programme, light and camera
   as road_route.c. Each pixel match must be reconfirmed on the adapter. */
#define main_route unused_route
#include "road_route.c"
#undef main_route

static void measure(int filters,int path,int mode){
    static const float options[]={0,0,.0625f,.125f,.1875f,.25f,.3125f,.375f};
    TrimMetric m={0};
    uint64_t energy=0,area=0,stone=0,rest=0;
    Chart *c=charts+(mode?Crown:Native);
    attach(mode?Crown:Native);
    lod(options[mode]);
    for(int i=0;i<33;i++){
        pose(path,i/32.f);
        OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0));
        OK(IDirect3DDevice9_BeginScene(d));
        OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,0,0,c->count,0,c->faces));
        OK(IDirect3DDevice9_EndScene(d));
        grab();
        uint32_t *p=sequences[0][i%3];
        for(int j=0;j<Pixels;j++){
            DWORD v=image[j];
            unsigned l=(54*((v>>16)&255)+183*((v>>8)&255)+19*(v&255)+128)>>8;
            unsigned depthValue=auxImage[j]&255;
            p[j]=(l<<16)|((depthValue?255:0)<<8)|depthValue;
            if(j>=FW && j%FW>0 && j%FW<130 && depthValue && (p[j-1]&255) && (p[j-FW]&255)){
                int dx=(int)l-(int)(p[j-1]>>16),dy=(int)l-(int)(p[j-FW]>>16);
                energy+=dx*dx+dy*dy;
                area++;
            }
        }
        if(i>=2){
            const uint32_t *a=sequences[0][(i-2)%3],*b=sequences[0][(i-1)%3];
            tmAdd(&m,a,b,p,Pixels);
            for(int j=0;j<Pixels;j++){
                if(!(a[j]&b[j]&p[j]&0xff00))continue;
                int da=(int)(b[j]>>16)-(int)(a[j]>>16);
                int dc=(int)(b[j]>>16)-(int)(p[j]>>16);
                if((da>=8 && dc>=8)||(da<=-8 && dc<=-8)){
                    if(j%FW<130)stone++;
                    else rest++;
                }
            }
        }
    }
    REQUIRE(!m.invalid && area>100000 && energy>area && stone+rest==m.covered.ge8);
    fprintf(record,"{\"family\":%d,\"path\":%d,\"passes\":%d,\"mode\":%d,\"bias\":%.4f,"
        "\"energy\":%" PRIu64 ",\"area\":%" PRIu64 ",\"ge8\":%" PRIu64 ",\"ge16\":%" PRIu64
        ",\"edges\":%" PRIu64 ",\"covered\":%" PRIu64 ",\"left130\":%" PRIu64 ",\"rest\":%" PRIu64 "}\n",
        family+1,path,filters,mode,options[mode],energy,area,m.covered.ge8,m.covered.ge16,m.edge.n,m.covered.n,
        stone,rest);
    lod(0);
}
int main(void){
    out=fopen("route.txt","wb");
    if(!out) return 1;
    setbuf(out,NULL);
    record=fopen("route.jsonl","wb");REQUIRE(record);
    openRoute();
    for(family=0;family<3;family++){
        readHeight();
        prepare();
        for(int n=1;n<=6;n++){
            if(n!=1){
                rpRoadSmooth(map);
                REQUIRE(build(.012f)>0);
                void *p=NULL;
                OK(IDirect3DVertexBuffer9_Lock(charts[Crown].v,0,0,&p,0));
                memcpy(p,expanded,road.mesh.vertices*sizeof(*expanded));
                OK(IDirect3DVertexBuffer9_Unlock(charts[Crown].v));
            }
            if(n==3 || n==5)continue;
            for(int path=0;path<2;path++) for(int k=n==1?0:1;k<8;k++) measure(n,path,k);
            fprintf(out,"tested %d %d\n",family+1,n);
        }
        doneFamily();
    }
    REQUIRE(!fclose(record));
    closeRoute();
    fputs("PASS mixed mesh scan\n",out);
    return fclose(out)!=0;
}
