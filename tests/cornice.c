#include "profile_grid.h"
enum { GRID=1024, BIN=901 };
static int seen[GRID*GRID],bins[BIN],lit[BIN];
static unsigned long same,open,faces,verts,above,pairs,splitzero;
static double peak;
static int angle(double t){return (int)lround(atan(t)*572.95779513);}
static double pct(int *cnt,unsigned long n,int pc){
    unsigned long need=(n*pc+99)/100;
    for(int i=0;i<BIN;i++){
        if(cnt[i]>=(int)need)return i*.1;
        need-=cnt[i];
    }
    abort();
}
static const int layouts[][3]={{15,9,270},{17,9,274},{10,7,137},{12,7,165},{13,9,218}};
static const int decoLayouts[][3]={{8,4,62},{15,6,180},{21,15,590},{19,4,152},{8,4,64}};
/* Three observed face counts and two synthetic stress cases. */
static const int frontLayouts[][3]={{20,14,555},{5,5,50},{18,13,468},{12,8,192},{23,14,644}};
static const int ruinLayouts[][3]={{19,4,152},{9,7,126},{17,9,289},{19,10,375},{17,11,363}};
static int deco,fronton,ruin;
static void run(int it,int zone,int trim,float amp,float scale){
    const int *s=ruin?ruinLayouts[it]:fronton?frontLayouts[it]:deco?decoLayouts[it]:layouts[it];
    int nx=s[0],ny=s[1];
    chart(nx,ny);
    mesh.faces=s[2];
    for(unsigned i=0;i<mesh.count;i++) {
        SwVertex *v=mesh.v+i;
        v->p[0]*=scale;v->p[1]*=scale;
        v->uv[1]+=(zone==1?1024:zone==2?1640:0)/32767.f;
    }
    if(zone==3){
        /* Split the middle UV edge, duplicating the vertices on its right. */
        int dup[24]={0},x=nx/2;
        for(int y=0;y<=ny;y++){
            dup[y]=mesh.count++;
            SwVertex *dst=mesh.v+dup[y];*dst=mesh.v[y*(nx+1)+x];
            dst->uv[0]+=512/32767.f;
        }
        for(unsigned j=0;j<mesh.faces;j++) if(((int)j/2)%nx>=x)for(int a=0;a<3;a++){
            SwU16 *v=mesh.ix+3*j+a;
            if(*v%(nx+1)==x)*v=dup[*v/(nx+1)];
        }
    }
    if(zone==4){
        /* Discontinuous V across a horizontal seam. */
        int dup[24]={0},y=ny/2;
        assert(nx<24 && mesh.count+nx+1<SW_LIMIT);
        for(int x=0;x<=nx;x++){
            dup[x]=mesh.count++;
            SwVertex *dst=mesh.v+dup[x];*dst=mesh.v[y*(nx+1)+x];
            dst->uv[1]+=512/32767.f;
        }
        for(unsigned j=0;j<mesh.faces;j++) if(((int)j/2)/nx>=y)for(int a=0;a<3;a++){
            SwU16 *v=mesh.ix+3*j+a;
            if(*v/(nx+1)==y)*v=dup[*v%(nx+1)];
        }
    }
    assert(swPlan(&mesh,&plan));
    assert(swDist2(&plan,mesh.v[0].p)==0);
    plan.trim=trim;
    swPrepareTilt(&mesh,&plan,gradient);
    if(!zone && trim==0 && amp==(deco?.004f:.010f) && scale==1)
        printf("mesh %d div %d vertices %d tris %d\n",s[2],plan.div,plan.vertices,plan.indices/3);
    memset(seen,0,sizeof seen);
    for(int f=0;f<(int)mesh.faces;f++){
        SwVertex *out=vertices+plan.vpf*f;
        swFace(&mesh,&plan,map,f,amp,out,indices+plan.ipf*f);
        int k=0;
        for(int y=0;y<=plan.div;y++)for(int x=0;x<=plan.div-y;x++,k++){
            const SwVertex *v=out+k;
            int ix=(int)lround((v->p[0]/scale/3.5+.5)*nx*plan.div);
            int iy=(int)lround((.5-v->p[1]/scale/1.5)*ny*plan.div);
            assert(ix>=0 && ix<GRID && iy>=0 && iy<GRID);
            int *a=&seen[iy*GRID+ix];
            double d=-v->delta[2];
            assert(d>=0 && d<=amp+1e-6);
            if(d>peak)peak=d;
            if((x+y==plan.div && (plan.border[f]&1)) ||
              (!x && (plan.border[f]&2)) || (!y && (plan.border[f]&4))){
                open++;assert(d==0);
            }
            if(*a){
                const SwVertex *u=&vertices[*a-1];same++;
                for(int j=0;j<3;j++)
                    assert(u->p[j]==v->p[j] && u->delta[j]==v->delta[j]);
                assert(u->normal[3]==v->normal[3] && u->tangent[3]==v->tangent[3]);
                if(u->uv[0]!=v->uv[0]){assert(zone==3 && !d);splitzero++;}
                if(u->uv[1]!=v->uv[1]){assert(zone==4 && !d);splitzero++;}
            } else *a=(int)(v-vertices)+1;
            double slope=hypot(v->normal[3]-127,v->tangent[3]-127)*SW_SLOPE;
            lit[angle(slope)]++;verts++;above+=d>(deco?.002f:.004f);
        }
    }
    for(int k=0;k<plan.indices;k+=3){
        SwVertex *a=&vertices[indices[k]],*b=&vertices[indices[k+1]],*c=&vertices[indices[k+2]];
        double ax=b->p[0]-a->p[0],ay=b->p[1]-a->p[1],az=b->delta[2]-a->delta[2];
        double bx=c->p[0]-a->p[0],by=c->p[1]-a->p[1],bz=c->delta[2]-a->delta[2];
        double det=ay*bx-ax*by;
        assert(det>1e-12);
        bins[angle(hypot(ay*bz-az*by,az*bx-ax*bz)/det)]++;faces++;
    }
    pairs++;
}
int main(int argc,char **argv){
    fronton=argc==3 && !strcmp(argv[2],"fronton");
    ruin=argc==3 && !strcmp(argv[2],"rtrim");
    assert(argc==2 || fronton || ruin || (argc==3 && !strcmp(argv[2],"deco")));
    deco=argc==3;
    load(argv[1],ruin?0xc28cbda0u:fronton?0x5df42f6cu:deco?0x0c66edeeu:0x99ec77c0u);
    for(int c=0;c<(deco?1:6);c++) for(int sc=1;sc<=2;sc++){
        int trim=c>3?0:c;
        float amp=deco?.004f:(int[]){10,12,10,8,6,8}[c]/1000.f;
        memset(bins,0,sizeof bins);
        memset(lit,0,sizeof lit);
        peak=0;open=same=faces=verts=above=pairs=splitzero=0;
        for(int i=0;i<5;i++)for(int z=0;z<(deco?5:4);z++)run(i,z,trim,amp,1.f/sc);
        assert(open && same && splitzero);
        if(fronton){
            assert(peak>.0038 && peak<.00401 && pairs==25 && above>0);
            assert(pct(bins,faces,99)<16 && pct(bins,faces,100)<27);
        }
        if(ruin){
            assert(peak>.0038 && peak<.00401 && pairs==25 && above>0);
            assert(pct(bins,faces,99)<12 && pct(bins,faces,100)<35);
        }
        printf("%d %.0f %.1f N%lu open%lu match%lu split%lu peak%.2f >%dmm%.2f slope%.1f/%.1f/%.1f tilt%.1f/%.1f\n",
            trim,amp*1000.,1./sc,pairs,open,same,splitzero,peak*1000,deco?2:4,100.*above/verts,
            pct(bins,faces,95),pct(bins,faces,99),pct(bins,faces,100),pct(lit,verts,99),pct(lit,verts,100));
    }
}
