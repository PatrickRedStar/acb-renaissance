/* Include after check() in a separate copy of dressing_gpu.c. Call once
   for each root, after uploading rows at FIRST. Keep the fixture's white
   PS, grass VS, index layout, full viewport, target, copy and D24S8.
   The caller opens the CSV and writes this header once:
   label,root,axis,step,meters,fade,visible,gained,lost,top,pulses,z_front,z_back,z_both

   <label>-masks.bin: axis 1 at 4 and 6 m, then axis 2 at 4 and 6 m.
   Each mask is 192x192, cropped at (224,416) in the 640x640 target.
   <label>-large.bin: axis 1, then axis 2 at 1600 px/m with no burial.
   Each mask is 640x640. Both files are top-down bytes, 0 or 255.
   z_* are an independent level-camera depth probe per azimuth, repeated
   on all 65 rows. Front and back both include the overlapping pixels. */
enum { SG_N=192, SG_X=(SIDE-SG_N)/2, SG_Y=GROUND-144, SG_AREA=SG_N*SG_N };
enum { SG_MASK, SG_ALL, SG_FRONT, SG_BACK };
_Static_assert(SIDE==640 && SG_X==224 && SG_Y==416,"scatter mask coordinates");

/* Orthographic crop matched to the root's distance. The two screen-right
   axes are perpendicular. For axis 2 pitch the camera down atan(1/4).
   In silhouette mode the D3D near clip plane is the soil, even with pitch.
   In depth mode use a level camera and project the horizontal distance
   along the line of sight instead. The root then lies at depth 0.5. */
static void scatterView(const NdRoot *r,int axis,float scale,int depth) {
    float u=axis==1?.8f:-.6f,v=axis==1?.6f:.8f;
    float s=axis==2 && !depth?.242535625f:0.f;
    float c=axis==2 && !depth?.970142500f:1.f;
    float m[16]={scale*u,scale*v,0,0,
                 -scale*v*s,scale*u*s,scale*c,-.75f,
                 0,0,2,0, 0,0,0,1};
    if(depth) {
        m[8]=-2*v; m[9]=2*u; m[10]=0; m[11]=.5f;
    }
    for(int k=0;k<12;k+=4)
        m[k+3]-=m[k]*r->x+m[k+1]*r->y+m[k+2]*r->z;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,m,4));
}

static Shape scatterRead(int rows,float fade,int part,IDirect3DSurface9 *tile,
                         IDirect3DSurface9 *cpu,BYTE *mask) {
    const float cv[]={0,0,-.415f*fade,0};
    const int side=tile?SG_N:SIDE;
    const float clearZ=part==SG_FRONT || part==SG_BACK?.5f:1.f;
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,240,cv,1));
    OK(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,clearZ,0));
    if(part==SG_BACK) OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,D3DCMP_GREATER));
    OK(IDirect3DDevice9_BeginScene(d));
    OK(IDirect3DDevice9_DrawIndexedPrimitive(d,D3DPT_TRIANGLELIST,FIRST,0,5*rows,0,3*rows));
    OK(IDirect3DDevice9_EndScene(d));
    if(part==SG_BACK) OK(IDirect3DDevice9_SetRenderState(d,D3DRS_ZFUNC,D3DCMP_LESSEQUAL));
    if(tile) {
        const RECT area={SG_X,SG_Y,SG_X+SG_N,SG_Y+SG_N};
        OK(IDirect3DDevice9_StretchRect(d,target,&area,tile,NULL,D3DTEXF_NONE));
    }
    OK(IDirect3DDevice9_GetRenderTargetData(d,tile?tile:target,cpu));
    D3DLOCKED_RECT lock;
    OK(IDirect3DSurface9_LockRect(cpu,&lock,NULL,D3DLOCK_READONLY));
    Shape result={0,SIDE};
    for(int y=0;y<side;y++) {
        const DWORD *line=(const DWORD*)((const BYTE*)lock.pBits+lock.Pitch*y);
        for(int x=0;x<side;x++) {
            DWORD rgb=line[x]&0xffffff;
            REQUIRE(!rgb || rgb==0xffffff);
            /* The level depth probe ignores the soil row and everything
               below it. The pitched silhouette must use the VS clip plane. */
            if(part!=SG_MASK && y>=GROUND) rgb=0;
            mask[y*side+x]=(BYTE)(rgb?255:0);
            if(rgb) {
                REQUIRE(x>0 && x<side-1 && y>0 && y<side-1);
                if(!result.pixels++) result.top=y+(tile?SG_Y:0);
            }
        }
    }
    OK(IDirect3DSurface9_UnlockRect(cpu));
    return result;
}

