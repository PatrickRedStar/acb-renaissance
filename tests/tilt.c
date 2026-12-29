/* CPU-only tangent-space checks on a synthetic, two-triangle square. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../next/surfaces/stone_mesh.h"

static int cases, seams, edges, profile;
#define CHECK(x) do { if(!(x)) { \
    fprintf(stderr,"tilt case %d profile %d line %d: %s\n",cases,profile,__LINE__,#x); \
    exit(1); } } while(0)

enum { STONE, ROOF, DOOR, FRAME, ORNAMENT, CASTLE };
enum { GOOD, FLAT, COLLAPSED, COLLINEAR, NO_TANGENT, BENT_UV };
enum { S=SW_SIDE };
static SwInput mesh;
static SwGrad grad[SW_LIMIT];
static SwU8 map[S*S];
static SwVertex raw[2*SW_VPF], tilted[2*SW_VPF];
static SwU16 original[2*SW_IPF], indices[2*SW_IPF];

/* X and Y span the surface. The two planes have normals +Z and -Y.
   The frame rotation is independent of the UV rotation and reflection. */
static const int frame[][2]={{1,0},{0,1},{-1,0},{0,-1}};
static void square(int wall,int rotation,int swap,int flipU,int flipV,int mode) {
    mesh=(SwInput){.count=4,.faces=2,.ix={0,1,2,2,1,3}};
    for(int i=0;i<4;i++){
        SwVertex *v=&mesh.v[i];
        int x=i&1,y=i>>1;
        v->p[0]=(float)x;
        v->p[1+wall]=(float)y;
        v->p[3]=wall ? -1.f : 1.f;
        memset(v->normal,127,3);
        memset(v->tangent,127,3);
        v->normal[2-wall]=wall ? 0 : 254;
        if(mode!=NO_TANGENT){
            v->tangent[0]=(SwU8)(127+127*frame[rotation][0]);
            v->tangent[1+wall]=(SwU8)(127+127*frame[rotation][1]);
        }
        v->normal[3]=37;
        v->tangent[3]=211;
        v->light=.25f+.125f*i;
        v->color[1]=(SwU8)(32*i);
        v->color[3]=255;
        /* Stay clear of the repeating map boundary. A negative U checks wrap. */
        v->uv[0]=(-128+flipU*((swap?y:x)-.5f)*96)/(16*S);
        v->uv[1]=(128+flipV*((swap?x:y)-.5f)*96)/(16*S);
        if(mode==COLLAPSED) v->uv[0]=v->uv[1]=.03125f;
        if(mode==COLLINEAR) v->uv[1]=v->uv[0];
        if(mode==BENT_UV && i==3) v->uv[0]+=.004f;
    }
}

/* Rise by one byte per texel across the middle of the height field. */
static void field(int du,int dv) {
    for(int y=0;y<S;y++) for(int x=0;x<S;x++){
        int h=171+du*(x-S/2)+dv*(y-S/2);
        map[y*S+x]=(SwU8)(h>255?255:h<0?0:h);
    }
}
static float slope(SwU8 packed) {
    CHECK(packed<=254);
    return ((int)packed-127)*(.20f/127.f);
}
static void direction(float tilt,int rise) {
    if(!rise) CHECK(tilt==0);
    else CHECK(tilt*rise<0);
}

/* Run with and without the prepared gradient. Only the two packed
   components may change, even on a tile whose lip reshapes vertices. */
