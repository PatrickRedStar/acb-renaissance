/* Y6. Scatter small plants and stones on the accepted roots of the nearest
   grass layer. Uses its existing declaration, vertex/index buffers and shader.
   No dependence on frame number, camera angle or the grass RNG. */
#ifndef ND_DRESS
#define ND_DRESS 1
#endif
#if ND_DRESS
enum { ND_PEBBLE = 5, ND_FLOWER = 14, ND_LIMIT = 16, ND_SAMPLES = 112 };
enum { ND_MIN_GRASS=16, ND_MAX_GRASS=5000, ND_BUFFER=27000 };
typedef char NdCheck[(ND_LIMIT*ND_FLOWER<=255 && sizeof(V)==32) ? 1 : -1];
typedef struct {
    V sample;
    float x,y,z;
    float radius,height;
    DWORD hash;
    int blossom;
} NdRoot;
static DWORD ndHash(DWORD a) {
    a ^= a >> 16; a *= 0x7feb352du;
    a ^= a >> 15; a *= 0x846ca68bu;
    return a ^ (a >> 16);
}
static float ndRatio(DWORD h, int k) { return ((h >> k)&255)*(1.f/255.f); }
static int ndByte(float x) { return x>=255 ? 255 : x>0 ? (int)(x+.5f) : 0; }
/* Keep the ground's UV, material selectors, tangent and ambient lighting.
   RGB modulates the active terrain material. The alpha channel is unchanged. */
static DWORD ndColor(DWORD c,DWORD tint,float f) {
    DWORD rgb = c&0xff000000u;
    for (int j=0;j<24;j+=8) {
        float a=(float)((c>>j)&255), b=(float)((tint>>j)&255);
        rgb |= (DWORD)ndByte(a*b*(f/192.f)) << j;
    }
    return rgb;
}
static void ndVertex(V *v,const NdRoot *r,float x,float y,float z,
                     DWORD tint,float strength,float nx,float ny,float nz) {
    *v=r->sample;
    v->p[0]=(r->x+x)*262136.f;
    v->p[1]=(r->y+y)*262136.f;
    v->p[2]=(r->z+z)*262136.f;
    v->c=ndColor(v->c,tint,strength);
    v->n=(v->n&0xff000000u) | (DWORD)ndByte(127+127*nx)
          | (DWORD)ndByte(127+127*ny)<<8 | (DWORD)ndByte(127+127*nz)<<16;
    /* The grass shader adds c240.xyz * TEXCOORD4.g. Encode height
       above the buried anchor so that a negative c240.z shrinks the
       entire object into the ground. No sideways motion on stones. */
    float bury=.036f;
    if (!r->blossom && z>0) {
        /* A high shoulder can be farther from the root than the tip.
           Bound hypot(x,y) by the chord through the axial and diagonal
           directions. Allow .32 downhill grade and 4 mm for packing. */
        float u=x<0?-x:x,w=y<0?-y:y;
        bury=.0040f+.32f*(u>w ? u+.415f*w:w+.415f*u);
    }
    v->ao=(v->ao&0xffff0000u) | (DWORD)ndByte((z+bury)*(255.f/.40f))<<8;
}
/* Five strips leave fifteen triangles. A high broken rim, a cut corner
   and a low toe share one off-centre summit. One rock uses one stable
   orientation of the fracture, independent of the order of the roots. */