static FILE *scatterFile(const char *label,const char *suffix) {
    char path[96];
    int n=snprintf(path,sizeof(path),"%s-%s.bin",label,suffix);
    REQUIRE(n>0 && n<(int)sizeof(path));
    FILE *f=fopen(path,"wb");
    REQUIRE(f);
    return f;
}

static void scatterProbe(FILE *csv,const char *label,const NdRoot *root,int rows) {
    static BYTE large[SIDE*SIDE],all[SIDE*SIDE],front[SIDE*SIDE],back[SIDE*SIDE];
    static BYTE history[3][SG_AREA],first[SG_AREA];
    const char *savedName=name;
    REQUIRE(csv && root && label && *label && rows>0 && rows<=ND_FLOWER);
    REQUIRE(strspn(label,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==strlen(label));
    name=label;
    DWORD state;
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZENABLE,&state));
    REQUIRE(state==D3DZB_TRUE);
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZWRITEENABLE,&state));
    REQUIRE(state);
    OK(IDirect3DDevice9_GetRenderState(d,D3DRS_ZFUNC,&state));
    REQUIRE(state==D3DCMP_LESSEQUAL);
    IDirect3DSurface9 *ds,*tile,*cpu;
    D3DSURFACE_DESC info;
    OK(IDirect3DDevice9_GetDepthStencilSurface(d,&ds));
    OK(IDirect3DSurface9_GetDesc(ds,&info));
    IDirect3DSurface9_Release(ds);
    REQUIRE(info.Format==D3DFMT_D24S8 && info.MultiSampleType==D3DMULTISAMPLE_NONE);
    float savedView[16],savedFade[4];
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,0,savedView,4));
    OK(IDirect3DDevice9_GetVertexShaderConstantF(d,240,savedFade,1));
    OK(IDirect3DDevice9_CreateRenderTarget(d,SG_N,SG_N,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,
                                         0,FALSE,&tile,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(d,SG_N,SG_N,D3DFMT_A8R8G8B8,
                                                   D3DPOOL_SYSTEMMEM,&cpu,NULL));
    FILE *masks=scatterFile(label,"masks"),*closeups=scatterFile(label,"large");
    for(int axis=1;axis<=2;axis++) {
        /* Disjoint depth intervals can project onto the same pixel.
           Their union must reproduce the unsplit depth draw exactly. */
        scatterView(root,axis,3200.f/SIDE,1);
        Shape whole=scatterRead(rows,0,SG_ALL,NULL,copy,all);
        Shape nearSide=scatterRead(rows,0,SG_FRONT,NULL,copy,front);
        Shape farSide=scatterRead(rows,0,SG_BACK,NULL,copy,back);
        unsigned both=0;
        for(int j=0;j<SIDE*SIDE;j++) {
            REQUIRE((front[j]|back[j])==all[j]);
            both+=front[j] && back[j];
        }
        REQUIRE(nearSide.pixels && farSide.pixels);
        REQUIRE(nearSide.pixels+farSide.pixels==whole.pixels+both);
        scatterView(root,axis,3200.f/SIDE,0);
        Shape close=scatterRead(rows,0,SG_MASK,NULL,copy,large);
        REQUIRE(close.pixels && fwrite(large,1,sizeof(large),closeups)==sizeof(large));

        unsigned last=0;
        float lastFade=0;
        for(int i=0;i<=64;i++) {
            float meters=4.f+i/16.f,fade=ndFade(meters,1.f);
            REQUIRE(fade>=lastFade && fade<=1.f);
            scatterView(root,axis,2494.f/(SIDE*meters),0);
            BYTE *older=history[(i+1)%3],*prev=history[(i+2)%3],*now=history[i%3];
            Shape shot=scatterRead(rows,fade,SG_MASK,tile,cpu,now);
            if(!i) {
                REQUIRE(fade==0 && shot.pixels);
                memcpy(first,now,SG_AREA);
            }
            if(i==32) REQUIRE(fade==.5f && shot.pixels);
            if(fade==1.f) REQUIRE(!shot.pixels);
            if(i==0 || i==32) REQUIRE(fwrite(now,1,SG_AREA,masks)==SG_AREA);
            unsigned gained=0,lost=0,pulses=0;
            if(i) {
                for(int j=0;j<SG_AREA;j++) {
                    gained+=now[j] && !prev[j];
                    lost+=prev[j] && !now[j];
                    pulses+=i>=2 && older[j]==now[j] && prev[j]!=now[j];
                }
                REQUIRE(last+gained==shot.pixels+lost);
            }
            REQUIRE(fprintf(csv,"%s,%08lx,%d,%d,%.4f,%.8f,%u,%u,%u,%d,%u,%u,%u,%u\n",
                    label,(unsigned long)root->hash,axis,i,meters,fade,shot.pixels,
                    gained,lost,shot.top,pulses,nearSide.pixels,farSide.pixels,both)>0);
            last=shot.pixels;
            lastFade=fade;
        }
        REQUIRE(!last && lastFade==1.f);
        /* Re-enter after complete burial, testing every pixel at both scales. */
        scatterView(root,axis,2494.f/(SIDE*4.f),0);
        scatterRead(rows,0,SG_MASK,tile,cpu,history[0]);
        REQUIRE(!memcmp(first,history[0],SG_AREA));
        scatterView(root,axis,3200.f/SIDE,0);
        scatterRead(rows,0,SG_MASK,NULL,copy,all);
        REQUIRE(!memcmp(large,all,sizeof(large)));
    }
    REQUIRE(fclose(masks)==0);
    REQUIRE(fclose(closeups)==0);
    IDirect3DSurface9_Release(cpu);
    IDirect3DSurface9_Release(tile);
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,0,savedView,4));
    OK(IDirect3DDevice9_SetVertexShaderConstantF(d,240,savedFade,1));
    name=savedName;
}