static float verify(int wall,int mode,float amp,int alongT,int alongB) {
    ++cases;
    SwPlan plan={0};
    CHECK(swPlan(&mesh,&plan));
    CHECK(plan.div==SW_DIV && plan.vpf==SW_VPF && plan.ipf==SW_IPF);
    CHECK(swDist2(&plan,mesh.v[0].p)==0);
    plan.courses=profile==ROOF;
    plan.panels=profile==DOOR;
    plan.trim=profile>=FRAME ? profile-FRAME+1 : 0;
    int lips=0;
    for(int f=0;f<2;f++)
        lips+=swFace(&mesh,&plan,map,f,amp,raw+f*SW_VPF,original+f*SW_IPF);
    if(profile==ROOF && amp>0) CHECK(lips>0);
    swPrepareTilt(&mesh,&plan,grad);
    /* Reverse the face order so comparisons do not rely on cached edges. */
    for(int f=1;f>=0;f--)
        swFace(&mesh,&plan,map,f,amp,tilted+f*SW_VPF,indices+f*SW_IPF);
    CHECK(!memcmp(original,indices,sizeof(indices)));
    const SwVertex *diagonal[SW_DIV+1]={0};
    int pairs=0,open=0,changed=0,samples=0;
    float center=0;
    int neutral=mode==FLAT || mode==COLLAPSED || mode==COLLINEAR ||
                mode==NO_TANGENT || amp==0;
    for(int i=0;i<2*SW_VPF;i++){
        const SwVertex *v=&tilted[i];
        SwVertex copy=*v;
        CHECK(raw[i].normal[3]==37 && raw[i].tangent[3]==211);
        copy.normal[3]=37;
        copy.tangent[3]=211;
        CHECK(!memcmp(&copy,raw+i,sizeof(copy)));
        float u=v->p[0],w=v->p[1+wall];
        float t=slope(v->normal[3]),b=slope(v->tangent[3]);
        int boundary=u<1e-6f || w<1e-6f || u>1-1e-6f || w>1-1e-6f;
        open+=boundary;
        changed+=t!=0 || b!=0;
        if(neutral || boundary) CHECK(t==0 && b==0);
        if(fabsf(u+w-1)<1e-6f){
            int j=(int)lroundf(u*SW_DIV);
            CHECK(j>=0 && j<=SW_DIV);
            if(diagonal[j]){
                CHECK(!memcmp(diagonal[j],v,sizeof(*v)));
                pairs++;
            } else diagonal[j]=v;
        }
        if(fabsf(u-.5f)<1e-6f && fabsf(w-.5f)<1e-6f){
            if(profile==STONE && mode==GOOD && amp>0){
                direction(t,alongT);
                direction(b,alongB);
            }
            center=fabsf(t)+fabsf(b);
            samples++;
        }
    }
    CHECK(samples==2 && pairs==SW_DIV+1 && open==4*SW_DIV+2);
    CHECK(neutral ? changed==0 : changed>0);
    seams+=pairs;
    edges+=open;
    return center;
}

