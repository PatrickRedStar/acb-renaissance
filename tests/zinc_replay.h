/* Identical implicit sampling and coupled UV/LOD movement to the first
   metal test. Only rerun the twelve transitions, with the new normals. */
#include "zinc_program.h"
#include "metal_motion.h"
static void run_mix(Pair pair,Map maps[2][2]){
    (void)&run_metal;
    REQUIRE(pair.diffuse==0xe8a3f3e4u && pair.normal==0xefd0a900u && pair.tail<=4);
    IDirect3DPixelShader9 *prior=NULL,*dual=NULL;
    OK(IDirect3DDevice9_GetPixelShader(dev,&prior));
    OK(IDirect3DDevice9_CreatePixelShader(dev,metal_code,&dual));
    OK(IDirect3DDevice9_SetPixelShader(dev,dual));
    metal_reference(maps);
    FILE *out=fopen("transitions.jsonl","w");
    REQUIRE(out);
    for(int j=0;j<2;j++) {
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
    for(int view=0;view<4;view++)for(int light=0;light<3;light++)
        metal_frames(maps,view,2,light,out);
    REQUIRE(!fclose(out));
    OK(IDirect3DDevice9_SetPixelShader(dev,prior));
    IDirect3DPixelShader9_Release(prior);IDirect3DPixelShader9_Release(dual);
}
