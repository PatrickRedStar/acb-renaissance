/* Shutters and flower boxes for the windows of the atlases
   R_Windows_01A (469065ea) and M_Windows_01A (b662d5f2). Sills, lintels,
   ledges and single stones are holds for climbing: nothing here may cover a
   horizontal edge or look like a new one. The sides of a frame are not. Portable CPU part: no D3D, heap or globals.
   Needs stone_mesh.h, ab(), sq(). Built against the 280 meshes of the game which
   use them: glass is a modelled quad with a part of the atlas on it, the
   atlas is stored upside down (v grows upwards), and all materials of a house
   share one vertex buffer, so walls, frames and grilles can be measured. */
#ifndef HOUSE_WINDOW_H
#define HOUSE_WINDOW_H
#define HW_WINDOWS 24
#define HW_VERTS 12288
#define HW_FACES 8192
#define HW_CELLS 160             /* glass triangles before merging */
#define HW_NEAR 1536
#define HW_UNIT 3.81481368e-6f   /* c4.x of the game's vertex shader */
#define HW_LEAF .020f            /* projection from the supporting surface, metres */
#define HW_FRAME .16f            /* unevenness allowed under a shutter, which hangs over the side of the frame */
#define HW_STEP .018f            /* a horizontal edge this high is a hold; the game has some of 2 cm */
#define HW_OUT .13f              /* the free end of an open shutter stands out by this at most */
#define HW_EDGE .05f             /* front of a real sill left free by a flower box */
#define HW_BOX .14f              /* deepest flower box */
#define HW_BOX_MIN .055f
#define HW_CLEAR 12              /* rows of bare wall, .30 m, on every side of a box that hangs */
#define HW_DEEP .35f             /* deepest accepted window recess */
#define HW_FRONT 1.f             /* anything up to here in front of the wall blocks */

/* Far copies of houses in the game: atlas, its faces, all faces; no near copy has the
   same numbers. They lack windows, stones and holds, so they never decide about
   details: they carry those of the near copy in the same place. */
static int hwCoarse(int skin,unsigned n,unsigned faces) {
    static const unsigned short copy[][3]={
        {0,2,1255},{0,4,370},{0,4,1219},{0,8,48},{0,10,783},{0,12,641},{0,15,1507},{0,16,494},{0,16,506},{0,16,1949},{0,18,256},
        {0,20,68},{0,20,529},{0,20,764},{0,22,859},{0,24,487},{0,26,667},{0,28,283},{0,28,499},{0,28,650},{0,32,173},{0,48,396},
        {0,48,585},{0,48,604},{0,48,983},{0,50,310},{0,61,1012},{0,72,3184},{0,80,819},{0,80,1838},{0,84,871},{0,88,497},
        {0,90,901},{0,94,1337},{0,101,635},{0,102,919},{0,104,545},{0,106,719},{0,106,1067},{0,106,1248},{0,110,450},
        {0,116,775},{0,116,1143},{0,124,1869},{0,128,3285},{0,131,1818},{0,132,915},{0,132,1442},{0,136,919},{0,136,3523},
        {0,140,856},{0,156,998},{0,160,1071},{0,194,471},{0,196,1524},{0,200,1271},{0,202,1777},{0,230,2590},{0,232,1001},
        {0,234,1508},{0,242,1565},{0,268,2066},{0,274,802},{0,292,1790},{0,304,1335},{0,307,2743},{0,326,1947},{0,346,2123},
        {0,405,1857},{0,568,2962},{1,4,1007},{1,6,182},{1,6,1095},{1,10,273},{1,10,461},{1,12,1204},{1,22,1226},{1,28,705},
        {1,28,935},{1,28,1557},{1,28,1597},{1,36,830},{1,36,1425},{1,36,1537},{1,40,900},{1,42,934},{1,48,151},{1,49,735},
        {1,63,1510},{1,64,206},{1,64,532},{1,64,1864},{1,66,570},{1,68,432},{1,74,535},{1,82,3188},{1,84,987},{1,90,739},
        {1,94,731},{1,94,1598},{1,96,651},{1,105,648},{1,112,490},{1,120,664},{1,130,715},{1,150,918},{1,212,1930},{1,214,660},
        {1,218,926},{1,222,794},{1,232,993},{1,236,637},{1,236,1217},{1,238,428},{1,260,1182},{1,264,1441},{1,296,739},
        {1,312,999},{1,315,1561},{1,363,1535},{1,384,728},{1,384,1576},{1,394,1116},{1,448,1117},{1,476,2021},{1,568,1565},
        {1,598,995}
    };
    for(unsigned i=0;i<sizeof copy/sizeof *copy;i++) if(copy[i][0]==skin && copy[i][1]==n && copy[i][2]==faces) return 1;
    return 0;
}
/* The faces of one house around the window's faces first..first+n in an index
   buffer that may hold more meshes. In all 280 meshes of the game the materials
   use separate rising vertex ranges and the first face is 0 1 2, so lower
   indices belong to the house up to that face, higher ones until they drop. */
static int hwSpan(const SwU16 *ix,unsigned total,unsigned first,unsigned n,unsigned *from,unsigned *to,unsigned *count) {
    unsigned lo=65536,hi=0,a=first,b=first+n;
    if(!n || first>total || n>total-first || n>HW_FACES) return 0;
    for(unsigned i=3*a;i<3*b;i++) { if(ix[i]<lo) lo=ix[i]; if(ix[i]>hi) hi=ix[i]; }
#define HW_START(f) (ix[3*(f)]==0 && ix[3*(f)+1]==1 && ix[3*(f)+2]==2)
    while(!HW_START(a)) {
        const SwU16 *t=ix+3*a-3;
        if(!a || b-a==HW_FACES || t[0]>=lo || t[1]>=lo || t[2]>=lo) return 0;
        a--;
    }
#undef HW_START
    for(;b<total;b++) {
        const SwU16 *t=ix+3*b;
        if(t[0]<=hi || t[1]<=hi || t[2]<=hi) break;
        if(b-a==HW_FACES) return 0;
    }
    *from=a; *to=b; *count=0;
    for(unsigned i=3*a;i<3*b;i++) if(ix[i]>=*count) *count=ix[i]+1u;
    return *count<=HW_VERTS;
}

/* Glass in atlas pixels of a 2576x1288 view. open: may get shutters, 2 for a round top built as a fan. */
typedef struct { float u0,v0,u1,v1; int open; } HwZone;
#define HW_U(x) ((x)*(1.f/2576))
#define HW_V(y) ((y)*(1.f/1288))
#define HW_ZONE(a,b,c,d,o) {HW_U((a)-8),HW_V((b)-8),HW_U((c)+8),HW_V((d)+8),o}
/* Some were measured in a view of 2048x1024. */
#define HW_M(x) ((x)*(2576.f/2048))
#define HW_MID(a,b,c,d,o) HW_ZONE(HW_M(a),HW_M(b),HW_M(c),HW_M(d),o)
static const HwZone hwRich[]={
    HW_ZONE( 322, 335, 526, 985,1),   /* barred */
    HW_ZONE( 526, 335, 728,1190,0),   /* closed louvres */
    HW_MID( 734, 276,1062, 898,1),   /* leaded glass */
    HW_MID(1310,  40,1512, 290,1),   /* square lattice */
    HW_ZONE(1585, 490,1965,1050,1),   /* bottle glass */
    HW_ZONE(2055,   0,2350, 292,1),   /* panes below the arch */
    HW_ZONE(2110, 765,2402,1222,0),   /* closed grey shutters */
    HW_ZONE( 975,  30,1120, 212,1),   /* small barred */
    HW_ZONE(   0, 645, 222,1240,0)    /* closed brown shutters */
};
static const HwZone hwPlain[]={
    HW_MID(  14,  58, 174, 106,1), HW_MID(  14, 122, 174, 314,1), HW_MID(  14, 340, 174, 467,1),   /* barred */
    HW_MID(   6, 590, 166,1010,1),
    HW_MID( 366, 100, 450, 387,1), HW_MID( 488, 100, 648, 406,1),   /* fine lattice */
    HW_MID( 980,   6,1190, 354,1),                                  /* wide lattice, one half */
    HW_MID(1176,   2,1376, 546,0),                                  /* closed boards */
    HW_MID(1392, 168,1560, 428,1), HW_MID(1408,  26,1696,  90,1),
    HW_MID(1216, 568,1300, 932,2),                                  /* round arch, one half */
    HW_MID(1724, 112,1862, 524,1), HW_MID(1898, 112,2038, 503,1),
    HW_MID( 850, 850, 975, 960,1), HW_MID(1066, 832,1172, 986,1)
};
/* What an atlas offers. Shutter: columns from the hinge, then rails and fields
   in turn from the bottom. The rest are rectangles u0 v0 u1 v1, v0 at the top. */