static void check_trim_filter(void) {
    static SwU8 src[S*S];
    unsigned seed=1;
    for (int i=0;i<S*S;i++) {
        seed=seed*1664525u+1013904223u;
        src[i]=(SwU8)(seed>>24);
    }
    memcpy(map,src,sizeof map);
    swPrepareMap(0x5df42f6cu,map);
    CHECK(!memcmp(map,src,sizeof map));
    swPrepareMap(0xc28cbda0u,map);
    for (int y=0;y<S;y++) for (int x=0;x<S;x++) {
        int n=0;
        for (int a=-1;a<=1;a++) for (int b=-1;b<=1;b++)
            n+=src[((y+a+S)%S)*S+(x+b+S)%S]*(a?1:2)*(b?1:2);
        CHECK(map[y*S+x]==(n+8)/16);
    }
    memset(map,255,sizeof map);
    swPrepareMap(0xc28cbda0u,map);
    for (int i=0;i<S*S;i++) CHECK(map[i]==255);
}
static void check_tile_filter(void) {
    /* A constant clay strip gets a rounded front and a recessed seat.
       The mask must not change the shadow channel or the joint. */
    memset(map,180,sizeof map);
    for(int y=0;y<S;y++){
        map[y*S+5]=96;
        map[y*S+6]=0;
        map[y*S+7]=41;
    }
    swPrepareMap(0xfc1f7b74u,map);
    for(int y=0;y<S;y++){
        CHECK(map[y*S+5]==96 && map[y*S+6]==0 && map[y*S+7]==41);
        if(y>=64)CHECK(!memcmp(map+y*S,map+(y-64)*S,S));
        if((y&63)<4 || (y&63)>59)CHECK(map[y*S+4]==180 && map[y*S+8]==180);
        if((y&63)==12)CHECK(map[y*S]>180);
        if((y&63)==33)CHECK(map[y*S]==156);
    }
    /* A cyclic one-column shift must be independent of row boundaries. */
    static SwU8 a[S*S];
    for(int i=0;i<S*S;i++)a[i]=(SwU8)(i*151u+i/713);
    for(int y=0;y<S;y++)for(int x=0;x<S;x++)
        map[y*S+x]=a[y*S+(x+1)%S];
    swPrepareMap(0xfc1f7b74u,a);
    swPrepareMap(0xfc1f7b74u,map);
    for(int y=0;y<S;y++)for(int x=0;x<S;x++)
        CHECK(map[y*S+x]==a[y*S+(x+1)%S]);
}
int main(void) {
    check_trim_filter();
    check_tile_filter();
    for(int wall=0;wall<=1;wall++) for(int r=0;r<4;r++)
    for(int swap=0;swap<=1;swap++) for(int fu=-1;fu<=1;fu+=2)
    for(int fv=-1;fv<=1;fv+=2){
        square(wall,r,swap,fu,fv,GOOD);
        for(int axis=0;axis<3;axis++){
            int du=axis!=1,dv=axis!=0;
            field(du,dv);
            int dx=swap ? dv*fv : du*fu,dy=swap ? du*fu : dv*fv;
            int tx=frame[r][0],ty=frame[r][1];
            /* In surface coordinates T=(tx,ty), B=N cross T=(-ty,tx). */
            verify(wall,GOOD,.020f,dx*tx+dy*ty,dy*tx-dx*ty);
        }
    }
    field(1,0);
    square(0,0,0,1,1,GOOD);
    verify(0,GOOD,0,0,0);
    float small=verify(0,GOOD,.010f,1,0);
    float large=verify(0,GOOD,.030f,1,0);
    CHECK(large>small && large<=.20f);
    /* Doubling height and physical width together preserves the slope. */
    for(unsigned i=0;i<mesh.count;i++) mesh.v[i].p[0]*=2;
    /* The seam checks expect a unit square, so probe the midpoint directly. */
    SwPlan scaled={0};
    CHECK(swPlan(&mesh,&scaled));
    swPrepareTilt(&mesh,&scaled,grad);
    swFace(&mesh,&scaled,map,0,.020f,tilted,indices);
    int middle=0;
    for(int i=0;i<scaled.vpf;i++) if(fabsf(tilted[i].p[0]-1)<1e-6f &&
                                  fabsf(tilted[i].p[1]-.5f)<1e-6f){
        CHECK(slope(tilted[i].normal[3])==-small && tilted[i].tangent[3]==127);
        middle++;
    }
    CHECK(middle==1);
    for(int mode=FLAT;mode<=BENT_UV;mode++){
        field(mode!=FLAT,0);
        square(1,0,0,1,1,mode);
        verify(1,mode,.020f,0,0);
    }
    for(profile=ROOF;profile<=CASTLE;profile++){
        square(1,0,0,1,1,GOOD);
        /* Align the low edge with a course boundary to exercise a lip. */
        if(profile==ROOF) for(unsigned i=0;i<mesh.count;i++) mesh.v[i].uv[1]-=1.f/S;
        field(1,0);
        verify(1,GOOD,.020f,0,0);
        verify(1,GOOD,0,0,0);
    }
    printf("tilt OK: %d cases, %d seam pairs, %d open-edge records, "
           "slope %.5f -> %.5f at 10 -> 30 mm\n",cases,seams,edges,small,large);
    return 0;
}