/* Balanced pairs. The first eight of each kind are selected by a fixed
   permutation of the candidate lattice, before looking at any images. */
static void scatterSeries(void) {
    FILE *csv=fopen("spikes.csv","wb");
    REQUIRE(csv && fputs("label,root,axis,step,meters,fade,visible,gained,lost,top,pulses,z_front,z_back,z_both\n",csv)>=0);
    int count[2]={0};
    for(unsigned i=0;i<1048576u && count[0]+count[1]<16;i++){
        unsigned pos=(i*174317u+8401u)&1048575u;
        float x=((pos%1024)+.25f)/256.f,y=((pos/1024)+.25f)/256.f;
        V data[CAPACITY]={0},old[5*ND_FLOWER];
        for(int j=0;j<FIRST;j++)
            data[j]=(V){{(x+(j%5&1?.005f:-.005f))*262136.f,y*262136.f,
                       (j%5==4?.212f:-.015f)*262136.f},0xb1fe7f7f,0x337f7ffe,
                       0xffe6d3bc,0x663344ab,0x93950000};
        NdRoot root;
        if(ndRoot(&root,data,0,0)<0) continue;
        int heads=ndSpikes(&root);
        if(!heads || count[heads-1]==8) continue;
        int id=2*count[heads-1]+heads;
        count[heads-1]++;
        for(int mode=0;mode<2;mode++){
            ndSpikesEnabled=mode;
            REQUIRE(ndSpikes(&root)==mode*heads);
            int rows=ndBuild(data,CAPACITY,ND_MIN_GRASS,0,0,world);
            REQUIRE(rows==ND_FLOWER && ndFits(ND_MIN_GRASS,rows,0,CAPACITY));
            if(!mode) memcpy(old,data+FIRST,sizeof old);
            else REQUIRE(memcmp(old,data+FIRST,sizeof old));
            void *p;
            OK(IDirect3DVertexBuffer9_Lock(vb,0,0,&p,0));
            memcpy(p,data,sizeof(data));
            OK(IDirect3DVertexBuffer9_Unlock(vb));
            char label[32];
            int n=snprintf(label,sizeof(label),"%s-%02d",mode?"new":"old",id);
            REQUIRE(n>0 && n<(int)sizeof(label));
            scatterProbe(csv,label,&root,rows);
        }
    }
    REQUIRE(count[0]==8 && count[1]==8 && fclose(csv)==0);
}
