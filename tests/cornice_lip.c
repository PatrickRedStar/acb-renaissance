/* CPU silhouette of the expanded 15 x 9 test chart. No argument uses
   synthetic relief. Pass a verified gfx_hd folder for mip 2 of 99ec77c0.
   The reported distances are orthographic model mm, not game pixels. */
#include "profile_grid.h"
#include "../next/surfaces/stone_rim.h"
#ifdef NDEBUG
#error "The chart and the checks require assertions"
#endif
enum { NX=15, NY=9, CUTS=241, STEPS=8 };
static const float amplitude=.006f;
static SwVertex control[SW_NV];
static SwU16 original[SW_NI];
static unsigned projected;
static double top,least_area;
static unsigned returns;

/* Make an internal cut look exactly like a second upper edge in UV.
   Opposing sides use different indices but coincide in model space. */
static void specimen(int split) {
    chart(NX,NY);
    if(split) {
        int row=4,base=row*(NX+1),copy=(int)mesh.count;
        float offset=mesh.v[base].uv[1];
        assert(copy+NX+1<SW_LIMIT);
        for(int i=base+NX+1;i<copy;i++)mesh.v[i].uv[1]-=offset;
        for(int i=0;i<=NX;i++){
            mesh.v[copy+i]=mesh.v[base+i];
            mesh.v[copy+i].uv[1]=0;
        }
        mesh.count+=NX+1;
        for(unsigned j=6*NX*row;j<3*mesh.faces;j++){
            int v=mesh.ix[j];
            if(v>=base && v<=base+NX)mesh.ix[j]=(SwU16)(copy+v-base);
        }
        assert(swPlan(&mesh,&plan));
    }
    assert(plan.div==14 && plan.vertices==32400 && plan.indices==52920*3);
    assert(swDist2(&plan,mesh.v[0].p)==0);
    assert(!plan.courses && !plan.panels && !plan.trim);
    top=plan.hi[1];
    projected=returns=0;
    least_area=1e9;
    swRimBoundaries(&mesh,plan.exposed);
    for(int col=0;col<NX;col++){
        assert(plan.exposed[2*col]&4);
        if(split){
            int f=2*(4*NX+col);
            assert((plan.border[f]&4) && !(plan.exposed[f]&4));
            assert((plan.border[f-2*NX+1]&2) && !(plan.exposed[f-2*NX+1]&2));
        }
    }
    swPrepareTilt(&mesh,&plan,gradient);
    for(int on=0;on<=1;on++){
        SwVertex *v=on?vertices:control;
        SwU16 *ix=on?indices:original;
        plan.cornice=on;
        plan.overhang=on?&projected:NULL;
        for(unsigned f=0;f<mesh.faces;f++)
            swFace(&mesh,&plan,map,(int)f,amplitude,v+f*plan.vpf,ix+f*plan.ipf);
    }
    assert(!memcmp(indices,original,plan.indices*sizeof *indices));
}

/* UVs must follow the actual new barycentrics, not the old row number. */
static void mapped(int f,const SwVertex *v) {
    const SwU16 *t=mesh.ix+3*f;
    const SwVertex *a=mesh.v+t[0],*b=mesh.v+t[1],*c=mesh.v+t[2];
    double dx=v->p[0]-a->p[0],dy=v->p[1]-a->p[1];
    double bx=b->p[0]-a->p[0],by=b->p[1]-a->p[1];
    double cx=c->p[0]-a->p[0],cy=c->p[1]-a->p[1],d=bx*cy-by*cx;
    double u=(dx*cy-dy*cx)/d,w=(dy*bx-dx*by)/d;
    assert(u>=-2e-6 && w>=-2e-6 && u+w<=1.000002);
    for(int j=0;j<2;j++)
        assert(fabs(v->uv[j]-((1-u-w)*a->uv[j]+u*b->uv[j]+w*c->uv[j]))<1e-7);
}

