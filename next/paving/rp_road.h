/* Experimental subdivision for mixed paving. Only used on the private
   test device until there is evidence of real vertex layouts. Input is
   decoded, like SwInput, with light = TEXCOORD4.x and colour in RGBA order.
   No shader replacement. The mixed VS consumes BOTH fourth components.
   Do not send this output through the single-layer SwVertex declaration. */
#ifndef RP_ROAD_H
#define RP_ROAD_H
#include "../surfaces/stone_mesh.h"

typedef struct {
    SwPlan mesh;
    SwGrad grad[SW_LIMIT];
    SwU8 flat[SW_MAXF];
    float scale[2];
} RpRoad;
typedef struct {
    /* Floats remove a second quantization of interpolated UVs and weights.
       The original vertex program still scales xyz by abs(w)/262136. */
    float p[4],uv[2],normal[4],tangent[4],light,color[4];
} RpRoadVertex;

/* One separable low pass, in place with a single scanline of scratch.
   Wrap on both axes to preserve the tile when c100 reverses an axis. */
static void rpRoadSmooth(SwU8 *map) {
    SwU8 line[SW_SIDE];
    for(int dir=0;dir<2;dir++) for(int i=0;i<SW_SIDE;i++) {
        int base=dir?i:SW_SIDE*i, step=dir?SW_SIDE:1;
        for(int x=0;x<SW_SIDE;x++) line[x]=map[base+step*x];
        for(int x=0;x<SW_SIDE;x++) {
            int sum=line[(x+254)&255]+line[(x+2)&255]+6*line[x]
                    +4*(line[(x+255)&255]+line[(x+1)&255]);
            map[base+step*x]=(SwU8)((sum+8)/16);
        }
    }
}

static int rpRoadPlan(const SwInput *in,RpRoad *r,float su,float sv,float gain,float bias) {
    if(!in || !r || !(su>-64 && su<64 && su!=0 && sv>-64 && sv<64 && sv!=0 &&
       gain>=0 && gain<64 && bias>-8 && bias<8) || !swPlan(in,&r->mesh)) return 0;
    r->scale[0]=su; r->scale[1]=sv;
    SwU8 lock[SW_LIMIT]={0};
    unsigned active=0;
    for(unsigned f=0;f<in->faces;f++) {
        const SwU16 *ii=in->ix+3*f;
        int hold=0;
        for(int j=0;j<3;j++) {
            const SwVertex *v=in->v+ii[j],*w=in->v+ii[(j+1)%3];
            int tt=0,nt=0;
            for(int q=0;q<3;q++) {
                int t=v->tangent[q]-127;
                tt+=t*t;nt+=t*(v->normal[q]-127);
            }
            if(tt<14000 || tt>18500 || nt<-1500 || nt>1500) return 0;
            /* Reject sparse or over-scaled grids instead of aliasing the
               256-sample field. This bound applies before any displacement. */
            float u=(v->uv[0]-w->uv[0])*su*4096.f;
            float b=(v->uv[1]-w->uv[1])*sv*4096.f;
            if(u*u+b*b>36.f*r->mesh.div*r->mesh.div) return 0;
            /* The base mix has a maximum at alpha2=0, alpha3=1 for
               nonnegative gain. At fixed constants this upper bound is
               affine, so the three corners bound all interior samples.
               This assumes bounded alpha and no WIDE colour extrapolation. */
            double worst=(1.+gain)*v->normal[3]/255.+(double)gain*bias;
            if(worst>0.) hold=1;
        }
        r->flat[f]=(SwU8)hold;
        if(hold) for(int j=0;j<3;j++) lock[ii[j]]=1;
        else active++;
    }
    if(!active) return 0;
    /* Every adjacent face must taper to the same edge and to the same
       pinned endpoint, even in a fan meeting a single mixed corner. */
    for(unsigned f=0;f<in->faces;f++) {
        const SwU16 *ii=in->ix+3*f;
        for(int j=0;j<3;j++) {
            if(lock[ii[j]]) r->mesh.pinned[f]|=(SwU8)(1<<j);
            if(lock[ii[(j+1)%3]] && lock[ii[(j+2)%3]])
                r->mesh.border[f]|=(SwU8)(1<<j);
        }
    }
    swPrepareTilt(in,&r->mesh,r->grad);
    return 1;
}

