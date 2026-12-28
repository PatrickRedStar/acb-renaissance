/* Private model preview. A single chart and topology are shared by both
   passes. Only the sampled heights differ between the two Trim 02 meshes. */
#include "profile_grid.h"

static void build(float amplitude) {
    for(int f=0;f<(int)mesh.faces;f++)
        assert(!swFace(&mesh,&plan,map,f,amplitude,vertices+plan.vpf*f,indices+plan.ipf*f));
}
static double height(int i) {
    const SwVertex *v=vertices+i;
    double h=-1000.*v->delta[2];
    assert(!v->delta[0] && !v->delta[1] && h>=0 && h<4.001);
    return h;
}

int main(int argc,char **argv) {
    int trim=argc==3 && !strcmp(argv[2],"--rtrim");
    if(argc!=2 && !trim) return 64;
    int k=trim ? swClass(0xa1afe833u,0xc28cbda0u) : swClass(0xa6ad4fdbu,0x5df42f6cu);
    assert(k>=0 && swMat[k].form==SW_CORNICE && swMat[k].height==.004f);
    chart(trim?9:23,trim?7:12);
    if(trim) {
        assert(mesh.faces==126 && plan.div==21);
        assert(plan.vertices==31878 && plan.indices==55566*3);
    } else {
        assert(mesh.faces==552 && plan.vertices==552*55 && plan.indices==44712*3);
    }
    swPrepareTilt(&mesh,&plan,gradient);
    load(argv[1],swMat[k].key);
    build(swMat[k].height);
    printf("{\"v\":[");
    double peak=0;
    for(int i=0;i<plan.vertices;i++) {
        const SwVertex *v=vertices+i;
        double h=height(i);
        if(h>peak) peak=h;
        printf("%s%.6f,%.6f,%.6f",i?",":"",1000.*v->p[0],1000.*v->p[1],h);
    }
    assert(peak>(trim?0.:3.9));
    printf("],\"i\":[");
    for(int j=0;j<plan.indices;j++) {
        assert(indices[j]<plan.vertices);
        printf("%s%u",j?",":"",(unsigned)indices[j]);
    }
    if(trim) {
        static SwU16 original[SW_NI];
        static float xyz[SW_NV][3];
        memcpy(original,indices,plan.indices*sizeof(*indices));
        for(int i=0;i<plan.vertices;i++) {
            xyz[i][0]=vertices[i].p[0]; xyz[i][1]=vertices[i].p[1]; xyz[i][2]=vertices[i].delta[2];
        }
        raw_map(argv[1],swMat[k].key);
        build(swMat[k].height);
        assert(!memcmp(original,indices,plan.indices*sizeof(*indices)));
        printf("],\"r\":[");
        int changed=0;
        for(int i=0;i<plan.vertices;i++) {
            assert(vertices[i].p[0]==xyz[i][0] && vertices[i].p[1]==xyz[i][1]);
            changed+=vertices[i].delta[2]!=xyz[i][2];
            printf("%s%.6f",i?",":"",height(i));
        }
        assert(changed);
    }
    puts("]}");
    return ferror(stdout)!=0;
}
