/* Fallen plaster: pixel program part, mask texture and placement numbers.
   No D3D calls here. Include after walls.h has its OP2..OP4 and SW macros.

   A hole replaces only the samples of the plaster layer, so the game's own
   blend, lighting, shadows and fog stay in force and bare stone keeps its look.
   Mask F = broad patches + ragged detail + ground, corner and occlusion bonus - threshold. It is
   evaluated on the plaster face, on a plane PL_DEPTH behind it along the view
   ray, and towards the sun. Face open but back closed is the cut edge. */
#ifndef PLASTER_H
#define PLASTER_H
#define PL_DEPTH .030f      /* plaster thickness, metres */
#define PL_TILE (1.f/3)     /* wall texture repeats per metre, median of the game's plastered buildings */
#define PL_NOISE 256
#define PL_REGS 5
enum { PL_TINT=206, PL_BASE=207, PL_AXIS=210, PL_EDGE=199 };      /* c206, c207, c210, c211, c199 per draw */
static const float plDef[][5]={      /* c205 and c209 belong to the soft shadow */
    {208, 1/17.f, 1/1.9f, 16, .5f},             /* broad and detail scale, band slope, half */
    {204, -1/25.f, 60/25.f, PL_DEPTH, .2f},     /* fade 35..60 m, depth, steepest view */
    {203, 7, .42f, PL_TILE, 1},                 /* contact shade slope and floor (also the shear), brick scale, one */
    {202, .32f, .32f, .18f, .004f},             /* detail, light band, occlusion and corner bonus, thinnest edge */
    {201, -6, 4.2f, -1.6f, 1.3f},               /* no holes in floors, occlusion ramp */
    {200, 4, -14, -.45f, -.55f}};               /* sun gate, shadow slope, shadow, cut edge */
#define PL_NDEF (sizeof plDef/sizeof *plDef)

/* Which registers the source uses, and where vertex occlusion comes in. */
static int plSource(const DWORD *a,UINT n,int *col,UINT *samplers) {
    *col=-1; *samplers=0;
    for(UINT i=1;i<n && a[i]!=0xFFFF;) {
        DWORD op=a[i]&0xFFFF;
        if(op==0xFFFE) { i+=1+(a[i]>>16&0x7FFF); continue; }
        UINT l=a[i]>>24&15;
        if(i+l>=n) return 0;
        if(op==0x1F) {
            DWORD v=a[i+2];
            if((v&0x70001800)==0x10000000 && (a[i+1]&0xF001F)==10) *col=(int)(v&0x7FF);
            if((v&0x70001800)==0x20000800) *samplers|=1u<<(v&15);
        }
        for(UINT q=1;q<=l && op!=0x1F;q++) {
            DWORD v=a[i+q],r=v&0x7FF;
            if((v&0x70001800)==0x20000000 && ((r>=199 && r<=204) || (r>=206 && r<=208) || r==210 || r==211)) return 0;
            if(op==0x51 || op==0x30 || op==0x2F) break;      /* numbers follow */
        }
        i+=1+l;
    }
    return 1;
}
/* Three samplers left over by the game, the relief maps and the grain. 13 is the soft shadow. */
static int plSamplers(UINT used,const int *walls,int *sl) {
    static const BYTE F[]={11,8,9,10,4,5,6,7,15,14};
    int n=0;
    for(int j=0;j<3;j++) if(walls[j]>=0) used|=1u<<walls[j];
    for(UINT i=0;i<sizeof F && n<3;i++) if(!(used>>F[i]&1)) sl[n++]=F[i];
    return n==3;
}
static UINT plDeclare(DWORD *o,UINT m,const int *sl) {
    for(int i=0;i<3;i++) { o[m++]=0x0200001F; o[m++]=0x90000000; o[m++]=0xA00F0800|sl[i]; }
    for(UINT i=0;i<PL_NDEF;i++) {
        o[m++]=0x05000051; o[m++]=0xA00F0000|(DWORD)plDef[i][0];
        memcpy(o+m,plDef[i]+1,16); m+=4;
    }
    return m;
}
/* K = first of five free registers. Leaves K.x = brick share, K.y = plaster
   shade, K+3 = brick colour, K+4 = brick normal sample. */
