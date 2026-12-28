/* Alternate mix fixture. The checker copies this header as mix_motion.h
   beside a byte-for-byte copy of pack_gpu.c inside the private lab only. */
enum { NTRIPLES=7*PIXELS };
static void run_mix(Pair pair, Map maps[2][2]){
    REQUIRE(pair.diffuse==0xcd433d35u && pair.normal==0x8f3acbf7u && pair.tail==5);
    REQUIRE(maps[0][0].w==4096 && maps[0][0].h==2048);
    /* Reserved local alias for the first reconstruction. Dispatch the
       private copy through the same BC uploader without activating overrides. */
    rpMode=RP_BASE;
    Map initial=upload(0xff00fe01u,0);
    REQUIRE(initial.size==maps[1][0].size &&
            !memcmp(initial.blob,maps[1][0].blob,initial.offset[1]) &&
            !memcmp(initial.blob+initial.offset[5],maps[1][0].blob+initial.offset[5],
                    initial.size-initial.offset[5]));
    for(int j=0;j<2;j++) {
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
    FILE* out=fopen("tiles.jsonl","w");
    REQUIRE(out);
    static BYTE hits[NTRIPLES],y[3][PIXELS];
    static DWORD first[PIXELS];
    for(int row=0;row<4;row++)for(int col=0;col<8;col++){
        Vertex q[4];make_quad(q,(Grid){4096,2048});
        for(int k=0;k<4;k++){
            q[k].u+=(col-3.5f)/8;
            q[k].v+=(row-1.5f)/4;
        }
        Pulse stat[3]={{0}};
        unsigned bins[8]={0};
        memset(hits,0,sizeof(hits));
        for(int v=0;v<3;v++){
            Texture* color=v==1?initial.texture:maps[v==2][0].texture;
            OK(IDirect3DDevice9_SetTexture(dev,0,(IDirect3DBaseTexture9*)color));
            OK(IDirect3DDevice9_SetTexture(dev,1,(IDirect3DBaseTexture9*)maps[v!=0][1].texture));
            for(int t=0;t<=9;t++){
                draw(q,.375f+.5f*(t%9),0,LIT,scratch.lit);
                if(!t)memcpy(first,scratch.lit,sizeof(first));
                if(t==9){
                    REQUIRE(!memcmp(first,scratch.lit,sizeof(first)));
                    break;
                }
                for(int i=0;i<PIXELS;i++){
                    REQUIRE((scratch.lit[i]>>24)==255);
                    y[t%3][i]=(BYTE)pulse_luma(scratch.lit[i]);
                    if(t<2)continue;
                    unsigned h=pulse_height(y[(t-2)%3][i],y[(t-1)%3][i],y[t%3][i]);
                    pulse_record(&stat[v],h);
                    if(h>=8)hits[(t-2)*PIXELS+i]|=(BYTE)(1u<<v);
                }
            }
        }
        for(int i=0;i<NTRIPLES;i++)++bins[hits[i]];
        REQUIRE(fprintf(out,"{\"col\":%d,\"row\":%d,\"stats\":[",col,row)>0);
        for(int k=0;k<3;k++)
            REQUIRE(fprintf(out,"%s[%u,%u,%u]",k?",":"",stat[k].count,stat[k].sum,stat[k].peak)>0);
        REQUIRE(fprintf(out,"],\"bins\":[")>0);
        for(int i=0;i<8;i++)REQUIRE(fprintf(out,"%s%u",i?",":"",bins[i])>0);
        REQUIRE(fprintf(out,"]}\n")>0);
    }
    REQUIRE(fclose(out)==0);
    IDirect3DTexture9_Release(initial.texture);
    HeapFree(GetProcessHeap(),0,initial.blob);
}
