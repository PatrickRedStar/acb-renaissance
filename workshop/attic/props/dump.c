#define main main_
#include "test_props.c"
#undef main
#include <time.h>
int main(void){ FILE*f=fopen("meshes.bin","wb"); for(int k=0;k<PR_DRAPE;k++)for(int c=0;c<2;c++){PrMesh m={v,ix,nn,0,0,0};if(k<PR_KINDS)prBuild(&m,k,c);else{double z=0;struct timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);prBuildHung(&m,k,c);clock_gettime(CLOCK_MONOTONIC,&b);printf("mesh %d %d: %.0f us\n",k,c,(b.tv_nsec-a.tv_nsec)/1e3);}int h[3]={m.nv,m.nt,m.solid};fwrite(h,4,3,f);fwrite(v,32,m.nv,f);fwrite(ix,6,m.nt,f);}fclose(f);
 struct timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);PrMesh m={v,ix,nn,0,0,0};prBuild(&m,0,0);clock_gettime(CLOCK_MONOTONIC,&b);printf("build %.0f us\n",(b.tv_nsec-a.tv_nsec)/1e3);}
