/* Synthetic camera on a flat 512 by 128 strip. Models the two reads on
   s0 and the unprojected color on s1. Never supplied to the game. */
static const float metal_lights[3][4] = {
    {.90f,-.30f,.32f,0}, {.28f,.64f,.71f,0}, {-.90f,.30f,.32f,0}};
static void metal_bind(Map maps[2][2],int variant) {
    OK(IDirect3DDevice9_SetTexture(dev,0,(IDirect3DBaseTexture9*)maps[variant>>1][1].texture));
    OK(IDirect3DDevice9_SetTexture(dev,1,(IDirect3DBaseTexture9*)maps[variant&1][0].texture));
}

static void metal_transform(int view,int step,int light,int swap) {
    /* Row order c1..4. Offsets below are in source texels. Rotation
       accounts for the non-square chart. View 2 deliberately puts the
       reads at different mip levels during minification. */
    float a[8]={1,0,0,0,0,1,0,0}, b[8]={1,0,0,0,0,1,0,0};
    if(view==1) {
        a[2]=4.f/512; a[6]=3.f/128; b[2]=-7.f/512; b[6]=-2.f/128;
    } else if(view==2) {
        a[2]=(step-2)*.25f/512;
        b[0]=.5f;b[2]=.25f+23.f/512;b[5]=.5f;b[6]=.25f-(step-2)*.25f/128;
    } else if(view==3) {
        a[6]=(step-2)*.125f/128;
        b[0]=0;b[1]=-.25f;b[2]=.625f+19.f/512;
        b[4]=4;b[5]=0;b[6]=-1.5f+(step-2)*.375f/128;
    }
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,1,swap?b:a,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,3,swap?a:b,2));
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,5,metal_lights[light],1));
}

/* Validate all four bindings against raw GPU-decoded BC1. The standard
   pack probe has independently compared these maps to a CPU decoder.
   A and B here translate by (16,12) and (-28,-8) render pixels. */
static void metal_reference(Map maps[2][2]) {
    Vertex q[4];
    make_quad(q,sampling_grid(&maps[0][0],&maps[0][1]));
    unsigned tested=0,distinct=0,peak=0;
    for(int v=0;v<4;++v) {
        metal_bind(maps,v);
        DWORD *n=nearFrame[v>>1].normal,*c=nearFrame[v&1].color;
        for(int l=0;l<3;++l) {
            metal_transform(1,2,l,0);draw(q,0,0,LIT,scratch.lit);
            metal_transform(1,2,l,1);draw(q,0,0,LIT,scratch.normal);
            REQUIRE(!memcmp(scratch.lit,scratch.normal,sizeof(scratch.lit)));
            const float *s=metal_lights[l];
            for(int y=16;y<496;y+=4)for(int x=32;x<480;x+=4) {
                int i=y*SIDE+x;
                DWORD a=n[i+12*SIDE+16],b=n[i-8*SIDE-28],p=scratch.lit[i];
                REQUIRE((a>>24)==255 && (b>>24)==255 && (p>>24)==(c[i]>>24));
                distinct+=((a^b)&0xffff00u)!=0;
                double nx=(channel(a,16)+channel(b,16))/255.-1;
                double ny=(channel(a,8)+channel(b,8))/255.-1;
                double nz=sqrt(fabs(1-nx*nx-ny*ny));
                double dot=(nx*s[0]+ny*s[1]+nz*s[2])/sqrt(nx*nx+ny*ny+nz*nz);
                double gain=.27+1.15*(dot<0?0:dot>1?1:dot);
                for(int k=0;k<=16;k+=8) {
                    int expected=(int)(channel(c[i],k)*gain+.5);
                    unsigned error=abs(channel(p,k)-min(expected,255));
                    if(error>peak)peak=error;
                }
                ++tested;
            }
        }
    }
    printf("dual reference=%u distinct=%u peak=%u\n",tested,distinct,peak);
    REQUIRE(tested==161280 && distinct>0 && peak<=2);
}