static void ndPebble(V *v,const NdRoot *r,float rx,float ry,float h,float a,DWORD tint) {
    DWORD seed=ndHash(r->hash^0xb2e87153u);
    int edge=(int)(seed%5);
    float tilt=ndRatio(seed,16),chip=ndRatio(seed,8);
    float px[5],py[5],sx[5],sy[5],sz[5],ux[5],uy[5];
    for(int i=0;i<5;i++){
        int side=(i+5-edge)%5;
        float t=a+1.25663706f*i;
        ux[i]=sinf_(t); uy[i]=sinf_(t+1.57079633f);
        float foot=.84f+.16f*ndRatio(r->hash,4*i);
        float shoulder=.71f+.085f*ndRatio(seed,4*i);
        float lift=.61f+.08f*ndRatio(seed,3*i);
        if(side<=1){
            shoulder+=.053f;
            lift+=.12f+.115f*tilt;
        }else if(side==2){
            foot*=.81f+.11f*chip;
            shoulder-=.13f;
            lift-=.17f*chip;
        }else if(side==3){
            shoulder-=.075f*tilt;
            lift-=.075f+.10f*tilt;
        }
        px[i]=ux[i]*rx*foot; py[i]=uy[i]*ry*foot;
        sx[i]=px[i]*shoulder; sy[i]=py[i]*shoulder; sz[i]=h*lift;
    }
    float peak=.050f+.035f*chip;
    float tx=rx*peak*(ux[edge]+ux[(edge+1)%5]);
    float ty=ry*peak*(uy[edge]+uy[(edge+1)%5]);
    for(int i=0;i<5;i++,v+=5){
        int k=(i+1)%5;
        /* The two shoulder vectors are clockwise. Reverse the cross
           product to give the split faces upward normals. */
        float ax=sx[i]-tx,ay=sy[i]-ty,az=sz[i]-h;
        float bx=sx[k]-tx,by=sy[k]-ty,bz=sz[k]-h;
        float nx=by*az-bz*ay,ny=bz*ax-bx*az,nz=bx*ay-by*ax;
        float len=nx*nx+ny*ny+nz*nz;
#if defined(__i386__) && defined(__GNUC__)
        __asm__("fsqrt" : "+t"(len));
#else
        len=__builtin_sqrtf(len);
#endif
        float s=1.f/len;
        nx*=s; ny*=s; nz*=s;
        float gain=.96f+.08f*ndRatio(seed,5*i);
        for(int j=0;j<2;j++){
            int p=j?k:i;
            ndVertex(v+j,r,px[p],py[p],-.019f,tint,.56f,
                     .78f*ux[p],.78f*uy[p],.625f);
            ndVertex(v+2+j,r,sx[p],sy[p],sz[p],tint,gain*(.72f+.30f*sz[p]/h),nx,ny,nz);
        }
        ndVertex(v+4,r,tx,ty,h,tint,1.05f*gain,nx,ny,nz);
    }
}
/* The five sectors of the centre of a flower are unchanged. */
static void ndDome(V *v,const NdRoot *r,float cx,float cy,float z,
                   float rx,float ry,float h,float a,DWORD tint) {
    float x[6],y[6];
    for(int i=0;i<5;i++) {
        float t=a+1.25663706f*i;
        x[i]=sinf_(t); y[i]=sinf_(t+1.57079633f);
    }
    x[5]=x[0]; y[5]=y[0];
    for(int i=0;i<5;i++,v+=5) {
        for(int j=0;j<2;j++) {
            int k=i+j;
            float dx=x[k]*rx,dy=y[k]*ry;
            ndVertex(v+j,r,cx+dx,cy+dy,z-.0025f,tint,.56f,
                     .78f*x[k],.78f*y[k],.625f);
            ndVertex(v+2+j,r,cx+.69f*dx,cy+.69f*dy,z+h*(.45f+.21f),tint,.92f,
                     .60f*x[k],.60f*y[k],.80f);
        }
        ndVertex(v+4,r,cx+.08f*rx,cy-.12f*ry,z+h,tint,1.08f,0,0,1);
    }
}
/* Keep a full-width neck until the last millimetre. A taper starting at 60%
   left a visible gap below the blossom once the stem became subpixel. */
static void ndStem(V *v,const NdRoot *r,float dx,float dy,
                   float x0,float y0,float z0,float x1,float y1,float z1,float width) {
    for(int j=0;j<2;j++,v+=5) {
        float tx=j ? -dy:dx,ty=j ? dx:dy;
        for(int i=0;i<5;i++) {
            float u=i==4?1.f:i<2?0.f:1.f-.001f/(z1-z0);
            float w=i==4?0.f:(i&1?width:-width)*(1-.06f*u);
            float x=i==4?x1:x0+(x1-x0)*u;
            float y=i==4?y1:y0+(y1-y0)*u;
            float z=i==4?z1:z0+(z1-z0)*u;
            ndVertex(v+i,r,x+tx*w,y+ty*w,z,0xa9d179u,.55f+.4f*u,-.7f*ty,.7f*tx,.714f);
        }
    }
}
/* Let the petal rise from the stem and curl back over its shoulder.
   Its centre line has slope lift + arch*(1-2*u). Vary the bow as
   well as the tip, without increasing the 14-strip budget. */
