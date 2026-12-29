/* Private factorial experiment. Bit 0 selects the new diffuse, bit 1 the
   new normal. All four combinations use the same GPU shader, UV and LOD.
   Keep the first two views aligned with the standard run_motion fixture. */
static void mix_sampler(D3DTEXTUREFILTERTYPE filter) {
    for(int j=0;j<2;j++) {
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,filter));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,filter));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,filter));
    }
}

static void mix_frames(Grid grid,int ag,int view,int path,Pulse *stat,
                       BYTE hits[MEASURED],unsigned bit) {
    static BYTE y[5][MAREA];
    static DWORD first[PIXELS];
    int cross=view==1;
    for(int t=0;t<=5;t++) {
        int step=t%5;
        float zoom=path==1?fminf(2.828427f,fminf(grid.w,grid.h)/268.f):1.f;
        float level=path==1?1.5f:path==2?.5f+.5f*step:0.f;
        float phase=path==2?0.f:(float)(step-2);
        if(cross && path==2)level-=.25f;
        float du=cross?.21f*(1.f-268*zoom/grid.w):0.f;
        float dv=cross?-.18f*(1.f-268*zoom/grid.h):0.f;
        float dx=cross?.3f:.4f,dy=cross?-.4f:.3f;
        if(view==2) {
            /* Opposite quadrant. A 260-wide crop still contains the inner
               256 plus the full motion, and permits a nonzero offset even
               when the 268-wide zoom guard limits the smaller dimension. */
            du=-.24f*(1.f-260*zoom/grid.w);
            dv= .19f*(1.f-260*zoom/grid.h);
            dx=-.48f; dy=.14f;
            if(path==2)level+=.125f;
        }
        Vertex q[4];make_quad(q,grid);
        for(int i=0;i<4;i++) {
            q[i].u=.5f+du+zoom*(q[i].u-.5f+dx*phase/grid.w);
            q[i].v=.5f+dv+zoom*(q[i].v-.5f+dy*phase/grid.h);
        }
        draw(q,level,ag,LIT,scratch.lit);
        if(!t)memcpy(first,scratch.lit,sizeof first);
        if(t==5) {
            REQUIRE(!memcmp(first,scratch.lit,sizeof first));
            break;
        }
        for(int row=0;row<MSIDE;row++)for(int col=0;col<MSIDE;col++) {
            int start=(SIDE-MSIDE)/2;
            y[t][row*MSIDE+col]=(BYTE)pulse_luma(scratch.lit[(start+row)*SIDE+start+col]);
        }
    }
    for(int step=0;step<3;step++)for(int k=0;k<MAREA;k++) {
        unsigned amp=pulse_height(y[step][k],y[step+1][k],y[step+2][k]);
        pulse_record(stat,amp);
        if(amp>=8) hits[step*MAREA+k]|=(BYTE)bit;
    }
}

static void run_mix(Pair pair, Map maps[2][2]) {
    static const char *views[]={"motion","cross","test"};
    static const char *paths[]={"near","mid","mip"};
    static BYTE hits[MEASURED];
    static int started;
    FILE *report=fopen("mix.jsonl",started?"a":"w");
    REQUIRE(report);
    started=1;
    Grid grid=sampling_grid(&maps[0][0],&maps[0][1]);
    int ag=maps[0][1].format==D3DFMT_DXT5;
    mix_sampler(D3DTEXF_LINEAR);
    for(int view=0;view<3;view++)for(int path=0;path<3;path++) {
        Pulse stat[4]={{0}};
        unsigned bins[16]={0};
        memset(hits,0,sizeof hits);
        for(unsigned b=0;b<4;b++) {
            /* b=0 base, 1 color, 2 normal, 3 trial. */
            for(int j=0;j<2;j++) {
                Texture *tex=maps[(b>>j)&1u][j].texture;
                OK(IDirect3DDevice9_SetTexture(dev,j,(IDirect3DBaseTexture9*)tex));
            }
            mix_frames(grid,ag,view,path,&stat[b],hits,1u<<b);
        }
        for(int k=0;k<MEASURED;k++)bins[hits[k]]++;
        REQUIRE(fprintf(report,
            "{\"diffuse\":\"%08lx\",\"normal\":\"%08lx\",\"view\":\"%s\",\"path\":\"%s\","
            "\"samples\":%d,\"stats\":[",pair.diffuse,pair.normal,views[view],paths[path],MEASURED)>0);
        for(unsigned b=0;b<4;b++) {
            unsigned count=0;
            for(unsigned i=0;i<16;i++)if(i&(1u<<b))count+=bins[i];
            REQUIRE(count==stat[b].count);
            REQUIRE(fprintf(report,"%s[%u,%u,%u]",b?",":"",stat[b].count,stat[b].sum,stat[b].peak)>0);
        }
        REQUIRE(fputs("],\"bins\":[",report)>=0);
        for(unsigned i=0;i<16;i++)REQUIRE(fprintf(report,"%s%u",i?",":"",bins[i])>0);
        REQUIRE(fputs("],\"repeat_changed\":0}\n",report)>=0);
    }
    mix_sampler(D3DTEXF_POINT);
    REQUIRE(fclose(report)==0);
}
