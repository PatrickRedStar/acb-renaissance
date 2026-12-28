/* Compare every accepted herb with its exact, pre-spike rosette. */
static unsigned shapes[3];
static double smallest=1.,marginSpike=1.,widest,shortest=1.,tallest;
static void check_spikes(const NdRoot *r,const V *original){
    V buf[END+1],safe[END+1];
    memcpy(buf,original,sizeof buf);
    memset(buf+PREFIX,0x52,VCOUNT*sizeof(V));
    memcpy(safe,buf,sizeof buf);
    ndSpikesEnabled=1;
    int count=ndSpikes(r);
    assert(count>=0 && count<=2);
    shapes[count]++;
    assert(!ndBuild(buf,END-1,ND_MIN_GRASS,0,0,identity));
    assert(!memcmp(buf,safe,sizeof buf));
    assert(ndBuild(buf,END,ND_MIN_GRASS,0,0,identity)==ND_FLOWER);
    assert(ndBuild(safe,END,ND_MIN_GRASS,0,0,identity)==ND_FLOWER);
    assert(!memcmp(buf,safe,sizeof buf));
    assert(!memcmp(buf,original,PREFIX*sizeof(V)) && !memcmp(buf+END,original+END,sizeof(V)));
    assert((memcmp(buf,original,sizeof buf)!=0)==(count>0));
    ndSpikesEnabled=0;
    assert(ndSpikes(r)==0);
    if(!count)return;
    const V *v=buf+PREFIX;
    double peak=0;
    for(int j=0;j<ND_FLOWER;j++,v+=5) {
        double p[5][3];
        for(int i=0;i<5;i++){
            const V *a=v+i;
            p[i][0]=a->p[0]/262136.f-r->x;
            p[i][1]=a->p[1]/262136.f-r->y;
            p[i][2]=a->p[2]/262136.f-r->z;
            double radius=hypot(p[i][0],p[i][1]),z=p[i][2],nl=0;
            assert(isfinite(radius+z)&&z>=-.00901&&z<=r->height+.00001&&radius<.111);
            assert(a->uv==r->sample.uv && a->t==r->sample.t && (a->n>>24)==(r->sample.n>>24));
            assert(a->c>>24==r->sample.c>>24 && (a->ao&0xffff00ff)==(r->sample.ao&0xffff0000));
            for(int k=0;k<3;k++){
                double c=((int)(a->n>>(8*k)&255)-127)/127.;
                nl+=c*c;
            }
            assert(nl>.965&&nl<1.035);
            double hidden=(((a->ao>>8)&255)*.415/255)-z-.32*radius;
            marginSpike=fmin(marginSpike,hidden);
            assert(hidden>.001);
            peak=fmax(peak,z);
            widest=fmax(widest,radius);
        }
        for(int t=0;t<9;t+=3){
            double *a=p[tri[t]],*b=p[tri[t+1]],*c=p[tri[t+2]];
            double u[3],w[3];
            for(int k=0;k<3;k++){u[k]=b[k]-a[k];w[k]=c[k]-a[k];}
            double z=u[0]*w[1]-u[1]*w[0],x=u[1]*w[2]-u[2]*w[1],y=u[2]*w[0]-u[0]*w[2];
            double ar=.5*sqrt(x*x+y*y+z*z);
            assert(ar>1e-7);
            smallest=fmin(smallest,ar);
        }
    }
    assert(peak>.90*r->height);
    tallest=fmax(tallest,peak);
    shortest=fmin(shortest,peak);
    for(int k=0;k<count;k++){
        const V *stem=buf+PREFIX+(ND_FLOWER-1-5*count+6*k)*5;
        const V *head=stem+10;
        assert(!memcmp(stem[4].p,stem[9].p,sizeof stem->p));
        for(int j=0;j<3;j++){
            const V *a=head+j*5,*b=head+((j+1)%3)*5;
            if(!k) {
                /* Shared apex, both rings and the three-triangle top. */
                const V *cap=head+15;
                assert(!memcmp(a,b,sizeof(V)));
                assert(!memcmp(a+2,b+1,sizeof(V)) && !memcmp(a+4,b+3,sizeof(V)));
                assert(!memcmp(a+3,cap+(j==2?3:j),sizeof(V)));
                assert(!memcmp(cap,cap+4,sizeof(V)));
                assert(a->p[2]<stem[4].p[2] && a[1].p[2]>stem[4].p[2]);
                assert(a[1].p[2]<a[3].p[2] && a[3].p[2]<cap[2].p[2]);
                assert(a->p[0]==stem[4].p[0] && a->p[1]==stem[4].p[1]);
                continue;
            }
            for(int i=0;i<5;i+=2){
                int n=i==4?4:i+1;
                assert(!memcmp(a[n].p,b[i].p,sizeof a->p) && a[n].ao==b[i].ao);
            }
            assert(a[0].p[2]<stem[4].p[2] && a[2].p[2]>stem[4].p[2]);
            double dx=a[0].p[0]-stem[4].p[0],dy=a[0].p[1]-stem[4].p[1];
            assert(hypot(dx,dy)/262136.<.00141);
        }
    }
}
static void report_spikes(void) {
    assert(shapes[0]>N/2 && shapes[1]>N/5 && shapes[2]>N/10);
    assert(shapes[0]+shapes[1]+shapes[2]==N);
    printf("spikes old=%u one=%u two=%u peak_mm=%.3f..%.3f radius_mm=%.3f min_burial_mm=%.3f min_area_mm2=%.3f\n",
           shapes[0],shapes[1],shapes[2],shortest*1e3,tallest*1e3,widest*1e3,marginSpike*1e3,smallest*1e6);
}