static float rpRoadTop(const SwU8 *map,float u,float v) {
    /* Mortar stays on the base plane, broad shoulders towards the crown. */
    return swEase((swMap(map,u,v)-.23f)*1.62f);
}

static int rpRoadFace(const SwInput *in,const RpRoad *r,const SwU8 *map,
                      int f,float amplitude,RpRoadVertex *dst,SwU16 *idx) {
    if(!in || !r || !map || !dst || !idx || (unsigned)f>=in->faces ||
        !(amplitude>=0 && amplitude<=.016f)) return -1;
    const SwPlan *p=&r->mesh;
    const SwU16 *ii=in->ix+3*f;
    const SwVertex *a=in->v+ii[0],*b=in->v+ii[1],*c=in->v+ii[2];
    float inv=1.f/p->div;
    int row=f*p->vpf, raised=0;
    for(int y=0;y<=p->div;y++) {
        int len=p->div-y;
        for(int x=0;x<=len;x++,dst++) {
            int w[3]={len-x,x,y},ramp=p->div;
            for(int j=0;j<3;j++) {
                if((p->border[f]&(1<<j)) && w[j]<ramp) ramp=w[j];
                if((p->pinned[f]&(1<<j)) && p->div-w[j]<ramp) ramp=p->div-w[j];
            }
#define RP_MIX(field) swMix(a->field,b->field,c->field,w[0],x,y,inv)
            for(int j=0;j<4;j++) {
                dst->normal[j]=RP_MIX(normal[j]);
                dst->tangent[j]=RP_MIX(tangent[j]);
                dst->color[j]=RP_MIX(color[j])*(1.f/255.f);
            }
            dst->light=RP_MIX(light);
            for(int j=0;j<2;j++) dst->uv[j]=RP_MIX(uv[j]);
            dst->p[3]=32767.f*a->p[3];
            float u=dst->uv[0]*r->scale[0],v=dst->uv[1]*r->scale[1];
            float weight=r->flat[f]?0:amplitude*swEase(.4f*ramp);
            float h=weight>0 ? weight*rpRoadTop(map,u,v):0;
            raised+=h>0;
            for(int j=0;j<3;j++)
                dst->p[j]=8.f*(RP_MIX(p[j])+h*(dst->normal[j]-127)*(1.f/127));
#undef RP_MIX
            if(weight>0) {
                /* Match the slope to the scaled UV gradient in model units.
                   Leave W in both attributes intact. No slope is introduced
                   on the clamped boundary or on the neighbouring material. */
                const float d=2.f/4096.f;
                float scale=.58f*weight/(2*d),g[4];
                float du=(rpRoadTop(map,u+d,v)-rpRoadTop(map,u-d,v))*scale*r->scale[0];
                float dv=(rpRoadTop(map,u,v+d)-rpRoadTop(map,u,v-d))*scale*r->scale[1];
                for(int j=0;j<4;j++)
                    g[j]=swMix(r->grad[ii[0]].uv[j],r->grad[ii[1]].uv[j],
                               r->grad[ii[2]].uv[j],w[0],x,y,inv);
                float st=du*g[0]+dv*g[1],sb=du*g[2]+dv*g[3];
                float norm=1.f+20.f*(st*st+sb*sb);
                st/=norm; sb/=norm;
                float n[3],t[3];
                for(int j=0;j<3;j++) {
                    n[j]=dst->normal[j]-127;
                    t[j]=dst->tangent[j]-127;
                }
                for(int j=0;j<3;j++) {
                    int l=(j+1)%3,m=(j+2)%3;
                    float cross=(n[l]*t[m]-n[m]*t[l])*(1.f/127);
                    dst->normal[j]-=st*t[j]+sb*cross;
                    dst->tangent[j]+=st*n[j];
                }
            }
            if(x<len) {
                int q=row+x;
                *idx++=(SwU16)q; *idx++=(SwU16)(q+1); *idx++=(SwU16)(q+len+1);
                if(x+1<len) {
                    *idx++=(SwU16)(q+1); *idx++=(SwU16)(q+len+2); *idx++=(SwU16)(q+len+1);
                }
            }
        }
        row+=len+1;
    }
    return raised;
}
#endif