static void ndCrown(V *v,const NdRoot *r,float cx,float cy,float z,
                    float radius,float a,DWORD tint,int amber,DWORD seed) {
    float pitch=.06f+.10f*ndRatio(seed,9);
    float cup=.24f+.13f*ndRatio(seed,17);
    for(int j=0;j<5;j++,v+=5) {
        DWORD bend=ndHash(seed+(DWORD)j);
        float t=a+1.25663706f*j+.14f*(ndRatio(bend,8)-.5f);
        float sx=sinf_(t),sy=sinf_(t+1.57079633f);
        float len=radius*(.86f+.14f*ndRatio(bend,16));
        float lean=pitch*sx+.15f*(ndRatio(bend,0)-.5f);
        float lift=cup+lean,arch=.54f+.12f*ndRatio(bend,24);
        for(int i=0;i<5;i++) {
            float u=i<2?0.f:i<4?.66f:1.f;
            float side=(i&1 ? 1.f:-1.f)*(i<2?.145f:i<4?.42f:0.f);
            float dz=-.001f+(i<2?0.f:len*(u*(lift+arch*(1.f-u))+.12f*side*side));
            if(dz>.019f) dz=.019f;
            /* Stereographic normals follow the radial bend and raised edges. */
            float radial=-.5f*(lift+arch*(1.f-2.f*u)),lateral=-.12f*side;
            float inv=2.f/(1.f+radial*radial+lateral*lateral);
            DWORD colour=amber && i<2 ? 0xc07b32u:tint;
            ndVertex(v+i,r,cx+len*(u*sx-side*sy),cy+len*(u*sy+side*sx),z+dz,
                     colour,.88f+.33f*u,inv*(radial*sx-lateral*sy),
                     inv*(radial*sy+lateral*sx),inv-1);
        }
    }
}
/* Three strips meet along their edges. The waist opens out above a green
   calyx and closes around a single tip. No camera-facing cards. */
static void ndBud(V *v,const NdRoot *r,float cx,float cy,float z,
                  float a,DWORD tint) {
    float x[4],y[4],width=r->radius*.24f;
    for(int i=0;i<3;i++){
        float t=a+2.0943951f*i;
        x[i]=sinf_(t);y[i]=sinf_(t+1.57079633f);
    }
    x[3]=x[0];y[3]=y[0];
    for(int i=0;i<3;i++,v+=5){
        for(int j=0;j<2;j++){
            float dx=x[i+j],dy=y[i+j];
            ndVertex(v+j,r,cx+.0015f*dx,cy+.0015f*dy,z-.001f,0x93af4cu,.58f,
                     .96f*dx,.96f*dy,.28f);
            ndVertex(v+j+2,r,cx+width*dx,cy+width*dy,z+1.16f*width,tint,.88f,
                     .80f*dx,.80f*dy,.60f);
        }
        ndVertex(v+4,r,cx,cy,z+2.72f*width,tint,1.10f,0,0,1);
    }
}
static int ndFork(const NdRoot *r) {
    return (ndHash(r->hash^0x61ac8e89u)>>30)==2;
}
static void ndFlower(V *v,const NdRoot *r,float a) {
    float dx=sinf_(a),dy=sinf_(a+1.57079633f);
    float h=r->height,cx=dx*.085f*h,cy=dy*.085f*h,radius=r->radius;
    DWORD petal=(r->hash&0x80000000u) ? 0xffe6cbu : 0xffb03du;
    ndStem(v,r,dx,dy,0,0,-.013f,cx,cy,h,.00245f);
    v+=10;
    for(int j=0;j<2;j++,v+=5){
        float t=a+3.55f*j;
        float sx=sinf_(t),sy=sinf_(t+1.57079633f);
        float b=j?.42f:.25f;
        float len=h*(.22f+.055f*ndRatio(r->hash,10+6*j));
        float x0=cx*b,y0=cy*b,z0=(h+.013f)*b-.013f;
        for(int i=0;i<5;i++){
            float u=i<2?0.f:i<4?.61f:1.f;
            float side=(i&1?1.f:-1.f)*(i<2?.043f:i<4?.15f:0.f);
            float dz=len*(1.9f*u-1.08f*u*u);
            float nx=i<2?-.88f:i<4?-.5f:.24f;
            float nz=i<2?.475f:i<4?.866f:.971f;
            ndVertex(v+i,r,x0+len*(u*sx-side*sy),y0+len*(u*sy+side*sx),z0+dz,
                     0xa9d179u,.63f+.32f*u,nx*sx,nx*sy,nz);
        }
    }
    if(ndFork(r)){
        /* 2+2+2 stem and leaf strips, five petals and three bud sectors. */
        float gap=radius*(.68f+.18f*ndRatio(r->hash,15));
        float x=cx-dy*gap,y=cy+dx*gap,z=h*(.66f+.09f*ndRatio(r->hash,21));
        ndStem(v,r,-dy,dx,cx*.46f,cy*.46f,(h+.013f)*.46f-.013f,x,y,z,.00225f);
        ndCrown(v+10,r,cx,cy,h,.64f*radius,a,petal,1,r->hash);
        ndBud(v+35,r,x,y,z,a+.68f,petal);
    } else {
        ndCrown(v,r,cx,cy,h,.93f*radius,a,petal,0,r->hash);
        ndDome(v+25,r,cx,cy,h,.34f*radius,.34f*radius,.008f,a,0xdf7826u);
    }
}
/* Two staggered whorls share a root. The narrow upright leaves keep
   a silhouette above the splayed outer leaves seen from street level.
   Each blade shares the existing 5-vertex strip layout and wind fade. */