static UINT plMask(DWORD *o,UINT m,DWORD K,const int *in,int us,int col,int sun,const int *sl) {
    const DWORD Q=K+1,G=K+2,C=K+3,R=K+4,NEG=0x01000000,ABS=0x0B000000,NABS=0x0C000000,SAT=0x00100000,k=0x20000000;
    const DWORD P=0x10000000|in[us],Tn=0x10000000|in[us+1],Bt=0x10000000|in[us+2],Nn=0x10000000|in[us+3],uv=0x10000000|in[0];
    const DWORD k0=k|208,k1=k|204,k2=k|203,k3=k|202,k4=k|201,k5=k|200,ax=k|PL_AXIS,ay=ax+1,tint=k|PL_TINT,bs=k|PL_BASE,noise=0xA0E40800|sl[2];
    /* G.xy = metres along and up the wall in the building's own axes. R.z
       picks the axis. C.y = ragged detail there. C.w keeps the slow part of F. */
#define PL_AT(p) OP3(8,G|mX,SW(p,XYZW),SW(ax,XYZW)) OP3(2,G|mX,SW(G,XX),SW(ax,WW)) \
    OP3(8,G|mY,SW(p,XYZW),SW(ay,XYZW)) OP3(2,G|mY,SW(G,YY),SW(ay,WW)) \
    OP4(0x58,G|mX,SW(R,ZZ),SW(G,YY),SW(G,XX)) OP2(1,G|mY,SW(p,ZZ))
#define PL_F(dst) OP3(5,C|mX|mY,SW(G,XYZW),SW(k0,YY)) OP3(0x42,C|mY,SW(C,XYZW),noise) OP4(4,dst,SW(C,YY),SW(k3,XX),SW(C,WW))
    /* View ray, distance fade, no holes in floors. K.w = overall weight. */
    OP3(2,Q|mX|mY|mZ,SW(P,XYZW),SW(k|12|NEG,XYZW)) OP3(8,Q|mW,SW(Q,XYZW),SW(Q,XYZW)) OP2(7,Q|mW,SW(Q,WW))
    OP3(5,Q|mX|mY|mZ,SW(Q,XYZW),SW(Q,WW)) OP2(6,G|mW,SW(Q,WW))
    OP4(4,K|mW|SAT,SW(G,WW),SW(k1,XX),SW(k1,YY)) OP3(5,K|mW,SW(K,WW),SW(tint,WW))
    OP4(4,K|mZ|SAT,SW(Nn|ABS,ZZ),SW(k4,XX),SW(k4,YY)) OP3(5,K|mW,SW(K,WW),SW(K,ZZ))
    OP3(8,C|mX,SW(Nn,XYZW),SW(ax,XYZW)) OP3(8,C|mY,SW(Nn,XYZW),SW(ay,XYZW)) OP3(2,R|mZ,SW(C|ABS,XX),SW(C|NABS,YY))
    PL_AT(P)
    /* Slow part: patches, more of them near the ground and where the game baked occlusion. */
    /* Sheared, so that the next period of the tile lands on other rows of it. */
    OP3(5,C|mX|mY,SW(G,XYZW),SW(k0,XX)) OP4(4,C|mY,SW(C,XX),SW(k2,YY),SW(C,YY)) OP3(0x42,C|mX,SW(C,XYZW),noise)
    OP4(4,G|mZ|SAT,SW(P,ZZ),SW(bs,XX),SW(bs,YY)) OP3(5,G|mZ,SW(G,ZZ),SW(G,ZZ))
    OP4(4,C|mW,SW(G,ZZ),SW(bs,ZZ),SW(bs,WW)) OP3(2,C|mW,SW(C,WW),SW(C,XX))
    if(col>=0) { OP4(4,G|mZ|SAT,SW(0x10000000|col,XX),SW(k4,ZZ),SW(k4,WW)) OP4(4,C|mW,SW(G,ZZ),SW(k3,ZZ),SW(C,WW)) }
    /* The last two metres before an outer corner of the house. */
    OP4(0x58,G|mZ|mW,SW(R,ZZ),SW(k|PL_EDGE,0xD0),SW(k|PL_EDGE,0x80)) OP3(2,G|mZ,SW(G,XX),SW(G|NEG,ZZ)) OP3(2,G|mZ,SW(G|ABS,ZZ),SW(G|NEG,WW))
    OP4(4,G|mZ|SAT,SW(G,ZZ),SW(k0,WW),SW(k2,WW)) OP3(5,G|mZ,SW(G,ZZ),SW(G,ZZ)) OP4(4,C|mW,SW(G,ZZ),SW(k3,ZZ),SW(C,WW))
    PL_F(K|mZ)
    /* One pixel wide edge at any distance: K.x = plaster face open. */
    OP2(0x5B,G|mZ,SW(K,ZZ)) OP2(0x5C,C|mZ,SW(K,ZZ)) OP3(2,G|mZ,SW(G|ABS,ZZ),SW(C|ABS,ZZ)) OP3(11,G|mZ,SW(G,ZZ),SW(k3,WW)) OP2(6,G|mZ,SW(G,ZZ))
    OP4(4,K|mX|SAT,SW(K,ZZ),SW(G,ZZ),SW(k0,WW))
    /* Back plane along the view ray, and the same step in texture space. */
    OP3(8,G|mW,SW(Q,XYZW),SW(Nn,XYZW)) OP3(11,G|mW,SW(G|NEG,WW),SW(k1,WW)) OP2(6,G|mW,SW(G,WW)) OP3(5,G|mW,SW(G,WW),SW(k1,ZZ))
    OP3(8,R|mX,SW(Q,XYZW),SW(Tn,XYZW)) OP3(8,R|mY,SW(Q,XYZW),SW((WSV<0?Bt|NEG:Bt),XYZW)) OP3(5,R|mX|mY,SW(R,XYZW),SW(G,WW)) OP4(4,R|mX|mY,SW(R,XYZW),SW(k2,ZZ),SW(uv,XYZW))
    OP4(4,Q|mX|mY|mZ,SW(Q,XYZW),SW(G,WW),SW(P,XYZW))
    PL_AT(Q) PL_F(G|mW)
    /* K.y = contact shade under the edge, G.w = brick actually visible. */
    OP4(4,K|mY|SAT,SW(G,WW),SW(k2,XX),SW(k2,YY)) OP4(4,G|mW|SAT,SW(G,WW),SW(G,ZZ),SW(k0,WW)) OP3(5,G|mW,SW(G,WW),SW(K,XX))
    if(sun) {      /* c52 points to the sun: does the ray from the brick leave through the hole */
        const DWORD L=k|52;
        OP3(8,Q|mW,SW(L,XYZW),SW(Nn,XYZW)) OP3(5,R|mW|SAT,SW(Q,WW),SW(k5,XX)) OP3(11,Q|mW,SW(Q,WW),SW(k1,WW)) OP2(6,Q|mW,SW(Q,WW)) OP3(5,Q|mW,SW(Q,WW),SW(k1,ZZ))
        OP4(4,Q|mX|mY|mZ,SW(L,XYZW),SW(Q,WW),SW(Q,XYZW))
        PL_AT(Q) PL_F(Q|mW)
        OP4(4,Q|mW|SAT,SW(Q,WW),SW(k5,YY),SW(k0,WW)) OP3(5,Q|mW,SW(Q,WW),SW(R,WW)) OP4(4,Q|mW,SW(Q,WW),SW(k5,ZZ),SW(k2,WW)) OP3(5,K|mY,SW(K,YY),SW(Q,WW))
    }
    OP3(0x42,C|0xF0000,SW(R,XYZW),0xA0E40800|sl[0]) OP3(5,C|mX|mY|mZ,SW(C,XYZW),SW(K,YY)) OP3(5,C|mX|mY|mZ,SW(C,XYZW),SW(tint,XYZW))
    OP3(0x42,R|0xF0000,SW(R,XYZW),0xA0E40800|sl[1])
    /* Plaster: paler crumbling rim outside, dark broken thickness inside. */
    OP3(2,G|mX,SW(K,XX),SW(G|NEG,WW)) OP4(4,G|mY|SAT,SW(K,ZZ),SW(k0,ZZ),SW(k2,WW)) OP3(5,G|mY,SW(G,YY),SW(k3,YY)) OP4(4,G|mY,SW(G,XX),SW(k5,WW),SW(G,YY))
    OP4(4,K|mY,SW(G,YY),SW(K,WW),SW(k2,WW)) OP3(5,K|mX,SW(G,WW),SW(K,WW))
#undef PL_AT
#undef PL_F
    return m;
}
/* After one sample of the plaster layer: colour (shade first) or normal. */
static UINT plReplace(DWORD *o,UINT m,DWORD D,DWORD K,int normal) {
    if(normal) OP4(0x12,D|0xF0000,SW(K,XX),SW(K+4,XYZW),SW(D,XYZW))
    else { OP3(5,D|mX|mY|mZ,SW(D,XYZW),SW(K,YY)) OP4(0x12,D|mX|mY|mZ,SW(K,XX),SW(K+3,XYZW),SW(D,XYZW)) }
    return m;
}

