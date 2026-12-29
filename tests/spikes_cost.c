/* Feed this program the --write output from the previous release of
   pebble_cpu.c built with the same compiler, platform and options. */
#define main pebble_main
#include "pebble_cpu.c"
#undef main

int main(int argc,char **argv) {
    CHECK(argc==2);
    FILE *f=fopen(argv[1],"rb");
    CHECK(f);
    unsigned plants[3]={0},rocks=0,flowers=0;
    for(int mixed=1;mixed>=0;mixed--){
        int rows=mixed?152:80,count=20*rows,start=count*5,n=rows*5;
        double cost[2]={0};
        for(int cell=0;cell<CELLS;cell++){
            int cx=cell%6+(mixed?-3:3),cy=cell/6-2;
            NdRoot roots[ND_LIMIT];
            seed(cx,cy,mixed,count,roots);
            V head[SEED];
            CHECK(fread(head,sizeof head,1,f)==1 && !memcmp(head,buf,sizeof head));
            CHECK(fread(reference,sizeof(V),n,f)==(size_t)n);
            for(int j=0;j<2;j++){
                /* Alternate which side pays cold-start costs. */
                int mode=j^(cell&1);
                ndSpikesEnabled=mode;
                CHECK(ndBuild(buf,ND_BUFFER,count,cx,cy,world)==rows);
                cost[mode]+=timing(count,cx,cy,rows);
                CHECK(!memcmp(buf,original,start*sizeof(V)));
                CHECK(!memcmp(buf+start+n,original+start+n,sizeof buf-(start+n)*sizeof(V)));
                int at=0;
                for(int k=0;k<ND_LIMIT;k++){
                    NdRoot *r=roots+k;
                    int len=5*(r->blossom?ND_FLOWER:ND_PEBBLE);
                    CHECK(at+len<=n);
                    int heads=ndSpikes(r);
                    CHECK((memcmp(buf+start+at,reference+at,len*sizeof(V))!=0)==(heads>0));
                    if(mode){
                        if(ndIsHerb(r))plants[heads]++;
                        else if(r->blossom)flowers++;
                        else rocks++;
                    }
                    at+=len;
                }
                CHECK(at==n);
            }
        }
        printf("%s mean_cell_us off=%.3f on=%.3f\n",mixed?"mixed":"rock",cost[0]/CELLS,cost[1]/CELLS);
    }
    CHECK(rocks==576 && plants[0]+plants[1]+plants[2]+flowers==192 && plants[1] && plants[2]);
    CHECK(fgetc(f)==EOF && feof(f) && !ferror(f));
    CHECK(!fclose(f));
    printf("unchanged rocks=%u flowers=%u herbs=%u changed single=%u double=%u\n",
           rocks,flowers,plants[0],plants[1],plants[2]);
    return 0;
}
