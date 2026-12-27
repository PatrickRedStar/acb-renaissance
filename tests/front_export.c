/* Private companion to front_angles.c. Use the same chart, height mip
   and topology. Send the actual triangle mesh only to a local viewer. */
#include "profile_grid.h"

int main(int argc,char **argv) {
    if(argc!=2) return 64;
    int k=swClass(0xa6ad4fdbu,0x5df42f6cu);
    assert(k>=0 && swMat[k].form==SW_CORNICE && swMat[k].height==.004f);
    load(argv[1],swMat[k].key);
    chart(23,12);
    assert(mesh.faces==552 && plan.indices==44712*3);
    swPrepareTilt(&mesh,&plan,gradient);
    for(int f=0;f<(int)mesh.faces;f++)
        assert(!swFace(&mesh,&plan,map,f,swMat[k].height,vertices+plan.vpf*f,indices+plan.ipf*f));
    printf("{\"v\":[");
    double peak=0;
    for(int i=0;i<plan.vertices;i++) {
        const SwVertex *v=vertices+i;
        double h=-1000.*v->delta[2];
        assert(!v->delta[0] && !v->delta[1] && h>=0 && h<4.001);
        if(h>peak) peak=h;
        printf("%s%.6f,%.6f,%.6f",i?",":"",1000.*v->p[0],1000.*v->p[1],h);
    }
    assert(peak>3.9);
    printf("],\"i\":[");
    for(int j=0;j<plan.indices;j++) {
        assert(indices[j]<plan.vertices);
        printf("%s%u",j?",":"",(unsigned)indices[j]);
    }
    puts("]}");
    return ferror(stdout)!=0;
}
