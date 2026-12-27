/* Optical response of the raised surface. In the two supported declarations
   the source normal and tangent use xyz. Only the expanded copy stores the
   signed slopes in their unused fourth bytes. Gradient axes are T and N x T
   before handedness, matching the generated vertex program. */
#ifndef STONE_TILT_H
#define STONE_TILT_H
#define SW_SLOPE (.20f/127.f)
static inline void swPrepareTilt(const SwInput *in,SwPlan *p,SwGrad *grad) {
    /* Called after swPlan has checked indices and finite position/UV bounds.
       Join gradients at each indexed vertex so triangle ordering does not
       introduce a visible diagonal. UV splits retain their own bases. */
    static float mass[SW_LIMIT];
    p->grad=grad;
    for(unsigned i=0;i<in->count;i++) {
        mass[i]=0;
        for(int j=0;j<4;j++) grad[i].uv[j]=0;
    }
    for(unsigned f=0;f<in->faces;f++) {
        const SwU16 *ix=in->ix+3*f;
        const SwVertex *a=in->v+ix[0],*b=in->v+ix[1],*c=in->v+ix[2];
        float ab[3],ac[3],xx=0,xy=0,yy=0;
        for(int i=0;i<3;i++) {
            ab[i]=b->p[i]-a->p[i]; ac[i]=c->p[i]-a->p[i];
            xx+=ab[i]*ab[i]; xy+=ab[i]*ac[i]; yy+=ac[i]*ac[i];
        }
        float det=xx*yy-xy*xy;
        float du=b->uv[0]-a->uv[0],dv=b->uv[1]-a->uv[1];
        float eu=c->uv[0]-a->uv[0],ev=c->uv[1]-a->uv[1];
        float uvdet=du*ev-dv*eu;
        if(!(det>1.e-6f*xx*yy && det>1.e-12f && uvdet*uvdet>1.e-20f)) continue;
        /* Fit UV as a linear function on this plane. Weight = area^2
           divided by a symmetric squared edge sum, discounting slivers. */
        float w=det/(xx+yy-xy),u[3],v[3];
        for(int i=0;i<3;i++) {
            float s=(ab[i]*yy-ac[i]*xy)/det, t=(ac[i]*xx-ab[i]*xy)/det;
            u[i]=s*du+t*eu;
            v[i]=s*dv+t*ev;
        }
        for(int k=0;k<3;k++) {
            const SwVertex *o=in->v+ix[k];
            float n[3],t[3],tt=0,nt=0;
            for(int j=0;j<3;j++) {
                n[j]=(o->normal[j]-127)*(1.f/127);
                t[j]=(o->tangent[j]-127)*(1.f/127);
                tt+=t[j]*t[j]; nt+=n[j]*t[j];
            }
            if(!(tt>.85f && tt<1.15f && nt*nt<.01f)) continue;
            float *g=grad[ix[k]].uv;
            mass[ix[k]]+=w;
            for(int j=0;j<3;j++) {
                int l=(j+1)%3,m=(j+2)%3;
                float cross=n[l]*t[m]-n[m]*t[l];
                g[0]+=w*t[j]*u[j]; g[1]+=w*t[j]*v[j];
                g[2]+=w*cross*u[j]; g[3]+=w*cross*v[j];
            }
        }
    }
    for(unsigned i=0;i<in->count;i++) if(mass[i]>0) {
        for(int j=0;j<4;j++) grad[i].uv[j]/=mass[i];
    }
}
static SwU8 swSlopeByte(float s) {
    /* A soft shoulder prevents excessive highlights on high-frequency
       texture details already represented in the original normal map. */
    float a=s<0?-s:s;
    if(!(a<1.e8f)) return 127;
    return (SwU8)(127.5f-s/(1.f+5.f*a)/SW_SLOPE);
}
static void swTilt(const SwPlan *p,const SwU8 *map,const SwU16 *ix,const float *w,
                   float inv,float amplitude,SwVertex *o) {
    o->normal[3]=o->tangent[3]=127;
    if(!(amplitude>0)) return;
    float g[4];
    for(int q=0;q<4;q++)
        g[q]=swMix(p->grad[ix[0]].uv[q],p->grad[ix[1]].uv[q],p->grad[ix[2]].uv[q],
                   w[0],w[1],w[2],inv);
    if(!(g[0]*g[0]+g[1]*g[1]+g[2]*g[2]+g[3]*g[3]>0)) return;
    /* Central differences over six texels of mip 2. Estimate slopes of the
       profile alone, excluding the geometric taper on open seams. */
    float u=o->uv[0],v=o->uv[1],h=3.f/(SW_SIDE*16);
    float k=.54f*amplitude/(2*h);
    float du=k*(swShape(p,swMap(map,u+h,v),v)-swShape(p,swMap(map,u-h,v),v));
    float dv=k*(swShape(p,swMap(map,u,v+h),v+h)-swShape(p,swMap(map,u,v-h),v-h));
    o->normal[3]=swSlopeByte(du*g[0]+dv*g[1]);
    o->tangent[3]=swSlopeByte(du*g[2]+dv*g[3]);
    if(p->tilts && (o->normal[3]!=127 || o->tangent[3]!=127)) ++*p->tilts;
}
#endif