static int ndIsHerb(const NdRoot *r) {
    return r->blossom && (r->hash&0x200u);
}
static void ndHerb(V *v,const NdRoot *r,float a) {
    DWORD tint=(r->hash&0x10000u)?0xc7db7du:0x9bc996u;
    DWORD plant=ndHash(r->hash^0x3c6ef372u);
    int outer=7+(int)(plant&1);
    /* Keep one leaf in each sector. Change the split and phase of the
       inner crown per root, then jitter the leaves inside their sectors. */
    float phase=.24f+.40f*ndRatio(plant,8);
    for(int j=0;j<ND_FLOWER;j++,v+=5) {
        int inner=j>=outer;
        DWORD leaf=ndHash(r->hash^((DWORD)(j+1)*0x9e3779b9u));
        float radial=ndRatio(leaf,0),length=ndRatio(leaf,8);
        float bend=ndRatio(leaf,16),width=ndRatio(leaf,24);
        float step=outer==7?.8975979f:inner?1.04719755f:.78539816f;
        float jitter=ndRatio(leaf*0x85ebca6bu,24)-.5f;
        float t=a+step*(inner?j-outer:j)+(inner?phase:0.f)+.39f*jitter;
        float dx=sinf_(t),dy=sinf_(t+1.57079633f);
        float span=r->radius*(inner?.32f+.18f*radial:.68f+.22f*radial);
        float rise=r->height*(inner?.74f+.22f*length:.43f+.16f*length);
        float waist=r->radius*(inner?.155f+.078f*width:.164f+.082f*width);
        /* The shoulder bows across the chord. The outer tips hang below
           the shoulder and the upright tips lean away from the crown. */
        float bow=span*(bend-.5f)*.89f;
        float shoulder=span*(inner?.29f+.12f*width:.43f+.12f*width);
        float high=rise*(inner?.61f+.13f*radial:.86f+.12f*radial);
        float end=rise*(inner?1.f:.50f+.28f*length);
        for(int i=0;i<5;i++){
            int tip=i==4,mid=i==2 || i==3;
            float b=tip?span:mid?shoulder:.015f*span;
            float side=tip?0.f:(i&1?1.f:-1.f)*(mid?waist:.036f*r->radius);
            side+=tip?.24f*bow:mid?-.105f*bow:0.f;
            float z=tip?end:mid?high:-.009f;
            float nx=inner?(tip?-.60f:-.80f):tip?.60f:mid?-.28f:-.80f;
            float nz=inner?(tip?.80f:.60f):tip?.80f:mid?.96f:.60f;
            ndVertex(v+i,r,dx*b-dy*side,dy*b+dx*side,z,
                     tint,(tip?1.06f:mid?.85f:.47f)*(.88f+.12f*length),dx*nx,dy*nx,nz);
        }
    }
}
/* Ribwort-like spikes above a basal rosette. Use a second mix of the
   accepted root, so the 8-bit density gate cannot pick the silhouette.
   8 basal leaves + one ripe spike, or 3 leaves + two different spikes. */