typedef struct {
    unsigned key; const HwZone *zone; int zones,louvre,rows;
    float a[4],b[8],board[4],iron[4];
} HwSkin;
#define HW_RECT(a,b,c,d) {HW_U(a),HW_V(b),HW_U(c),HW_V(d)}
#define HW_N(x) (int)(sizeof(x)/sizeof(*(x)))
static const HwSkin hwSkin[]={
    {0x469065eau,hwRich,HW_N(hwRich),1,5,{2,34,188,218},{648,697,985,1040,1203,1238},
        HW_RECT(192,1230,214,660),HW_RECT(7,778,20,700)},
    {0xb662d5f2u,hwPlain,HW_N(hwPlain),0,7,{HW_M(1179),HW_M(1227),HW_M(1340),HW_M(1374)},
        {HW_M(2),HW_M(14),HW_M(178),HW_M(201),HW_M(346),HW_M(380),HW_M(512),HW_M(544)},
        HW_RECT(HW_M(1178),HW_M(785),HW_M(1206),HW_M(560)),HW_RECT(HW_M(1330),HW_M(193),HW_M(1360),HW_M(180))}
};
enum { HW_SKINS=sizeof(hwSkin)/sizeof(*hwSkin) };

typedef struct { float p[4],uv[2],light; SwU8 normal[4],tangent[4],color[4]; } HwSource;
/* A whole house in model units. first, n: the faces drawn with this atlas. */
typedef struct { HwSource v[HW_VERTS]; SwU16 ix[HW_FACES*3]; unsigned count,faces,first,n; int skin; } HwMesh;
/* Glass on the wall plane dot(n,p)=d. x along up x n, y up, metres. */
typedef struct { float n[3],d,x0,x1,y0,y1,area; int zone,face,open,sure; } HwGlass;
typedef struct { float light; SwU8 color[4]; } HwTone;
typedef struct {
    float o[3],r[3],u[3],n[3];   /* bottom centre of the glass in metres, unit axes */
    float w,h;
    int winding,tangent,binormal,open,barred,skin;
    float hinge[2],leaf[2],lo[2],hi[2];     /* 0 left, 1 right; leaf 0 = none; hi: height of the hinge */
    float foot,head,sn[2],cs[2];            /* lower and upper end of the shutters, how far each is open */
    unsigned seed;                          /* flower box: 0 none */
    int hung;                               /* on brackets under the window, not on a sill */
    float top,back,depth,reach;             /* its seat, the wall behind, its size, the most plants may stand out */
    HwTone tone[3];                         /* leaves, box */
} HwWindow;
typedef struct {
    unsigned glass,slanted,ragged,size,crowded,part,arch,group,twin,barred,noleaf,noseat,boxes,hung;
} HwWhy;
typedef struct { short p[4]; SwU8 normal[4],tangent[4]; short uv[2]; SwU8 light[4],color[4]; } HwVertex;
typedef char HwCheck[sizeof(HwVertex)==28 && sizeof(HwSource)==40 && HW_VERTS<65536 ? 1 : -1];