static double coord(const SwVertex *v,int axis,double weight) {
    return v->p[axis]+weight*v->delta[axis];
}
/* The return can face away from the head-on camera; a projected sign
   change there is intentional. Its physical area must never collapse. */
static void triangle(int t) {
    const SwVertex *v[3];
    int rim=0,moved=0;
    for(int i=0;i<3;i++){
        assert(indices[t+i]<plan.vertices);
        v[i]=vertices+indices[t+i];
        rim|=fabs(v[i]->p[1]-top)<1e-6;
        moved|=v[i]->delta[1]>0;
    }
    double front=0;
    for(int step=0;step<=STEPS;step++){
        double weight=(double)step/STEPS,a[3],b[3];
        for(int j=0;j<3;j++){
            double p=coord(v[0],j,weight);
            a[j]=coord(v[1],j,weight)-p;
            b[j]=coord(v[2],j,weight)-p;
        }
        double x=a[1]*b[2]-a[2]*b[1],y=a[2]*b[0]-a[0]*b[2],z=a[0]*b[1]-a[1]*b[0];
        double area=.5e6*sqrt(x*x+y*y+z*z);
        assert(isfinite(area) && area>1e-5);
        least_area=fmin(least_area,area);
        if(!step){assert(z<0);front=z;}
        if(z>=0){
            assert(rim && moved && y>0);
            returns+=step==STEPS;
        }
        if(step==STEPS){
            /* The X offset is zero up to floating point roundoff.
               Bound the quadratic remainder of the cross product by
               |delta_ab x delta_ac|/4 at all intermediate weights. */
            double dz=z-front,norm=dz*dz+y*y;
            double w=norm?fmax(0,fmin(1,-front*dz/norm)):0;
            double da[3],db[3];
            for(int j=0;j<3;j++){
                da[j]=(double)v[1]->delta[j]-v[0]->delta[j];
                db[j]=(double)v[2]->delta[j]-v[0]->delta[j];
            }
            double q=hypot(da[2]*db[0]-da[0]*db[2],da[0]*db[1]-da[1]*db[0]);
            assert(hypot(front+w*dz,w*y)>.25*q+2e-11);
        }
    }
}

/* Screen up is Y*cos(angle) + height*sin(angle), height=-delta.z.
   Clip each front-facing projected triangle at the actual X of a ray.
   Its highest projected intersection is a candidate for the silhouette. */
static void outline(const SwVertex *v,double angle,double *peaks) {
    double sn=sin(angle),cs=cos(angle),pitch=(plan.hi[0]-plan.lo[0])/CUTS;
    double x0=plan.lo[0]+pitch*.5;
    for(int i=0;i<CUTS;i++)peaks[i]=-1e8;
    for(int t=0;t<plan.indices;t+=3){
        double x[3],y[3];
        for(int k=0;k<3;k++){
            const SwVertex *p=v+indices[t+k];
            x[k]=coord(p,0,1);
            y[k]=1000*((coord(p,1,1)-top)*cs-p->delta[2]*sn);
        }
        if((x[1]-x[0])*(y[2]-y[0])>=(x[2]-x[0])*(y[1]-y[0]))continue;
        for(int k=0;k<3;k++){
            int a=k,b=(k+1)%3;
            if(x[a]>x[b]){int q=a;a=b;b=q;}
            if(x[a]==x[b])continue;
            int first=(int)ceil((x[a]-x0)/pitch),end=(int)ceil((x[b]-x0)/pitch);
            for(int i=first<0?0:first;i<CUTS && i<end;i++){
                double u=(x0+i*pitch-x[a])/(x[b]-x[a]);
                peaks[i]=fmax(peaks[i],y[a]+u*(y[b]-y[a]));
            }
        }
    }
    for(int i=0;i<CUTS;i++)assert(isfinite(peaks[i]) && peaks[i]>=-.001);
}
static void compare(int deg,int active) {
    double a[CUTS],b[CUTS],lo=1e6,hi=-1e6,total=0,base=-1e6,peak=-1e6;
    int outside=0;
    double angle=deg*acos(-1.)/180.;
    outline(control,angle,a);outline(vertices,angle,b);
    for(int i=0;i<CUTS;i++){
        double gain=b[i]-a[i];
        lo=fmin(lo,gain);hi=fmax(hi,gain);total+=gain;
        peak=fmax(peak,b[i]);base=fmax(base,a[i]);
        outside+=gain>.01;
    }
    assert(base<.001 && peak<8.5);
    if(!deg)assert(peak<6.001 && (active?outside>0:outside==0));
    if(!active)assert(hi<.001 && lo>-.001);
    printf("angle=%+d cuts=%d gain_over_0.01mm=%d off_max_mm=%.4f on_max_mm=%.4f "
           "gain_min_mean_max_mm=%.4f/%.4f/%.4f\n",deg,CUTS,outside,base,peak,lo,total/CUTS,hi);
}