static int ndSpikesEnabled=1;
static int ndSpikes(const NdRoot *r) {
    if(!ndSpikesEnabled || !ndIsHerb(r)) return 0;
    DWORD k=ndHash(r->hash^0x5bc23ad4u)>>29;
    return k<2 ? 1:k==2 ? 2:0;
}
static void ndSpike(V *v,const NdRoot *r,float a,DWORD seed,int second) {
    float dx=sinf_(a),dy=sinf_(a+1.57079633f);
    float h=r->height*(second?.74f+.10f*ndRatio(seed,8):.91f+.08f*ndRatio(seed,8));
    float lean=r->radius*(second?.40f+.16f*ndRatio(seed,16):.18f+.21f*ndRatio(seed,16));
    float len=h*((second?.20f:.26f)+.08f*ndRatio(seed,24));
    float width=(.0095f+.0035f*ndRatio(seed,0))*(second?.84f:1.f);
    float x=dx*lean,y=dy*lean,z=h-len;
    float bend=.16f*lean;
    /* Sink the narrow collar inside the two stem strips. Keep the three
       shoulders shared across the seam even under packed wind fade. */
    ndStem(v,r,dx,dy,0,0,-.009f,x,y,z+.002f,.0033f);
    v+=10;
    float ux[4],uy[4];
    for(int j=0;j<3;j++) {
        float t=a+.73f+2.0943951f*j;
        ux[j]=sinf_(t);uy[j]=sinf_(t+1.57079633f);
    }
    ux[3]=ux[0];uy[3]=uy[0];
    /* Each ripe side strip starts at the collar, crosses the lower
       shoulder and ends at the upper one. A fourth strip closes the cap
       with the same three vertices. The younger ear has no upper ring. */
    DWORD grain=(seed&0x800u)?0xeace85u:0xccba65u;
    if(second) grain=0xb3c36cu;
    V lower[3],upper[3],tip;
    ndVertex(&tip,r,x+dx*bend,y+dy*bend,h,grain,1.10f,0,0,1);
    for(int j=0;j<3;j++){
        float u=ux[j],w=uy[j];
        float f=second?.52f:.19f;
        ndVertex(lower+j,r,x+dx*f*bend+width*u,y+dy*f*bend+width*w,
                 z+f*len,grain,.82f,.98f*u,.98f*w,.20f);
        if(!second)
            ndVertex(upper+j,r,x+dx*.84f*bend+.84f*width*u,y+dy*.84f*bend+.84f*width*w,
                     z+.78f*len,grain,1.03f,.87f*u,.87f*w,.493f);
    }
    for(int j=0;j<3;j++,v+=5) {
        int k=(j+1)%3;
        if(!second) {
            ndVertex(v,r,x,y,z,0x93af4cu,.64f,0,0,1);
            v[1]=lower[j]; v[2]=lower[k];
            v[3]=upper[j]; v[4]=upper[k];
        } else {
            /* Open the seam into a collar for the three-strip bud. */
            for(int i=0;i<2;i++)
                ndVertex(v+i,r,x+.0014f*ux[j+i],y+.0014f*uy[j+i],z,
                         0x93af4cu,.64f,.96f*ux[j+i],.96f*uy[j+i],.28f);
            v[2]=lower[j]; v[3]=lower[k]; v[4]=tip;
        }
    }
    if(!second) {
        v[0]=upper[0];v[1]=upper[1];v[2]=tip;v[3]=upper[2];v[4]=upper[0];
    }
}
static void ndPlantain(V *v,const NdRoot *r,float a,int heads) {
    int leaves=ND_FLOWER-1-5*heads;
    float step=6.28318531f/leaves;
    for(int j=0;j<leaves;j++,v+=5) {
        DWORD leaf=ndHash(r->hash^((DWORD)(j+1)*0xf37a981du));
        float t=a+step*(j+.22f+.34f*ndRatio(leaf,0));
        float dx=sinf_(t),dy=sinf_(t+1.57079633f);
        float span=r->radius*(.68f+.23f*ndRatio(leaf,8));
        float rise=r->height*(.26f+.21f*ndRatio(leaf,16));
        float waist=r->radius*((heads==2?.29f:.20f)+.065f*ndRatio(leaf,24));
        float twist=(ndRatio(leaf,4)-.5f)*.38f;
        for(int i=0;i<5;i++) {
            int tip=i==4,mid=i==2 || i==3;
            float b=span*(tip?1.f:mid?.52f:.018f);
            float across=(i&1?1.f:-1.f)*(tip?0.f:mid?waist:.003f);
            float side=across+(tip?.24f:mid?-.19f:0.f)*span*twist;
            float z=tip?rise*(.62f+.25f*ndRatio(leaf,12)):mid?rise+across*twist:-.009f;
            float l=tip?.30f:mid?-.11f:-.50f,w=mid?-.5f*twist:0.f;
            float s=2.f/(1.f+l*l+w*w);
            ndVertex(v+i,r,dx*b-dy*side,dy*b+dx*side,z,0x9fc882u,
                     tip?.96f:mid?.78f:.44f,s*(dx*l-dy*w),s*(dy*l+dx*w),s-1.f);
        }
    }
    ndSpike(v,r,a,ndHash(r->hash^0x847291a9u),0);
    if(heads==2)
        ndSpike(v+30,r,a+2.49f+.61f*ndRatio(r->hash,16),ndHash(r->hash^0x8791cfadu),1);
}
static int ndRoot(NdRoot *r,const V *grass,int cellX,int cellY) {
    /* First two vertices straddle the original barycentric point.
       Y6 buries them 15 mm below that point to hide the grass seam. */
    float x=(grass[0].p[0]+grass[1].p[0])*(.5f/262136.f);
    float y=(grass[0].p[1]+grass[1].p[1])*(.5f/262136.f);
    float z=grass[0].p[2]*(1.f/262136.f)+.015f;
    if (!(x>=-8192 && x<=8192 && y>=-8192 && y<=8192 && z>=-8192 && z<=8192)) return -1;
    float fx=x-4.f*cellX,fy=y-4.f*cellY;
    if (!(fx>=0 && fx<4 && fy>=0 && fy<4)) return -1;
    if (((grass[0].n>>16)&255)<248) return -1;
    int bin=(int)fx+4*(int)fy;
    DWORD h=ndHash((DWORD)(int)(x*256)*73856093u ^ (DWORD)(int)(y*256)*19349663u ^
                   (DWORD)(int)(z*256)*83492791u ^ 0x31995b3du);
    if ((h&255)>=34) return -1;
    r->sample=grass[4]; r->x=x; r->y=y; r->z=z; r->hash=h;
    /* Local height suggests thicker grass. Cluster flowers on its sunny
       margins, and keep low stones in the sparser patches. */
    float bladeHeight=grass[4].p[2]*(1.f/262136.f)-z;
    r->blossom=(h&0x100) && bladeHeight>.105f;
    if (ndIsHerb(r)) {
        r->radius=.069f+.039f*ndRatio(h,11);
        r->height=.141f+.069f*ndRatio(h,20);
    } else if (r->blossom) {
        r->radius=.022f+.011f*ndRatio(h,11);
        r->height=.190f+.116f*ndRatio(h,20);
    } else {
        r->radius=.029f+.025f*ndRatio(h,11);
        r->height=.019f+.021f*ndRatio(h,20);
    }
    return bin;
}
/* Reserve at most 5% of the grass vertex count, rounded up to room for
   one whole flower on sparse ground. Never trim a partially drawn plant. */