static float hwDot(const float *a,const float *b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static void hwCross(const float *a,const float *b,float *o) {
    float x=a[1]*b[2]-a[2]*b[1],y=a[2]*b[0]-a[0]*b[2],z=a[0]*b[1]-a[1]*b[0];
    o[0]=x; o[1]=y; o[2]=z;
}
static int hwNorm(float *a) {
    float l=hwDot(a,a);
    if(!(l>1e-12f && l<1e12f)) return 0;
    l=1/sq(l);
    for(int i=0;i<3;i++) a[i]*=l;
    return 1;
}
static float hwDist(const float *a,const float *b) {
    float d[3]={a[0]-b[0],a[1]-b[1],a[2]-b[2]};
    return sq(hwDot(d,d));
}
/* How the glass maps its picture. The game's shader uses B = sign(w) * N x T.
   Learn how T and B relate to the texture axes and repeat that on new faces. */
static int hwBasis(const HwMesh *m,unsigned f,float scale,const float *up,float *n,int *winding,int *tangent,int *binormal) {
    const SwU16 *ix=m->ix+3*f;
    const HwSource *v[3]={m->v+ix[0],m->v+ix[1],m->v+ix[2]};
    float a[3],b[3],g[3],tu[3],tv[3],t[3]={0};
    float u1=v[1]->uv[0]-v[0]->uv[0],v1=v[1]->uv[1]-v[0]->uv[1],u2=v[2]->uv[0]-v[0]->uv[0],v2=v[2]->uv[1]-v[0]->uv[1];
    float det=(u1*v2-u2*v1)*256;
    n[0]=n[1]=n[2]=0;
    if(!(ab(det)>1e-6f)) return 0;
    for(int k=0;k<3;k++) {
        a[k]=(v[1]->p[k]-v[0]->p[k])*scale; b[k]=(v[2]->p[k]-v[0]->p[k])*scale;
        tu[k]=(a[k]*v2-b[k]*v1)*16/det; tv[k]=(b[k]*u1-a[k]*u2)*16/det;
        for(int j=0;j<3;j++) { n[k]+=v[j]->normal[k]-127.f; t[k]+=v[j]->tangent[k]-127.f; }
    }
    hwCross(a,b,g);
    if(!hwNorm(g) || !hwNorm(n) || !hwNorm(t)) return 0;
    float side=hwDot(g,n);
    if(ab(side)<.8f) return 0;
    *winding=side>0?1:-1;
    for(int k=0;k<3;k++) n[k]=g[k]**winding;
    float lu=sq(hwDot(tu,tu)),lv=sq(hwDot(tv,tv));
    /* A straight picture on a vertical wall. The atlas keeps arched windows upside down. */
    float level=ab(hwDot(tu,up)),plumb=ab(hwDot(tv,up));
    if(ab(hwDot(n,up))>.03f || plumb<.97f*lv || level>.2f*lu) return 0;
    *tangent=hwDot(t,tu)>0?1:-1;
    hwCross(n,t,g);
    *binormal=hwDot(g,tv)*v[0]->p[3]>0?1:-1;
    /* On the seam of two mirrored halves the vertices disagree, in the fan of an arch the
       picture leans a little: glass, but no teacher. */
    return plumb>=.995f*lv && level<=.05f*lu && v[0]->p[3]==v[1]->p[3] && v[0]->p[3]==v[2]->p[3] ? 1 : 2;
}
static void hwAxes(const float *n,const float *up,float *r) { hwCross(up,n,r); hwNorm(r); }
static int hwZoneOf(const HwMesh *m,unsigned f) {
    float q[3][2];
    const SwU16 *t=m->ix+3*f;
    for(int k=0;k<2;k++) {
        float c=0;
        for(int j=0;j<3;j++) c+=q[j][k]=m->v[t[j]].uv[k]*16;
        int s=swFloor(c*(1.f/3));
        for(int j=0;j<3;j++) q[j][k]-=s;
    }
    /* Frames borrow thin strips from the rim of the glass, only a fan has panes that thin. */
    int thin=0;
    for(int k=0;k<2;k++) {
        float lo=q[0][k],hi=lo;
        for(int j=1;j<3;j++) { if(q[j][k]<lo) lo=q[j][k]; if(q[j][k]>hi) hi=q[j][k]; }
        thin|=hi-lo<(k?36.f/1024:36.f/2048);
    }
    for(int z=0;z<hwSkin[m->skin].zones;z++) {
        const HwZone *g=hwSkin[m->skin].zone+z;
        int in=1;
        for(int j=0;j<3;j++) in&=q[j][0]>=g->u0 && q[j][0]<=g->u1 && q[j][1]>=g->v0 && q[j][1]<=g->v1;
        if(in) return thin && g->open<2?-1:z;
    }
    return -1;
}
/* Merge touching glass triangles on one plane into rectangles. Returns the
   number of rectangles kept in g, all of them block shutters of neighbours. */
static unsigned hwCollect(const HwMesh *m,float scale,const float *up,HwGlass *g,HwWhy *why) {
    unsigned n=0,kept=0;
    for(unsigned f=m->first;f<m->first+m->n;f++) {
        int z=hwZoneOf(m,f),w,t,b;
        if(z<0) continue;
        HwGlass c={{0},0,1e9f,-1e9f,1e9f,-1e9f,0,z,(int)f,hwSkin[m->skin].zone[z].open,0};
        float r[3],q[3][2];
        int basis=hwBasis(m,f,scale,up,c.n,&w,&t,&b);
        if(!basis) { why->slanted++; continue; }
        c.sure=basis==1;
        hwAxes(c.n,up,r);
        for(int j=0;j<3;j++) {
            float p[3];
            for(int k=0;k<3;k++) p[k]=m->v[m->ix[3*f+j]].p[k]*scale;
            q[j][0]=hwDot(p,r); q[j][1]=hwDot(p,up); c.d+=hwDot(p,c.n)*(1.f/3);
            if(q[j][0]<c.x0) c.x0=q[j][0];
            if(q[j][0]>c.x1) c.x1=q[j][0];
            if(q[j][1]<c.y0) c.y0=q[j][1];
            if(q[j][1]>c.y1) c.y1=q[j][1];
        }
        c.area=ab((q[1][0]-q[0][0])*(q[2][1]-q[0][1])-(q[1][1]-q[0][1])*(q[2][0]-q[0][0]))*.5f;
        /* Bars and mouldings also borrow slivers of the glass. */
        if(c.area<.004f || c.x1-c.x0<.06f || c.y1-c.y0<.06f) continue;
        if(n==HW_CELLS) { why->crowded++; return 0; }
        g[n++]=c;
    }
    for(int again=1;again;) {
        again=0;
        for(unsigned i=0;i<n;i++) for(unsigned j=i+1;j<n;j++) {
            HwGlass *a=g+i,*b=g+j;
            if(hwDot(a->n,b->n)<.9995f || ab(a->d-b->d)>.03f || a->open!=b->open ||
               a->x0>b->x1+.02f || b->x0>a->x1+.02f || a->y0>b->y1+.02f || b->y0>a->y1+.02f) continue;
            /* Glass that only meets at a corner is not one window. */
            float x=(a->x1<b->x1?a->x1:b->x1)-(a->x0>b->x0?a->x0:b->x0),y=(a->y1<b->y1?a->y1:b->y1)-(a->y0>b->y0?a->y0:b->y0);
            if(x<.05f && y<.05f) continue;
            if(b->sure>a->sure || (b->sure==a->sure && b->area>a->area)) { a->face=b->face; a->sure=b->sure; }
            if(b->x0<a->x0) a->x0=b->x0;
            if(b->x1>a->x1) a->x1=b->x1;
            if(b->y0<a->y0) a->y0=b->y0;
            if(b->y1>a->y1) a->y1=b->y1;
            a->area+=b->area;
            *b=g[--n]; j--; again=1;
        }
    }
    for(unsigned i=0;i<n;i++) if(g[i].area>=.03f) g[kept++]=g[i];
    /* Lights of one window behind a mullion or transom: equal sides, small gap.
       Paired lights of the game stand up to .40 m apart, windows from .59 m.
       The gap counts as glass, bars are looked for later. */
    for(int again=1;again;) {
        again=0;
        for(unsigned i=0;i<kept;i++) for(unsigned j=i+1;j<kept;j++) {
            HwGlass *a=g+i,*b=g+j;
            if(hwDot(a->n,b->n)<.9995f || ab(a->d-b->d)>.05f) continue;
            float gx=(a->x0>b->x0?a->x0:b->x0)-(a->x1<b->x1?a->x1:b->x1),gy=(a->y0>b->y0?a->y0:b->y0)-(a->y1<b->y1?a->y1:b->y1);
            int over=ab(a->x0-b->x0)<.06f && ab(a->x1-b->x1)<.06f && gy>-.02f && gy<.2f;
            int beside=ab(a->y0-b->y0)<.06f && ab(a->y1-b->y1)<.06f && gx>-.02f && gx<.42f;
            if(!over && !beside) continue;
            float gap=over?gy*(a->x1-a->x0):gx*(a->y1-a->y0);
            if(b->sure>a->sure || (b->sure==a->sure && b->area>a->area)) { a->face=b->face; a->sure=b->sure; a->d=b->d; }
            if(b->x0<a->x0) a->x0=b->x0;
            if(b->x1>a->x1) a->x1=b->x1;
            if(b->y0<a->y0) a->y0=b->y0;
            if(b->y1>a->y1) a->y1=b->y1;
            a->area+=b->area+(gap>0?gap:0); a->open&=b->open;
            *b=g[--kept]; j--; again=1;
        }
    }
    why->glass+=kept;
    return kept;
}
static unsigned hwWindows(const HwMesh *m,float scale,const float *up,const HwGlass *g,unsigned n,HwWindow *out,HwWhy *why) {
    unsigned count=0;
    for(unsigned i=0;i<n;i++) {
        const HwGlass *a=g+i;
        HwWindow w={0};
        w.w=a->x1-a->x0; w.h=a->y1-a->y0;
        float fill=a->area/(w.w*w.h);
        /* A round top takes up to a tenth off the rectangle. */
        if(!(fill>.88f && fill<1.06f && a->sure)) { why->ragged++; continue; }
        /* Glass left directly above or below: only a part of a window. */
        int part=0;
        for(unsigned j=0;j<n;j++) if(j!=i && hwDot(a->n,g[j].n)>.99f && ab(a->d-g[j].d)<.15f &&
            g[j].x0<a->x1-.05f && g[j].x1>a->x0+.05f && g[j].y0<a->y1+.2f && g[j].y1>a->y0-.2f) part=1;
        if(part) { why->ragged++; continue; }
        if(!(w.w>=.25f && w.w<=2.4f && w.h>=.35f && w.h<=4)) { why->size++; continue; }
        if(!hwBasis(m,(unsigned)a->face,scale,up,w.n,&w.winding,&w.tangent,&w.binormal)) continue;
        hwAxes(w.n,up,w.r);
        memcpy(w.u,up,sizeof w.u);
        hwCross(w.r,w.u,w.n);           /* exactly square axes */
        for(int k=0;k<3;k++) w.o[k]=w.r[k]*(a->x0+a->x1)*.5f+w.u[k]*a->y0+w.n[k]*a->d;
        w.open=a->open; w.skin=m->skin;
        if(count==HW_WINDOWS) { why->crowded++; break; }
        out[count++]=w;
    }
    return count;
}
/* Cells of the height map around one window. */
#define HW_G .025f
#define HW_MX 240
#define HW_MY 240
#define HW_LOW 56                /* rows below the glass */
/* Triangles around one window in its own axes: x right, y up, h out. */
typedef struct { float p[3][3],area; unsigned face; int bar; } HwTri;
typedef struct { HwTri t[HW_NEAR]; unsigned n; } HwNear;
static int hwGather(const HwMesh *in,float scale,const HwWindow *w,HwNear *s) {
    s->n=0;
    for(unsigned f=0;f<in->faces;f++) {
        HwTri t;
        float lo[3]={1e9f,1e9f,1e9f},hi[3]={-1e9f,-1e9f,-1e9f};
        for(int j=0;j<3;j++) {
            const HwSource *v=in->v+in->ix[3*f+j];
            float d[3];
            for(int k=0;k<3;k++) d[k]=v->p[k]*scale-w->o[k];
            t.p[j][0]=hwDot(d,w->r); t.p[j][1]=hwDot(d,w->u); t.p[j][2]=hwDot(d,w->n);
            for(int k=0;k<3;k++) { if(t.p[j][k]<lo[k]) lo[k]=t.p[j][k]; if(t.p[j][k]>hi[k]) hi[k]=t.p[j][k]; }
        }
        if(hi[0]<-w->w-.5f || lo[0]>w->w+.5f || hi[1]<-HW_LOW*HW_G || lo[1]>w->h+.4f ||
           hi[2]<-.04f || lo[2]>HW_FRONT) continue;
        t.area=(t.p[1][0]-t.p[0][0])*(t.p[2][1]-t.p[0][1])-(t.p[1][1]-t.p[0][1])*(t.p[2][0]-t.p[0][0]);
        if(ab(t.area)<1e-6f) continue;
        t.face=f; t.bar=0;
        if(s->n==HW_NEAR) return 0;
        s->t[s->n++]=t;
    }
    return 1;
}
/* Outermost surface in front of the glass at (x,y). Returns its place in s or -1. */
static int hwTop(const HwNear *s,float x,float y,float *h) {
    int best=-1;
    for(unsigned i=0;i<s->n;i++) {
        const HwTri *t=s->t+i;
        float k=1/t->area;
        float b=((x-t->p[0][0])*(t->p[2][1]-t->p[0][1])-(y-t->p[0][1])*(t->p[2][0]-t->p[0][0]))*k;
        float c=((t->p[1][0]-t->p[0][0])*(y-t->p[0][1])-(t->p[1][1]-t->p[0][1])*(x-t->p[0][0]))*k;
        if(b<-1e-4f || c<-1e-4f || b+c>1.0001f) continue;
        float z=t->p[0][2]+b*(t->p[1][2]-t->p[0][2])+c*(t->p[2][2]-t->p[0][2]);
        if(z>=-.04f && z<=HW_FRONT && (best<0 || z>*h)) { *h=z; best=(int)i; }
    }
    return best;
}
/* The same as a face of the house, -1 also where a grille is on top. */
static int hwSurface(const HwNear *s,float x,float y,float *h) {
    int i=hwTop(s,x,y,h);
    return i<0 || s->t[i].bar ? -1 : (int)s->t[i].face;
}
static void hwTone(const HwMesh *in,int face,HwTone *t) {
    const SwU16 *ix=in->ix+3*face;
    t->light=0;
    for(int j=0;j<3;j++) t->light+=in->v[ix[j]].light*(1.f/3);
    for(int k=0;k<4;k++) t->color[k]=(SwU8)((in->v[ix[0]].color[k]+in->v[ix[1]].color[k]+in->v[ix[2]].color[k]+1)/3);
}
static int hwGrow(float *lo,float *hi,float h,float flat) {
    float a=h<*lo?h:*lo,b=h>*hi?h:*hi;
    if(b-a>flat || b>HW_DEEP) return 0;
    *lo=a; *hi=b;
    return 1;
}
/* Heights of everything in front of the glass plane around one window. */
typedef struct { float h[HW_MY][HW_MX]; SwU8 bar[HW_MY][HW_MX]; } HwMap;
static void hwMap(const HwNear *s,HwMap *m) {
    for(int r=0;r<HW_MY;r++) for(int c=0;c<HW_MX;c++) { m->h[r][c]=-1; m->bar[r][c]=0; }
    for(unsigned i=0;i<s->n;i++) {
        const HwTri *t=s->t+i;
        float q[3][2],k=1/(t->area/(HW_G*HW_G));
        int lo[2],hi[2];
        for(int j=0;j<3;j++) { q[j][0]=t->p[j][0]/HW_G+HW_MX/2; q[j][1]=t->p[j][1]/HW_G+HW_LOW; }
        for(int a=0;a<2;a++) {
            float l=q[0][a],h=l;
            for(int j=1;j<3;j++) { if(q[j][a]<l) l=q[j][a]; if(q[j][a]>h) h=q[j][a]; }
            int top=(a?HW_MY:HW_MX)-1;
            lo[a]=l<0?0:l>top?top+1:swFloor(l); hi[a]=h<0?-1:h>top?top:swFloor(h)+1;
            if(hi[a]>top) hi[a]=top;
        }
        for(int r=lo[1];r<=hi[1];r++) for(int c=lo[0];c<=hi[0];c++) {
            float b=((c-q[0][0])*(q[2][1]-q[0][1])-(r-q[0][1])*(q[2][0]-q[0][0]))*k;
            float d=((q[1][0]-q[0][0])*(r-q[0][1])-(q[1][1]-q[0][1])*(c-q[0][0]))*k;
            if(b<-1e-3f || d<-1e-3f || b+d>1.001f) continue;
            float z=t->p[0][2]+b*(t->p[1][2]-t->p[0][2])+d*(t->p[2][2]-t->p[0][2]);
            if(z>=-.04f && z<=HW_FRONT && z>m->h[r][c]) { m->h[r][c]=z; m->bar[r][c]=(SwU8)(t->bar!=0); }
        }
    }
}
/* How the picture runs on a face: u and v per metre along x and y. */
static void hwRuns(const HwMesh *in,const HwTri *t,float *o) {
    const SwU16 *ix=in->ix+3*t->face;
    float x1=t->p[1][0]-t->p[0][0],y1=t->p[1][1]-t->p[0][1],x2=t->p[2][0]-t->p[0][0],y2=t->p[2][1]-t->p[0][1];
    for(int k=0;k<2;k++) {
        float a=in->v[ix[1]].uv[k]-in->v[ix[0]].uv[k],b=in->v[ix[2]].uv[k]-in->v[ix[0]].uv[k];
        o[k]=(a*y2-b*y1)/t->area; o[2+k]=(b*x1-a*x2)/t->area;
    }
}
/* A flower box on brackets, on bare wall under the window: no horizontal edge, so no
   hold, within HW_CLEAR cells of it, one plain picture behind it, no relief or coat of
   arms, and above the heads in the street. */
static int hwHang(const HwMesh *in,const HwNear *s,const HwMap *m,const HwGlass *g,unsigned n,HwWindow *w) {
    float a=w->w*.4f<.55f?w->w*.4f:.55f,x=hwDot(w->o,w->r),d=hwDot(w->o,w->n),up=hwDot(w->o,w->u),hi=0,h=0;
    int half=swFloor(a/HW_G)+1,wide=half+HW_CLEAR,run=0,r=HW_LOW-1;
    if(wide>=HW_MX/2) return 0;
    for(;r>=0 && run<2*HW_CLEAR+6;r--) {
        float lo=1e9f,most=-1;
        int bad=0;
        for(int c=HW_MX/2-wide;c<=HW_MX/2+wide;c++) {
            float z=m->h[r][c];
            bad|=z<=-1 || m->bar[r][c] || ab(z-m->h[r+1][c])>=HW_STEP || ab(z-m->h[r+2][c])>=HW_STEP;
            if(c<HW_MX/2-half || c>HW_MX/2+half) continue;
            if(z<lo) lo=z;
            if(z>most) most=z;
        }
        if(bad || most-lo>.03f) { run=0; continue; }
        hi=run++ && hi>most?hi:most;
    }
    if(run<2*HW_CLEAR+6) return 0;
    w->top=(r+1+HW_CLEAR-HW_LOW)*HW_G;
    if(up+w->top<1.9f) return 0;
    for(unsigned i=0;i<n;i++) if(hwDot(g[i].n,w->n)>.99f && ab(g[i].d-d)<.5f && g[i].x0<x+a+.3f && g[i].x1>x-a-.3f &&
        g[i].y0<up+w->top+.45f && g[i].y1>up+w->top-.3f && g[i].y1<=up+.01f) return 0;
    int mid=hwTop(s,0,w->top+.05f,&h);
    if(mid<0 || w->top<-.7f) return 0;
    float plain[4],here[4],size=0;
    hwRuns(in,s->t+mid,plain);
    for(int k=0;k<4;k++) size+=ab(plain[k]);
    for(int j=-3;j<=5;j++) for(int i=-6;i<=6;i++) {
        int t=hwTop(s,(a+.1f)*i/6,w->top+.07f*j,&h);
        if(t<0) return 0;
        hwRuns(in,s->t+t,here);
        for(int k=0;k<4;k++) if(ab(here[k]-plain[k])>.1f*size) return 0;
    }
    w->back=hi+.003f; w->depth=.12f; w->reach=w->depth+.05f; w->hung=1;
    hwTone(in,(int)s->t[mid].face,w->tone+2);
    return 1;
}
/* Largest rectangle beside the glass that crosses no horizontal edge: shorter
   or narrower rather than none. Rows and columns are cells of the map. */
typedef struct { int start,cols,low,high; } HwPatch;
static int hwCell(const HwWindow *w,int side,int i) { int n=swFloor(w->w*.5f/HW_G+.1f)+1+i; return HW_MX/2+(side?n:-n); }
static int hwPatch(const HwMap *m,const HwWindow *w,int side,float room,HwPatch *best) {
    float limit=w->w*.5f,least=.25f*w->w,score=0;
    if(least<.14f) least=.14f;
    if(least>.35f) least=.35f;
    int bottom=HW_LOW+1,top=HW_LOW+swFloor(w->h/HW_G)-1,need=swFloor(.45f*w->h/HW_G);
    if(top>HW_MY-5) return 0;
    /* A stone bar in the opening level with the head of the leaves: end below it, or they hide its ends from the side. */
    for(int r=top;r>top-7 && r>bottom;r--) {
        int c=HW_MX/2+swFloor(w->w*.25f/HW_G),d=HW_MX-c;
        if(!m->bar[r][c] && !m->bar[r][d] && m->h[r][c]-m->h[r-1][c]>=.04f && m->h[r][d]-m->h[r-1][d]>=.04f) { top=r-3; break; }
    }
    /* A stone transom is a hold up to its ends in the frame: hang the leaf outside the frame. */
    int transom=0,rim=HW_MX/2+(side?1:-1)*swFloor(w->w*.4f/HW_G);
    for(int r=bottom+4;r<=top-6;r++) transom|=m->h[r][rim]>=.04f && !m->bar[r][rim] && m->h[r][rim]-m->h[r+2][rim]>=.04f && m->h[r][HW_MX/2+(rim-HW_MX/2)/2]>=.04f;
    for(int start=transom?4:0;start<16;start++) {
        /* Away from the glass a leaf hangs on the edge of a frame or an opening, never on bare wall. */
        if(start) {
            int edge=0,a=hwCell(w,side,start-1),b=hwCell(w,side,start);
            if(a<0 || b<0 || a>=HW_MX || b>=HW_MX) break;
            for(int i=1;i<4;i++) { int r=bottom+(top-bottom)*i/4; edge+=ab(m->h[r][a]-m->h[r][b])>=.015f; }
            if(edge<2) continue;
        }
        float lo[HW_MY],hi[HW_MY];
        for(int r=bottom;r<=top;r++) { lo[r]=1e9f; hi[r]=-1e9f; }
        for(int i=start;(i+1)*HW_G<=room;i++) {
            int c=hwCell(w,side,i);
            if(c<0 || c>=HW_MX) break;
            for(int r=bottom;r<=top+2;r++) {
                float h=m->h[r][c];
                /* Not only its edge: the whole height of a moulding stays free. */
                int bad=h<=-1 || m->bar[r][c] || h>HW_DEEP;
                for(int d=1;d<=2;d++) bad|=ab(h-m->h[r+d][c])>=HW_STEP && m->h[r+d][c]<h;
                for(int d=1;d<=2;d++) bad|=ab(h-m->h[r-d][c])>=HW_STEP && m->h[r-d][c]<h && m->h[r-d][c]>-1;
                /* Seen from below, a leaf also hides what is just above it. */
                if(bad) for(int d=0;d<=2 && r-d>=bottom;d++) if(r-d<=top) hi[r-d]=1e9f;
                if(r>top) continue;
                if(h<lo[r]) lo[r]=h;
                if(h>hi[r]) hi[r]=h;
            }
            float width=(i-start+1)*HW_G;
            if(width<least) continue;
            float a=1e9f,b=-1e9f;
            for(int r=bottom,from=bottom;r<=top;r++) {
                if(lo[r]<a) a=lo[r];
                if(hi[r]>b) b=hi[r];
                if(b-a>HW_FRAME) {
                    if(hi[r]-lo[r]>HW_FRAME) { from=r+1; a=1e9f; b=-1e9f; }
                    else { from=r; a=lo[r]; b=hi[r]; }
                    continue;
                }
                float value=width*(r-from+1)*(1-.03f*start);
                if(r-from+1>=need && value>score) { score=value; *best=(HwPatch){start,i-start+1,from,r}; }
            }
            if(width>=limit) break;
        }
    }
    return score>0;
}
/* A pair of equal leaves, hinged at the glass or the frame, each a little open. */
static int hwLeaves(const HwMesh *in,const HwNear *s,const HwMap *m,HwWindow *w,const float *room,unsigned seed) {
    HwPatch p[2];
    if(!hwPatch(m,w,0,room[0],p) || !hwPatch(m,w,1,room[1],p+1)) return 0;
    int cols=p[0].cols<p[1].cols?p[0].cols:p[1].cols,low=p[0].low>p[1].low?p[0].low:p[1].low,high=p[0].high<p[1].high?p[0].high:p[1].high;
    if((high-low+1)*HW_G<.45f*w->h) return 0;       /* shutters of the lower lights only */
    w->foot=(low-HW_LOW-.5f)*HW_G; w->head=(high-HW_LOW+.5f)*HW_G;
    for(int side=0;side<2;side++) {
        float sign=side?1.f:-1.f,width=cols*HW_G,sn=.087f+.172f*(seed>>(side*8+3)&255)*(1.f/255),h=0;
        if(width>w->w*.5f) width=w->w*.5f;
        if(p[side].start>0) sn=.087f;       /* before a deep opening a wide leaf hides the transom from the side */
        if(sn*width>HW_OUT) sn=HW_OUT/width;
        w->hinge[side]=sign*(w->w*.5f+p[side].start*HW_G+.006f);
        w->leaf[side]=width;
        w->sn[side]=sn; w->cs[side]=sq(1-sn*sn);
        w->lo[side]=1e9f; w->hi[side]=-1e9f;
        /* The open leaf only has to clear what is below each part of it. */
        for(int i=0;i<cols;i++) for(int r=low;r<=high;r++) {
            float z=m->h[r][hwCell(w,side,p[side].start+i)];
            if(z<w->lo[side]) w->lo[side]=z;
            if(z-i*HW_G*sn>w->hi[side]) w->hi[side]=z-i*HW_G*sn;
        }
        w->hi[side]+=.004f;
        int f=hwSurface(s,w->hinge[side]+sign*width*.5f,(w->foot+w->head)*.5f,&h);
        if(f<0) return 0;
        hwTone(in,f,w->tone+side);
    }
    return 1;
}
/* A flower box on a real sill below the glass: against the glass, with the front
   edge of the sill free for hands and eyes. */
static int hwSeat(const HwMesh *in,const HwNear *s,HwWindow *w) {
    float a=(w->w*.4f<.55f?w->w*.4f:.55f)+.01f,front=0,step=0;
    int face=-1;
    for(int j=0;j<=30;j++) {
        float lo=1e9f,hi=-1e9f;
        int f=-1;
        for(int x=-2;x<=2;x++) {
            float h=0,t=0;
            f=hwSurface(s,a*x*.5f,-.01f*j-.01f,&h);
            if(f<0 || hwSurface(s,a*x*.5f,-.01f*j+.01f,&t)<0) { lo=-1; break; }
            if(h<lo) lo=h;
            if(t>hi) hi=t;
        }
        if(lo-hi>step+.005f) { step=lo-hi; front=lo; w->top=-.01f*j; face=f; }
    }
    if(face<0) return 0;
    /* Height of the sill just behind its front edge. */
    float below=w->top-.01f,above=w->top+.01f;
    for(int i=0;i<6;i++) {
        float y=(below+above)*.5f,h=0;
        if(hwSurface(s,0,y,&h)>=0 && h>=front-.02f) below=y; else above=y;
    }
    w->top=above;
    /* A rail under the glass that the plants would hide is a hold too. */
    for(int x=-1;x<=1;x++) for(float y=w->top+.1f;y<w->top+.32f;y+=.01f) {
        float h=0,t=0;
        if(hwSurface(s,a*x*.5f,y,&h)>=0 && hwSurface(s,a*x*.5f,y+.02f,&t)>=0 && h-t>=HW_STEP) return 0;
    }
    w->back=-1;
    for(int x=-6;x<=6;x++) for(int j=0;j<=8;j++) {
        float h=0;
        if(hwSurface(s,a*x/6,w->top+.008f+.017f*j,&h)<0) return 0;
        if(h>w->back) w->back=h;
    }
    w->back+=.003f;
    w->depth=front-HW_EDGE-w->back;
    if(w->depth<HW_BOX_MIN) return 0;
    if(w->depth>HW_BOX) w->depth=HW_BOX;
    w->reach=front-HW_EDGE*.4f-w->back;
    hwTone(in,face,w->tone+2);
    return 1;
}
/* A grille, balustrade or anything else standing in front of the glass. Mark
   it and whatever touches it, so that nothing is hung over its outer parts. */
static int hwBarred(HwNear *s,const HwWindow *w) {
    int any=0,hit[13][13],row[13]={0},col[13]={0},rows=0,cols=0;
    for(int j=0;j<=12;j++) for(int c=0;c<=12;c++) {
        float h=0;
        hit[j][c]=hwTop(s,w->w*(.92f*c/12-.46f),w->h*(.03f+.94f*j/12),&h);
        if(h<=.06f) hit[j][c]=-1;
        row[j]+=hit[j][c]>=0; col[c]+=hit[j][c]>=0;
    }
    /* A few rows or columns covered from end to end are transoms and mullions. */
    for(int i=0;i<=12;i++) { rows+=row[i]>=12; cols+=col[i]>=12; }
    for(int j=0;j<=12;j++) for(int c=0;c<=12;c++)
        if(hit[j][c]>=0 && !(row[j]>=12 && rows<=3) && !(col[c]>=12 && cols<=3)) any=s->t[hit[j][c]].bar=1;
    if(any) for(int ring=1;ring<=3;ring++) for(unsigned i=0;i<s->n;i++) if(s->t[i].bar==ring)
        for(unsigned j=0;j<s->n;j++) if(!s->t[j].bar) for(int k=0;k<9;k++) {
            const float *p=s->t[i].p[k/3],*q=s->t[j].p[k%3];
            if(ab(p[0]-q[0])<.002f && ab(p[1]-q[1])<.002f && ab(p[2]-q[2])<.002f) { s->t[j].bar=ring+1; break; }
        }
    return any;
}
/* Free width towards the nearest glass on the same wall, shared equally. */
static float hwRoom(const HwWindow *w,const HwGlass *g,unsigned n,int side) {
    float room=w->w*.5f+.42f,x=hwDot(w->o,w->r),y=hwDot(w->o,w->u),d=hwDot(w->o,w->n);
    for(unsigned i=0;i<n;i++) {
        if(hwDot(g[i].n,w->n)<.99f || ab(g[i].d-d)>.6f || g[i].y1<y-.2f || g[i].y0>y+w->h+.15f) continue;
        float gap=side?g[i].x0-x-w->w*.5f:x-w->w*.5f-g[i].x1;
        if(gap<-.01f) continue;
        gap=gap*.5f-.01f;
        if(gap<room) room=gap;
    }
    return room;
}
static unsigned hwMix(unsigned h) { h^=h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^h>>16; }
/* The picture may go on in the glass plane above or below. Straight sides: more
   lights of this window, take them in. Narrowing upwards: an arch, shutters end
   where it springs. Returns 1 for an arch, 2 for a larger window, or their sum;
   -1 when neither fits. */
static int hwGrown(const HwMesh *in,float scale,HwWindow *w,HwNear *s) {
    int arch=0,more=0,most=0;
    /* An arch already inside the rectangle: glass in the middle of the top, none
       in its corners. Go down to where both corners are glass. */
    for(int j=0;j<=(int)(w->h*25);j++) {
        float y=w->h-.03f-.02f*j,h[3]={1,1,1};
        for(int x=0;x<3;x++) if(hwTop(s,w->w*(.46f*(x-1)+(x==1?.06f:0)),y,h+x)<0) h[x]=1;
        int corners=(ab(h[0])<.015f)+(ab(h[2])<.015f);
        if(!j && (corners || ab(h[1])>.015f)) break;
        if(corners==2) { w->h=y; arch=1; break; }
    }
    const float spring=w->h;
    for(int side=0;side<2;side++) for(int turn=0;;turn++) {
        int end=0,wide=0;
        if(!turn) most=0;
        for(int j=1;j<=18 && j-end<=8;j++) {        /* 2 cm steps over bars of up to 14 cm */
            int c=0;
            for(int x=-2;x<=2;x++) {
                float h=1;
                int i=hwTop(s,w->w*(x?x*.23f:.06f),side?-.02f*j:w->h+.02f*j,&h);
                c+=i>=0 && s->t[i].face-in->first<in->n && ab(h)<.015f;
            }
            if(c>most) most=c;
            if(c) { end=j; wide=c>=3 && (side || c==most); }
        }
        if(end<6 && !more) break;                   /* a painted rim, not glass */
        if(!end) break;
        if(!wide) {
            if(side) return -1;
            arch=1; more=0; w->h=spring;            /* back to where the arch springs */
            if(turn && !hwGather(in,scale,w,s)) return -1;
            break;
        }
        if(turn==8 || w->h+.02f*end>4) return -1;
        w->h+=.02f*end;
        if(side) for(int k=0;k<3;k++) w->o[k]-=.02f*end*w->u[k];
        more=2;
        if(!hwGather(in,scale,w,s)) return -1;
    }
    return arch+more;
}
#define HW_HANG 3                /* of 4 windows with room for a hanging box */
/* done, nd: windows of this house fitted before. place: world position of the glass, decides about flowers for good.
   Returns whether anything can be built. */
static int hwFit(const HwMesh *in,float scale,HwWindow *w,const HwGlass *g,unsigned n,const HwWindow *done,unsigned nd,const float *place,HwWhy *why) {
    static HwNear s;
    if(!hwGather(in,scale,w,&s)) { why->crowded++; return 0; }
    /* A loose casement has no wall around it, and it may move. */
    float wall;
    if(hwTop(&s,-w->w*.5f-.27f,w->h*.5f,&wall)<0 && hwTop(&s,w->w*.5f+.27f,w->h*.5f,&wall)<0) return 0;
    int grown=hwGrown(in,scale,w,&s);
    if(grown<0) { why->part++; return 0; }
    why->arch+=grown&1; why->group+=grown>>1;
    /* Each light of a group grows to the same window: keep the first. */
    for(unsigned i=0;i<nd;i++) {
        const HwWindow *v=done+i;
        float d[3]={w->o[0]-v->o[0],w->o[1]-v->o[1],w->o[2]-v->o[2]},y=hwDot(d,v->u);
        if(hwDot(v->n,w->n)>.99f && ab(hwDot(d,v->n))<.3f && ab(hwDot(d,v->r))<(w->w+v->w)*.5f-.05f && y<v->h-.05f && y+w->h>.05f) { why->twin++; return 0; }
    }
    float room[2]={hwRoom(w,g,n,0),hwRoom(w,g,n,1)};
    w->barred=hwBarred(&s,w);
    why->barred+=w->barred;
    /* Whole metres: the coarse copy of a house gets the same answer. */
    unsigned h=2166136261u;
    for(int k=0;k<3;k++) h=hwMix(h^(unsigned)swFloor(place[k]+.37f)*16777619u);
    static HwMap map;
    hwMap(&s,&map);
    if(w->open && w->h>=.5f) {
        if(!hwLeaves(in,&s,&map,w,room,h)) { w->leaf[0]=w->leaf[1]=0; why->noleaf++; }
    }
    if(!w->barred && w->w>.5f) {
        if(!hwSeat(in,&s,w)) why->noseat++;
        else if(h>>19&7) { w->seed=h|1; why->boxes++; }
    }
    int beside=0;
    for(unsigned i=0;i<nd;i++) if(done[i].hung) {
        float q[3]={w->o[0]-done[i].o[0],w->o[1]-done[i].o[1],w->o[2]-done[i].o[2]};
        beside|=hwDot(q,q)<2.5f;
    }
    if(!w->seed && w->w>.5f && !beside && (h>>22&3)<HW_HANG && hwHang(in,&s,&map,g,n,w)) { w->seed=h|1; why->boxes++; why->hung++; }
    return w->leaf[0]>0 || w->seed;
}

/* Writer. Positions are SHORT4 with a common integer w, as in game meshes. */
typedef struct { HwVertex *v; unsigned quads,limit; float scale,step; int w; } HwOut;
static int hwRange(const HwWindow *w,unsigned n,float scale,HwOut *o) {
    float reach=0;
    for(unsigned i=0;i<n;i++) for(int k=0;k<3;k++) {
        float a=(ab(w[i].o[k])+w[i].w+w[i].h+1)/scale;
        if(a>reach) reach=a;
    }
    o->w=(int)(reach/(32767*HW_UNIT))+1;
    o->step=o->w*HW_UNIT; o->scale=scale;
    return o->w<=32767 && o->step*scale<=.003f;   /* 3 mm grid at worst */
}
static short hwRound(float x) { return (short)(x<0?x-.5f:x+.5f); }
/* Box face at c with edges a (texture u) and b (texture v) in window axes.
   Lengths collapse to the anchor: x and y by k, h by k. */
typedef struct { const HwWindow *w; const HwTone *tone; float x,y,h,kx,ky,kh,sn,cs; } HwPart;
static void hwQuad(HwOut *o,const HwPart *m,const float *c,const float *a,const float *b,const float *n,
                   float u0,float v0,float u1,float v1) {
    const HwWindow *w=m->w;
    float turned[4][3];
    if(o->quads>=o->limit) return;
    if(m->sn!=0) {
        /* Open about the upright axis at x, h. */
        const float *from[4]={c,a,b,n};
        for(int i=0;i<4;i++) {
            float x=from[i][0]-(i?0:m->x),h=from[i][2]-(i?0:m->h);
            turned[i][0]=x*m->cs-h*m->sn+(i?0:m->x); turned[i][1]=from[i][1]; turned[i][2]=x*m->sn+h*m->cs+(i?0:m->h);
        }
        c=turned[0]; a=turned[1]; b=turned[2]; n=turned[3];
    }
    float nn[3],t[3],bb[3],g[3],e[3],anchor[3]={m->x,m->y,m->h},gain[3]={m->kx,m->ky,m->kh};
    HwVertex q={0};
    for(int k=0;k<3;k++) {
        nn[k]=n[0]*w->r[k]+n[1]*w->u[k]+n[2]*w->n[k];
        t[k]=(a[0]*w->r[k]+a[1]*w->u[k]+a[2]*w->n[k])*(u1>u0?w->tangent:-w->tangent);
        bb[k]=(b[0]*w->r[k]+b[1]*w->u[k]+b[2]*w->n[k])*(v1>v0?w->binormal:-w->binormal);
    }
    hwNorm(t);
    hwCross(nn,t,g);
    q.p[3]=(short)(hwDot(g,bb)>0?o->w:-o->w);
    for(int k=0;k<3;k++) {
        q.normal[k]=(SwU8)(nn[k]*127+127.5f); q.tangent[k]=(SwU8)(t[k]*127+127.5f);
    }
    q.normal[3]=q.tangent[3]=127;
    memset(q.light,(int)(m->tone->light*255+.5f),4);
    memcpy(q.color,m->tone->color,4);
    hwCross(a,b,e);
    /* The window axes are right-handed, see hwWindows. */
    int forward=(hwDot(e,n)>0)==(w->winding>0);
    static const SwU8 S[4]={0,1,1,0},T[4]={0,0,1,1};
    HwVertex *out=o->v+4*o->quads++;
    for(int i=0;i<4;i++) {
        int j=forward?i:3-i;
        float l[3];
        for(int k=0;k<3;k++) l[k]=anchor[k]+(c[k]+S[j]*a[k]+T[j]*b[k]-anchor[k])*gain[k];
        for(int k=0;k<3;k++)
            q.p[k]=hwRound((w->o[k]+l[0]*w->r[k]+l[1]*w->u[k]+l[2]*w->n[k])/(o->scale*o->step));
        q.uv[0]=hwRound((S[j]?u1:u0)*(32767.f/16)); q.uv[1]=hwRound((T[j]?v1:v0)*(32767.f/16));
        out[i]=q;
    }
}
/* sides: 1 -x, 2 +x, 4 bottom, 8 top. Front is always drawn, the back never.
   uv: atlas rectangle of the front, u0 at x0 and v0 at the top. */
static void hwBox(HwOut *o,const HwPart *m,float x0,float x1,float y0,float y1,float h0,float h1,
                  const float *uv,int sides) {
    float dx=x1-x0,dy=y1-y0,dh=h1-h0;
    float du=(uv[2]-uv[0])*(dh/dx),dv=(uv[3]-uv[1])*(dh/dy);
    if(ab(du)<.001f) du=du<0?-.001f:.001f;       /* two steps of the stored UV */
    if(ab(dv)<.001f) dv=dv<0?-.001f:.001f;
    if(ab(du)>ab(uv[2]-uv[0])) du=uv[2]-uv[0];
    if(ab(dv)>ab(uv[3]-uv[1])) dv=uv[3]-uv[1];
#define V3(a,b,c) (const float[3]){a,b,c}
    hwQuad(o,m,V3(x0,y1,h1),V3(dx,0,0),V3(0,-dy,0),V3(0,0,1),uv[0],uv[1],uv[2],uv[3]);
    if(sides&1) hwQuad(o,m,V3(x0,y1,h0),V3(0,0,dh),V3(0,-dy,0),V3(-1,0,0),uv[0],uv[1],uv[0]+du,uv[3]);
    if(sides&2) hwQuad(o,m,V3(x1,y1,h1),V3(0,0,-dh),V3(0,-dy,0),V3(1,0,0),uv[2]-du,uv[1],uv[2],uv[3]);
    if(sides&4) hwQuad(o,m,V3(x0,y0,h1),V3(dx,0,0),V3(0,0,-dh),V3(0,-1,0),uv[0],uv[3]-dv,uv[2],uv[3]);
    if(sides&8) hwQuad(o,m,V3(x0,y1,h0),V3(dx,0,0),V3(0,0,dh),V3(0,1,0),uv[0],uv[1],uv[2],uv[1]+dv);
#undef V3
}
/* Slats stand out by tilt metres. At 0 they form the flat field below them. */
static void hwSlats(HwOut *o,const HwPart *m,float x0,float x1,float y0,float y1,float h,const float *uv,float tilt) {
    int n=(int)((y1-y0)/.05f+.5f);
    if(n<3) n=3;
    if(n>16) n=16;
    if(o->quads+2*n>o->limit) tilt=0;
#define V3(a,b,c) (const float[3]){a,b,c}
    if(!(tilt>0)) { hwQuad(o,m,V3(x0,y1,h),V3(x1-x0,0,0),V3(0,y0-y1,0),V3(0,0,1),uv[0],uv[1],uv[2],uv[3]); return; }
    float dy=(y1-y0)/n,dv=(uv[3]-uv[1])/n,l=1/sq(dy*dy+4*tilt*tilt);
    for(int i=0;i<n;i++) {
        float y=y1-i*dy,v=uv[1]+i*dv;
        hwQuad(o,m,V3(x0,y,h-tilt),V3(x1-x0,0,0),V3(0,-dy,2*tilt),V3(0,2*tilt*l,dy*l),uv[0],v,uv[2],v+dv);
        hwQuad(o,m,V3(x0,y-dy,h+tilt),V3(x1-x0,0,0),V3(0,0,-2*tilt),V3(0,-1,0),uv[0],v+dv*.8f,uv[2],v+dv);
    }
#undef V3
}
#define HW_QUADS 121             /* most per window without slats: 92 shutters, 29 box */
#define HW_SLATS 124             /* more for a window with slats */
#define HW_PLANTS 120            /* and for plants, in a draw of their own */
/* k: 0 nothing, 1 full size, near: the same for slats. Leaves unfold from the
   hinge, the rest grows out of the wall, so there is no jump at either end. */
static void hwEmit(HwOut *o,const HwWindow *w,float k,float near_) {
    const HwSkin *skin=hwSkin+w->skin;
    if(!(k>0)) return;
    if(w->leaf[0]>0) for(int side=0;side<2;side++) {
        float sign=side?1.f:-1.f,tall=w->head-w->foot;
        HwPart m={w,w->tone+side,w->hinge[side],0,w->hi[side],k,1,k,sign*w->sn[side],w->cs[side]};
        const float *A=skin->a,*B=skin->b;
        const int rows=skin->rows;
        float x[4],y[8],back=w->hi[side],front=w->hi[side]+HW_LEAF,field=front-.010f;
        for(int i=0;i<4;i++) x[i]=w->hinge[side]+sign*w->leaf[side]*(A[i]-A[0])/(A[3]-A[0]);
        for(int i=0;i<=rows;i++) y[i]=w->foot+tall*(B[i]-B[0])/(B[rows]-B[0]);
        for(int i=0;i<3;i++) {
            int l=side?i:i+1,r=side?i+1:i;     /* ascending x on both sides */
            for(int j=0;j<rows;j++) {
                int stile=i!=1;
                if(stile && j) continue;
                float uv[4]={HW_U(A[l]),HW_V(B[stile?rows:j+1]),HW_U(A[r]),HW_V(B[stile?0:j])};
                if(!stile && j&1) hwSlats(o,&m,x[l],x[r],y[j],y[j+1],field,uv,skin->louvre?.009f*near_:0);
                else hwBox(o,&m,x[l],x[r],y[stile?0:j],y[stile?rows:j+1],stile || !j || j==rows-1?back:field,front,uv,stile?15:12);
            }
        }
        /* The wall side of the open leaf, then two pins on the frame with straps. */
        int l=side?0:3,r=side?3:0;
        hwQuad(o,&m,(const float[3]){x[l],y[rows],back},(const float[3]){x[r]-x[l],0,0},(const float[3]){0,-tall,0},(const float[3]){0,0,-1},
               HW_U(A[l]),HW_V(B[rows]),HW_U(A[r]),HW_V(B[0]));
        HwPart pin=m;
        pin.sn=0;
        for(int i=0;i<2;i++) {
            float at=w->foot+tall*(i?.82f:.18f),end=w->hinge[side]+sign*w->leaf[side]*.42f,in_=w->hinge[side]-sign*.003f,out=w->hinge[side]+sign*.026f,pin_=tall*.07f<.05f?tall*.07f:.05f;
            hwBox(o,&m,side?in_:end,side?end:in_,at-.017f,at+.017f,front,front+.008f,skin->iron,15);
            hwBox(o,&pin,side?in_:out,side?out:in_,at-pin_,at+pin_,w->hi[side]-.01f,front+.02f,skin->iron,15);
        }
    }
    if(w->seed) {
        /* Planks from the shutter's stile, two boards high, open at the top. */
        const float *board=skin->board;
        HwPart m={w,w->tone+2,0,w->top,w->back,1,k,k,0,1};
        float a=w->w*.4f<.55f?w->w*.4f:.55f,y=w->top+.002f;
        hwBox(o,&m,-a,a,y,y+.065f,w->back,w->back+w->depth-.006f,board,w->hung?7:3);
        hwBox(o,&m,-a-.008f,a+.008f,y+.069f,y+.14f,w->back,w->back+w->depth,board,3);
        /* Earth rises steeply to the wall behind the plants: no level top that reads as a hold. */
        HwTone dark=*m.tone;
        dark.light*=.35f; m.tone=&dark;
        float rise=1.15f*(w->depth-.01f),l=1/sq(rise*rise+(w->depth-.01f)*(w->depth-.01f));
        hwQuad(o,&m,(const float[3]){-a,y+.03f,w->back+w->depth-.01f},(const float[3]){2*a,0,0},(const float[3]){0,rise,.01f-w->depth},
               (const float[3]){0,(w->depth-.01f)*l,rise*l},board[0],board[1],board[2],board[3]);
        m.tone=w->tone+2;
        /* Two narrow brackets: a plate on the wall and an arm. */
        if(w->hung) for(int i=0;i<2;i++) {
            float x=(i?.6f:-.6f)*a;
            hwBox(o,&m,x-.018f,x+.018f,y-.12f,y-.001f,w->back,w->back+.02f,skin->iron,15);
            hwBox(o,&m,x-.014f,x+.014f,y-.03f,y-.001f,w->back+.02f,w->back+w->depth*.8f,skin->iron,7);
        }
    }
}
static float hwRand(unsigned *s) { *s=hwMix(*s+0x9e3779b9u); return (*s>>8)*(1.f/16777216); }
/* Leaves and blossoms of plain cloth, coloured by vertices. Two-sided. */
static void hwPlant(HwOut *o,const HwWindow *w,float k) {
    if(!(k>0) || !w->seed) return;
    static const unsigned bloom[6]={0xffd83018u,0xffd83018u,0xffe06a80u,0xfff0d8b0u,0xff8a5ac0u,0xffe8b020u};
    unsigned s=w->seed;
    HwTone tone=w->tone[2];
    float a=w->w*.4f<.55f?w->w*.4f:.55f,top=w->top+.13f;
    unsigned petal=bloom[(s>>11&255)%6];
    const int kind=hwMix(s^0x5bd1e995u)&7,herb=!kind,lush=kind>5;      /* one in eight trailing herbs without blossom, two with large leaves */
    HwPart m={w,&tone,0,w->top,w->back,1,k,k,0,1};
    for(int i=0;i<60;i++) {
        /* 40 leaves, every third hanging over the front, then 10 blossoms of two
           crossed petals. */
        static float x,y,h;
        int flower=!herb && i>=40,second=flower && i&1,hang=!flower && i%(herb?2:3)==0;
        if(!second) {
            x=(a-.05f)*(2*hwRand(&s)-1); h=w->back+.02f+(w->depth-.03f)*hwRand(&s);
            y=top+(flower?.07f+.1f*hwRand(&s):.09f*hwRand(&s)-.03f);
        }
        if(hang) { h=w->back+w->depth-.004f; y=w->top+.15f; }
        float c=1-2*hwRand(&s),out=hwRand(&s),len=flower?.06f:(.10f+.05f*hwRand(&s))*(lush?1.3f:1),wide=flower?.032f:.045f+.02f*hwRand(&s);
        /* Leaves rise and bend towards the street, petals face it. */
        float t[3]={c,flower?(second?-c:1-ab(c)):1.1f-ab(c)*.7f-.9f*out*out,flower?.1f:.9f*out},b[3],n[3];
        if(hang) { t[0]=.8f*c; t[1]=-.9f; t[2]=.2f; }
        float face[3]={-.3f*c,flower||hang?.35f:-.5f,1};
        hwNorm(t); hwCross(face,t,b);
        if(!hwNorm(b)) continue;
        hwCross(t,b,n);
        if(n[2]<0) for(int j=0;j<3;j++) n[j]=-n[j];
        unsigned col=petal;
        if(!flower) {
            float q=.5f+.5f*hwRand(&s);
            col=0xff000000u|(unsigned)((herb?0x90:0x86)*q)<<16|(unsigned)((herb?0x9c:0xa8)*q)<<8|(unsigned)((herb?0x78:0x48)*q);
        }
        memcpy(tone.color,&col,4);
        /* A rhombus from its lower point: long diagonal t, short one b. */
        float p[3],u[3],v[3],back[3]={-n[0],-n[1],-n[2]},low=0,high=0;
        for(int j=0;j<3;j++) {
            u[j]=(t[j]*len+b[j]*wide)*.5f; v[j]=(t[j]*len-b[j]*wide)*.5f;
            p[j]=(j==0?x:j==1?y:h)-(flower?t[j]*len*.5f:0);
        }
        for(int j=0;j<3;j++) {
            float z=j==0?u[2]:j==1?v[2]:u[2]+v[2];
            if(z<low) low=z;
            if(z>high) high=z;
        }
        /* Neither into the glass nor over the edge of the sill. */
        if(high-low>w->reach-.004f) continue;
        if(p[2]+high>w->back+w->reach) p[2]=w->back+w->reach-high;
        if(p[2]+low<w->back+.004f) p[2]=w->back+.004f-low;
        float r=.05f+.2f*hwRand(&s);
        hwQuad(o,&m,p,u,v,n,r,r,r+.06f,r+.06f);
        hwQuad(o,&m,p,u,v,back,r,r,r+.06f,r+.06f);
    }
}
#endif