static void probe(const char *label,int split,int active) {
    specimen(split);
    int fixed=0,outside=0;
    double maximum=0;
    for(int f=0;f<(int)mesh.faces;f++){
        int id=f*plan.vpf;
        for(int k=0;k<=plan.div;k++)for(int j=0;j<=plan.div-k;j++,id++){
            int i=plan.div-j-k;
            const SwVertex *a=control+id,*b=vertices+id;
            assert(fabsf(a->delta[0])<2e-9f && fabsf(a->delta[1])<2e-9f && fabsf(b->delta[0])<2e-9f);
            assert(b->delta[1]>=-2e-9f && b->delta[1]<=amplitude+1e-6);
            assert(b->delta[2]<=0 && -b->delta[2]<=amplitude+1e-6);
            assert(b->p[0]>=plan.lo[0]-1e-6 && b->p[0]<=plan.hi[0]+1e-6);
            assert(b->p[1]>=plan.lo[1]-1e-6 && b->p[1]<=top+1e-6);
            if(!i || !j || !k){
                assert(!memcmp(a,b,sizeof *a));
                if((!i && (plan.border[f]&1))||(!j && (plan.border[f]&2))||
                   (!k && (plan.border[f]&4))){
                    assert(b->delta[2]==0);
                    fixed++;
                }
            }
            if(b->delta[1]>2e-9f || memcmp(a->p,b->p,sizeof a->p)){
                assert(f<2*NX && f%2==0 && k==1 && i && j);
                assert(b->p[1]>a->p[1] && b->p[1]<top);
                mapped(f,b);
            }
            if(b->delta[1]>2e-9f)assert(-b->delta[2]>0);
            double distance=1000*(coord(b,1,1)-top);
            assert(distance<=6.001);
            outside+=distance>.001;
            maximum=fmax(maximum,distance);
        }
    }
    assert(fixed>0);
    assert(active?(projected && outside):(projected==0 && !outside));
    for(int t=0;t<plan.indices;t+=3)triangle(t);
    assert(active?returns>0:returns==0);
    printf("%s vertices=%d triangles=%d weights=%d fixed=%d projected=%u outside=%d "
           "max_mm=%.4f return_faces=%u min_area_mm2=%.5f\n",
           label,plan.vertices,plan.indices/3,STEPS+1,fixed,projected,outside,maximum,returns,least_area);
    for(int d=-20;d<=20;d+=20)compare(d,active);
}
int main(int argc,char **argv) {
    assert(argc==1 || argc==2);
    if(argc==2){
        load(argv[1],0x99ec77c0u);
        probe("HD01",0,1);
    }else{
        memset(map,0,sizeof map);
        probe("unlit",0,0);
        memset(map,240,sizeof map);
        probe("supported",0,1);
        probe("split",1,1);
    }
    puts("PASS");
    return 0;
}