static int ndRowLimit(int grass) {
    if(grass<ND_MIN_GRASS || grass>ND_MAX_GRASS) return 0;
    int rows=grass/20;
    if(rows<ND_FLOWER) rows=ND_FLOWER;
    return rows>ND_LIMIT*ND_FLOWER ? ND_LIMIT*ND_FLOWER:rows;
}
/* Must be called after the grass reservoir is shuffled. Input is a
   nearest-level buffer with count * 5 live vertices. The optional tail
   fits the exact slack left by grow() without consuming grass slots. */
static int ndBuild(V *buf,int capacity,int count,int cellX,int cellY,const float *world) {
    int limit=ndRowLimit(count);
    if (!buf || !world || !limit || capacity<count*5 || !(world[10]>.95f)) return 0;
    int rows=0,space=(capacity-count*5)/5, tries=(count+7)/8;
    if(limit>space) limit=space;
    unsigned filled=0;
    if (tries>ND_SAMPLES) tries=ND_SAMPLES;
    for (int i=0;i<tries && rows+ND_PEBBLE<=limit && filled!=65535u;i++) {
        NdRoot r;
        int k=ndRoot(&r,buf+5*i,cellX,cellY);
        if(k<0 || (filled&(1u<<k))) continue;
        int n=r.blossom ? ND_FLOWER:ND_PEBBLE;
        if (rows+n>limit || (nbn && covered(world,r.x,r.y,r.z,r.height+.020f))) continue;
        V *out=buf+(count+rows)*5;
        float a=ndRatio(r.hash,12)*6.28318531f;
        int heads=ndSpikes(&r);
        if (heads) ndPlantain(out,&r,a,heads);
        else if (ndIsHerb(&r)) ndHerb(out,&r,a);
        else if (r.blossom) ndFlower(out,&r,a);
        else ndPebble(out,&r,r.radius,r.radius*(.65f+.27f*ndRatio(r.hash,10)),
                      r.height,a,(r.hash&0x10000u)?0xd8b69cu:0xc2b8ccu);
        rows+=n;
        filled|=1u<<k;
    }
    return rows;
}
/* Ground L0 uses fr=min(1,(17*lod-ds)/(8*lod)), m=floor(grass*fr).
   At the worst lod=.4 the last of 16 blades disappears after 6.6 m.
   The tail is already buried then. Do not follow fr on each lod tick. */
