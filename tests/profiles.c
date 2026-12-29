#include "profile_grid.h"
/* Optional one-dimensional sections for the owner's local viewer. Use
   intersections with the final triangles, including shifted lip vertices. */
enum { points=513 };
typedef struct { double x,h,t,b; } Point;
static void section(const SwMaterial *m,int line,double y) {
    Point samples[points]={0};
    unsigned char seen[points]={0};
    double left=plan.lo[0],right=plan.hi[0],dx=(right-left)/(points-1);
    for(int q=0;q<plan.indices;q+=3) {
        Point side[2]; int n=0;
        for(int j=0;j<3;j++) {
            const SwVertex *a=vertices+indices[q+j],*b=vertices+indices[q+(j+1)%3];
            if((a->p[1]>y)==(b->p[1]>y)) continue;
            double u=(y-a->p[1])/(b->p[1]-a->p[1]);
            assert(n<2);
            #define MIX(f) ((1.-u)*a->f+u*b->f)
            side[n++]=(Point){MIX(p[0]),-1000*MIX(delta[2]),MIX(normal[3])-127,MIX(tangent[3])-127};
            #undef MIX
        }
        if(!n) continue;
        assert(n==2);
        Point a=side[0],b=side[1];
        if(a.x>b.x){Point t=a;a=b;b=t;}
        double span=b.x-a.x;
        if(span<=0) continue;
        int first=(int)ceil((a.x-left)/dx-1e-5),last=(int)floor((b.x-left)/dx+1e-5);
        for(int i=first;i<=last;i++){
            if(i<0 || i>=points) continue;
            double x=left+i*dx,u=fmax(0,fmin(1,(x-a.x)/span));
            samples[i]=(Point){x,a.h+u*(b.h-a.h),a.t+u*(b.t-a.t),a.b+u*(b.b-a.b)};
            seen[i]=1;
        }
    }
    printf("%08x,%d,%.1f,%.1f,%.1f",m->key,line,1000*m->height,m->outer,m->ramp);
    for(int i=0;i<points;i++){
        Point s=samples[i];
        assert(seen[i] && isfinite(s.h) && s.h>=0 && s.h<45.01 && fabs(s.t)<127.1 && fabs(s.b)<127.1);
        printf(",%.2f,%.2f,%.2f",s.h,s.t,s.b);
    }
    putchar('\n');
}
int main(int argc,char **argv){
    int sections=argc==3 && !strcmp(argv[2],"--sections");
    assert(argc==2 || sections);
    if(!sections) puts("material,source,vertices,triangles,tilted,above_cut,cut_mm,peak_mm,max_deg");
    for(unsigned k=0;k<SW_KINDS;k++){
        const SwMaterial *m=&swMat[k];
        assert(m->key==charts[k].key);
        load(argv[1],m->key);
        chart(charts[k].x,charts[k].y);
        if(m->key==0x5df42f6cu) {
            mesh.faces=555;
            assert(swPlan(&mesh,&plan));
        }
        plan.courses=m->form==SW_TILES;
        const char *steps=getenv("ACB_DOOR_STEPS");
        plan.panels=swPanelMode(m,!steps || !*steps || !strcmp(steps,"1"));
        plan.trim=m->form==SW_CASTLE ? 3 : m->form==SW_ORNAMENT ? 2 : m->form==SW_TRIM;
        unsigned tilted=0,above=0,count=0;
        swPrepareTilt(&mesh,&plan,gradient);
        plan.tilts=&tilted;
        for(int f=0;f<(int)mesh.faces;f++)
            swFace(&mesh,&plan,map,f,m->height,vertices+plan.vpf*f,indices+plan.ipf*f);
        float peak=0,maximum=0;
        for(int j=0;j<plan.vertices;j++){
            const SwVertex *v=vertices+j;
            float mm=-1000*v->delta[2];
            assert(mm>=0 && mm<=m->height*1000+.001f);
            if(mm>peak) peak=mm;
            above+=mm>charts[k].cut;
            int x=v->normal[3]-127,y=v->tangent[3]-127;
            float slope=(x*x+y*y)*SW_SLOPE*SW_SLOPE;
            if(slope>maximum) maximum=slope;
            count+=x || y;
        }
        assert(tilted==count && count>0 && above>0 && above<(unsigned)plan.vertices);
        assert(maximum<=.08001f);
        if(sections){
            section(m,0,.2295); section(m,1,.0382); section(m,2,-.3237);
            continue;
        }
        printf("%08x,%u,%d,%d,%u,%u,%.1f,%.3f,%.3f\n",m->key,mesh.faces,plan.vertices,
               plan.indices/3,tilted,above,charts[k].cut,peak,atan(sqrt(maximum))*57.295779513);
    }
}
