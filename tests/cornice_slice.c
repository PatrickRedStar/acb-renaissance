/* Export local model-space cuts of exactly the two swFace meshes used
   in the checks. No color maps or geometry leave the local laboratory. */
#define main check_lip
#include "cornice_lip.c"
#undef main

static void cuts(FILE *out,const SwVertex *v,int version) {
    double pitch=(plan.hi[0]-plan.lo[0])/CUTS;
    for(int q=0;q<CUTS;q++) {
        double at=plan.lo[0]+pitch*(q+.5);
        /* Only the first pair of triangles in each column is needed
           for this 40 mm window. Their height is over 160 mm. */
        for(int t=0;t<2*NX*plan.ipf;t+=3){
            double hit[2][3];
            int n=0;
            for(int j=0;j<3;j++){
                const SwVertex *a=v+indices[t+j],*b=v+indices[t+(j+1)%3];
                if(a->p[0]>b->p[0]){const SwVertex *s=a;a=b;b=s;}
                if(at<a->p[0] || at>=b->p[0]) continue;
                assert(n<2);
                double s=(at-a->p[0])/((double)b->p[0]-a->p[0]);
                double base=1000*(top-((1-s)*a->p[1]+s*b->p[1]));
                hit[n][0]=base;
                hit[n][1]=base-1000*((1-s)*a->delta[1]+s*b->delta[1]);
                hit[n][2]=-1000*((1-s)*a->delta[2]+s*b->delta[2]);
                n++;
            }
            if(!n)continue;
            assert(n==2);
            if(hit[0][0]>42 && hit[1][0]>42) continue;
            fprintf(out,"%d,%d",version,q);
            for(int j=0;j<2;j++)for(int k=0;k<3;k++)fprintf(out,",%.9f",hit[j][k]);
            fputc('\n',out);
        }
    }
}

int main(int argc,char **argv){
    assert(argc==3);
    int real=strcmp(argv[1],"--synthetic")!=0;
    if(real)load(argv[1],0x99ec77c0u);
    else memset(map,240,sizeof map);
    probe(real?"HD01":"supported",0,1);
    FILE *out=fopen(argv[2],"wx");
    assert(out);
    fprintf(out,"cornice,1,%d,%u,%s\n",CUTS,projected,real?"local":"synthetic");
    cuts(out,control,0);
    cuts(out,vertices,1);
    assert(!ferror(out) && !fclose(out));
}