static float ndFade(float distance,float detail) {
    if (!(distance>=0 && detail>=.4f && detail<=1.f)) return 1;
    float stop=detail>=.75f ? 8.f : 5.f+4.f*detail;
    if(distance>=stop) return 1;
    if(distance<=4.f) return 0;
    float f=(distance-4.f)/(stop-4.f);
    return f*f*(3.f-2.f*f);
}
/* Use the complete grass prefix, even when only floor(cnt*fr) blades
   were drawn. Wrapped cells are relocated as a unit by grow(). */
static inline int ndFits(int grass,int rows,DWORD at,DWORD ring) {
    if(rows<=0 || rows>ndRowLimit(grass)) return 0;
    DWORD total=(DWORD)(grass+rows)*5u;
    return total<=ND_BUFFER && total<=ring && at<=ring-total;
}
/* One charge per resident span per frame, even when several terrain
   passes reference it. Rebuilding the cell resets the stamp. */
static inline DWORD ndCharge(DWORD *stamp,DWORD frame,int rows) {
    if(rows<=0 || *stamp==frame+1u) return 0;
    *stamp=frame+1u;
    return (DWORD)rows*5u;
}
#ifndef ND_TEST
static unsigned char ndCount[NC];
static DWORD ndStamp[NC];
static int ndEnabled;
static void ndInit(void) {
    static const char flag[]="dressing.off";
    char path[MAX_PATH+sizeof flag];
    unsigned i=0;
    while (i<MAX_PATH && dir[i]) { path[i]=dir[i]; i++; }
    if (!i || i==MAX_PATH) { ndEnabled=0; return; }
    memcpy(path+i,flag,sizeof flag);
    ndEnabled=GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES;
    static const char spikes[]="spikes.off";
    memcpy(path+i,spikes,sizeof spikes);
    ndSpikesEnabled=ndEnabled && GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES;
    Log("dressing: %s",ndEnabled ? "on":"off");
    Log("spikes: %s",ndSpikesEnabled ? "on":"off");
}
#endif
#endif