static float plHash(DWORD x,DWORD y,DWORD s) {
    DWORD h=x*374761393u+y*668265263u+s*2147483647u;
    h=(h^h>>13)*1274126177u;
    return (float)((h^h>>16)&0xFFFF)*(1.f/65535);
}
/* Periodic value noise, n cells over the tile. */
static float plValue(int x,int y,int n,DWORD s) {
    float u=(float)(x*n)*(1.f/PL_NOISE),v=(float)(y*n)*(1.f/PL_NOISE);
    int i=(int)u,j=(int)v,a=(i+1)%n,b=(j+1)%n;
    u-=(float)i; v-=(float)j; u*=u*(3-2*u); v*=v*(3-2*v);
    float p=plHash(i,j,s),q=plHash(a,j,s),r=plHash(i,b,s),t=plHash(a,b,s);
    return p+u*(q-p)+v*(r-p+u*(p-q-r+t));
}
/* R = broad patches with a flat histogram, so a threshold is a share of the
   wall. G = ragged detail. out is A8R8G8B8, the whole mip chain, 87381 texels. */
#define PL_TEXELS 87381
static void plTexture(DWORD *out) {
    static unsigned short raw[PL_NOISE*PL_NOISE];
    static DWORD hist[4097];
    for(int i=0;i<4097;i++) hist[i]=0;
    for(int y=0;y<PL_NOISE;y++) for(int x=0;x<PL_NOISE;x++) {
        float b=.6f*plValue(x,y,7,1)+.3f*plValue(x,y,15,2)+.1f*plValue(x,y,31,3),d=0,w=.40f;
        for(int k=0,n=5;k<5;k++,n=2*n+1,w*=.68f) d+=w*(plValue(x,y,n,10+k)-.5f);
        int g=(int)(127.5f+255*d);
        raw[y*PL_NOISE+x]=(unsigned short)(b*4095);
        hist[raw[y*PL_NOISE+x]+1]++;
        out[y*PL_NOISE+x]=(DWORD)(g<0?0:g>255?255:g)<<8|0xFF000000u;
    }
    for(int i=1;i<4097;i++) hist[i]+=hist[i-1];
    for(int i=0;i<PL_NOISE*PL_NOISE;i++) out[i]|=(hist[raw[i]]*255/(PL_NOISE*PL_NOISE))<<16;
    DWORD *a=out;
    for(int n=PL_NOISE;n>1;n/=2) {
        DWORD *b=a+n*n;
        for(int y=0;y<n/2;y++) for(int x=0;x<n/2;x++) {
            const DWORD *q=a+2*y*n+2*x;
            DWORD v=0xFF000000u;
            for(int s=8;s<24;s+=8) v|=((q[0]>>s&255)+(q[1]>>s&255)+(q[n]>>s&255)+(q[n+1]>>s&255)+2)/4<<s;
            b[y*(n/2)+x]=v;
        }
        a=b;
    }
}
/* c206, c207, c210, c211, c199. w = the three rows of the world matrix, low =
   lowest world point of the mesh, box = its x and y range in model units, layer = the game's tint. */
