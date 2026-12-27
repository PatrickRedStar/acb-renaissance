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
        /* At half fade a 36 mm anchor swallows even a 40 mm pebble.
           The shoulder reaches .69 radii and the crown <.14. Allow
           a .32 downhill grade plus 3 mm for packing and clearance.
           The buried rim and all plant vertices retain the old travel. */
        bury=.003f+r->radius*(z>.75f*r->height ? .05f:.225f);
    }
    v->ao=(v->ao&0xffff0000u) | (DWORD)ndByte((z+bury)*(255.f/.40f))<<8;
}
/* Five polygon sectors. Each sector has the same 0,1,2 / 2,1,3 / 2,3,4
   indexing as one near grass blade. The final sector closes exactly. */
static void ndDome(V *v,const NdRoot *r,float cx,float cy,float z,
                   float rx,float ry,float h,float a,DWORD tint,int stone) {
    float x[6],y[6],s[6];
    for(int i=0;i<5;i++) {
        float t=a+1.25663706f*i;
        x[i]=sinf_(t); y[i]=sinf_(t+1.57079633f);
        s[i]=stone ? .79f+.21f*ndRatio(r->hash,4*i):1;
    }
    x[5]=x[0]; y[5]=y[0]; s[5]=s[0];
    for(int i=0;i<5;i++,v+=5) {
        for(int j=0;j<2;j++) {
            int k=i+j;
            float dx=x[k]*rx*s[k],dy=y[k]*ry*s[k];
            ndVertex(v+j,r,cx+dx,cy+dy,z-(stone?.019f:.0025f),tint,.56f,
                     .78f*x[k],.78f*y[k],.625f);
            ndVertex(v+2+j,r,cx+.69f*dx,cy+.69f*dy,z+h*(.45f+.21f*s[k]),tint,.92f,
                     .60f*x[k],.60f*y[k],.80f);
        }
        ndVertex(v+4,r,cx+.08f*rx,cy-.12f*ry,z+h,tint,1.08f,0,0,1);
    }
}
static void ndFlower(V *v,const NdRoot *r,float a) {
    float dx=sinf_(a),dy=sinf_(a+1.57079633f);
    float h=r->height, cx=dx*.13f*h, cy=dy*.13f*h, radius=r->radius;
    const DWORD green=0xa9d179u;
    DWORD petal=(r->hash&0x80000000u) ? 0xffe6cbu : 0xffb03du;
    /* Crossed stem strips, anchored inside the ground. */
    for(int j=0;j<2;j++,v+=5) {
        float tx=j ? -dy:dx,ty=j ? dx:dy;
        for(int i=0;i<5;i++) {
            float u=i==4 ? 1.f : i<2 ? 0.f:.60f;
            float w=i==4 ? 0.f : (i&1 ? .0023f:-.0023f)*(1-.3f*u);
            ndVertex(v+i,r,cx*u*u+tx*w,cy*u*u+ty*w,(h+.013f)*u-.013f,green,.55f+.4f*u,
                     -.7f*ty,.7f*tx,.714f);
        }
    }
    /* Paired curved leaves, then five spreading petals. */
    for (int j=0;j<7;j++,v+=5) {
        int leaf=j<2;
        float t=a+(leaf ? 3.55f*j:1.25663706f*(j-2));
        float sx=sinf_(t),sy=sinf_(t+1.57079633f);
        float b=j ? .42f:.25f;
        float len=leaf ? .26f*h:radius*(.89f+.11f*ndRatio(r->hash,j*3));
        float x0=leaf ? cx*b*b:cx,y0=leaf ? cy*b*b:cy,z0=leaf ? (h+.013f)*b-.013f:h;
        for (int i=0;i<5;i++) {
            float q=i<2?0.f:i<4?.61f:1.f;
            float width=(i<2?.11f:i<4?.36f:0.f)*(leaf?.42f:1.f)*len;
            float w=(i&1)?width:-width;
            float dz=leaf?len*(1.9f*q-1.08f*q*q):len*q*(.24f-.16f*dx*sx);
            ndVertex(v+i,r,x0+q*len*sx-w*sy,y0+q*len*sy+w*sx,z0+dz,
                     leaf?green:petal,leaf?.63f+.32f*q:1.06f+.23f*q,
                     -.32f*sx,-.32f*sy,.947f);
        }
    }
    ndDome(v,r,cx,cy,h,.34f*radius,.34f*radius,.008f,a,0xdf7826u,0);
}
/* Two staggered whorls share a root. The narrow upright leaves keep
   a silhouette above the splayed outer leaves seen from street level.
   Each blade shares the existing 5-vertex strip layout and wind fade. */
static int ndIsHerb(const NdRoot *r) {
    return r->blossom && (r->hash&0x200u);
}
static void ndHerb(V *v,const NdRoot *r,float a) {
    DWORD tint=(r->hash&0x10000u)?0xc7db7du:0x9bc996u;
    for(int j=0;j<ND_FLOWER;j++,v+=5) {
        int inner=j>=7;
        float t=a+.8975979f*(j%7)+(inner?.44879895f:0.f);
        float dx=sinf_(t),dy=sinf_(t+1.57079633f);
        float q=ndRatio(ndHash(r->hash^(DWORD)(j+1)),15);
        float span=r->radius*(inner?.49f:1.f)*(.77f+.23f*q);
        float rise=r->height*(inner?1.f:.55f)*(.76f+.24f*q);
        for(int i=0;i<5;i++){
            int tip=i==4,mid=i==2 || i==3;
            float b=tip?1.f:mid?.39f:.015f;
            float side=tip?0.f:(i&1?1.f:-1.f)*(mid?.20f:.036f)*r->radius;
            float z=tip?rise*(inner?1.f:.77f):mid?rise*(inner?.71f:.87f):-.009f;
            /* Slight twist and pale tips, independent of the camera. */
            float turn=(q-.5f)*b*b*span*.42f;
            float nx=tip && !inner?.384f:inner?-.80f:-.60f;
            float nz=tip && !inner?.923f:inner?.60f:.80f;
            ndVertex(v+i,r,dx*b*span-dy*(side+turn),dy*b*span+dx*(side+turn),z,
                     tint,(tip?1.06f:mid?.85f:.47f)*(.88f+.12f*q),dx*nx,dy*nx,nz);
        }
    }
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
        if (ndIsHerb(&r)) ndHerb(out,&r,a);
        else if (r.blossom) ndFlower(out,&r,a);
        else ndDome(out,&r,0,0,0,r.radius,r.radius*(.65f+.27f*ndRatio(r.hash,10)),
                    r.height,a,(r.hash&0x10000u)?0xd8b69cu:0xc2b8ccu,1);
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
    Log("dressing: %s",ndEnabled ? "on":"off");
}
#endif
#endif