static void metal_frames(Map maps[2][2],int view,int path,int light,FILE *out) {
    static DWORD first[PIXELS],baseline[5][PIXELS];
    static BYTE y[5][MAREA];
    BYTE *hits=calloc(MEASURED,1);
    REQUIRE(hits);
    Pulse stat[4]={{0}};
    unsigned bins[16]={0},changed[4]={0};
    for(int v=0;v<4;v++) {
        metal_bind(maps,v);
        for(int t=0;t<=5;t++) {
            int step=t%5;
            /* Near, 1:1, through the mip transition and all-tail control. */
            float scale=path==0?.25f:path==1?1.f:path==2?.75f+step*.375f:5.f;
            float dx=(step-2)*.375f,dy=(step-2)*-.25f;
            Vertex q[4];make_quad(q,(Grid){512,128});
            for(int k=0;k<4;k++) {
                q[k].u=.5f+(q[k].u-.5f)*scale+dx/512;
                q[k].v=.5f+(q[k].v-.5f)*scale+dy/128;
            }
            metal_transform(view,step,light,0);
            draw(q,0,0,LIT,scratch.lit);
            if(t==5) {
                REQUIRE(!memcmp(first,scratch.lit,sizeof(first)));
                continue;
            }
            if(t==0)memcpy(first,scratch.lit,sizeof(first));
            if(!v)memcpy(baseline[t],scratch.lit,sizeof(first));
            /* The smallest footprint in path 3 is 2.5 texels per pixel.
               Every read should have left the only modified level. */
            if(path==3)REQUIRE(!memcmp(scratch.lit,baseline[t],sizeof(first)));
            for(int j=0;j<MAREA;j++) {
                int i=(128+j/MSIDE)*SIDE+128+j%MSIDE;
                DWORD p=scratch.lit[i];
                REQUIRE((p>>24)==(baseline[t][i]>>24));
                changed[v]+=p!=baseline[t][i];
                y[t][j]=(BYTE)pulse_luma(p);
            }
        }
        for(int s=0;s<3;s++)for(int j=0;j<MAREA;j++) {
            unsigned h=pulse_height(y[s][j],y[s+1][j],y[s+2][j]);
            pulse_record(&stat[v],h);
            if(h>=8)hits[s*MAREA+j]|=(BYTE)(1u<<v);
        }
    }
    for(int i=0;i<MEASURED;i++)++bins[hits[i]];
    free(hits);
    REQUIRE(fprintf(out,"{\"projection\":%d,\"path\":%d,\"light\":%d,\"changed\":[%u,%u,%u,%u],\"stats\":[",
                    view,path,light,changed[0],changed[1],changed[2],changed[3])>0);
    for(int v=0;v<4;v++)
        REQUIRE(fprintf(out,"%s[%u,%u,%u]",v?",":"",stat[v].count,stat[v].sum,stat[v].peak)>0);
    REQUIRE(fprintf(out,"],\"bins\":[")>0);
    for(int j=0;j<16;j++)REQUIRE(fprintf(out,"%s%u",j?",":"",bins[j])>0);
    REQUIRE(fprintf(out,"]}\n")>0);
}

static void run_metal(Pair pair,Map maps[2][2]) {
    REQUIRE(pair.diffuse==0xe8a3f3e4u && pair.normal==0xefd0a900u && pair.tail==1);
    for(int v=0;v<2;v++)for(int k=0;k<2;k++)
        REQUIRE(maps[v][k].format==D3DFMT_DXT1 && maps[v][k].w==512 && maps[v][k].h==128);
    IDirect3DPixelShader9 *prior=NULL,*dual=NULL;
    OK(IDirect3DDevice9_GetPixelShader(dev,&prior));
    OK(IDirect3DDevice9_CreatePixelShader(dev,metal_code,&dual));
    OK(IDirect3DDevice9_SetPixelShader(dev,dual));
    metal_reference(maps);
    FILE *out=fopen("metal.jsonl","w");
    REQUIRE(out);
    for(int j=0;j<2;j++) {
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
    for(int view=0;view<4;view++)for(int path=0;path<4;path++)for(int light=0;light<3;light++)
        metal_frames(maps,view,path,light,out);
    REQUIRE(fclose(out)==0);
    OK(IDirect3DDevice9_SetPixelShader(dev,prior));
    IDirect3DPixelShader9_Release(prior);
    IDirect3DPixelShader9_Release(dual);
}