static int plNumbers(const float *w,float low,const float *box,const float *layer,float fade,float *c) {
    float len=w[0]*w[0]+w[4]*w[4]+w[8]*w[8];
    if(!(len>.0625f && len<16)) return 0;
    for(int i=0;i<12;i++) if(!(w[i]>-1e5f && w[i]<1e5f)) return 0;
    int tx=(int)(w[3]*4+4e5f),ty=(int)(w[7]*4+4e5f);      /* a building keeps its look between LODs and visits */
    float seed=plHash((DWORD)tx,(DWORD)ty,77),state=plHash((DWORD)tx,(DWORD)ty,78);
    float mean=(layer[0]+layer[1]+layer[2])*(1.f/3);
    static const float warm[3]={1.10f,.92f,.82f};      /* the map is half pale stone, fired brick is wanted */
    for(int i=0;i<3;i++) {      /* the game tints the sample again: keep the brightness, not the hue */
        float q=layer[i]>.01f && mean>.01f ? mean/layer[i] : 1;
        c[i]=(q<.5f ? .5f : q>2 ? 2 : q)*warm[i];
    }
    c[3]=fade;
    /* A quarter of the houses are nearly clean, the rest lose 10 to 22 % in the middle of a wall. */
    float share=state<.25f ? -.06f : .10f+.12f*(state-.25f)*(1/.75f);
    c[4]=-1/3.2f; c[5]=1+low*(1/3.2f); c[6]=.15f; c[7]=share-1-.5f*plDef[3][1];
    if(!(low>-1e5f)) { c[4]=0; c[5]=0; }
    for(int a=0;a<2;a++) {
        float *q=c+8+4*a,s=0,unit=1/sq(len);
        for(int i=0;i<3;i++) { q[i]=w[4*i+a]*unit; s+=q[i]*w[4*i+3]; }
        q[3]=(a?331:397)*seed-s;      /* long enough to reach every row of the sheared tile */
        c[16+a]=q[3]+s+.5f*(box[2*a]+box[2*a+1])*len*unit;
        c[18+a]=box[2*a+1]>box[2*a] ? .5f*(box[2*a+1]-box[2*a])*len*unit : 1e6f;
    }
    return 1;
}
#endif
