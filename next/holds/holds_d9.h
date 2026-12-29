/* Worn edges of the game's real holds. gfx_r01/holds.bin lists strips for
   exact submeshes, made by make.py from the game's own climbing records. A
   draw whose positions and triangles are not in that list is left alone.
   One extra blended draw per submesh with the game's own vertex program. */
#ifndef HOLDS_D9_H
#define HOLDS_D9_H
#include "holds_code.h"
#define HO_SLOTS 1024           /* power of two. 256 overflowed in a crowded street and houses lost their edges */
#define HO_WINDOW 32            /* places a submesh may take from its own one on */
#define HO_KEEP 300             /* frames an unseen submesh keeps its place */
#define HO_RISE 20              /* frames in which new edges appear */
#define HO_FAR 45.f             /* metres: gone here, fading over the last HO_RAMP */
#define HO_RAMP 13.f
#define HO_BOOST .4f            /* more strength from 12 to 22 m, where the band is only two pixels high */
#define HO_READS 2              /* buffer reads per frame */
#define HO_CHECK 60             /* frames between content checks */
#define HO_LIFT .008f           /* the strip is drawn this share of the distance closer */
#define HO_QUADS 4096
typedef struct { DWORD hash,faces,vertices,first,quads,edges; float lo[3],hi[3]; } HoEntry;
typedef struct { short p[4],uv[2]; } HoPoint;
typedef struct { short p[4]; SwU8 normal[4],tangent[4]; short uv[2]; SwU8 light[4],color[4]; } HoVertex;
typedef char HoCheck[sizeof(HoEntry)==48 && sizeof(HoPoint)==12 && sizeof(HoVertex)==28 ? 1 : -1];
typedef struct {
    void *vb,*ib;
    UINT ofs,stride,start,nv,faces;
    INT64 first;
    int state,seen,checked,pos,told,born;         /* state: 0 free, 1 waiting, 2 known, 3 not a listed mesh */
    const HoEntry *e;
    IDirect3DVertexBuffer9 *mesh;
} HoSlot;
static struct {
    Dev *dev;
    int on,error,frame,reads,owed,named,drawn;
    DWORD stamp,round;
    BYTE *file;
    const HoEntry *entry; const HoPoint *point;
    DWORD entries,points;
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DIndexBuffer9 *ib;
    IDirect3DPixelShader9 *ps;
    HoSlot slot[HO_SLOTS];
    struct { unsigned houses,edges,foreign,state,drawn,calls,shader,source,unread,full,changed,distant; } n;     /* since the last line of the log */
} ho;

/* Shapes, triangles and vertices of a submesh, that are in the list. Two thirds of a frame's draws share a triangle
   count with some house, so both numbers are asked before the first D3D call. */
static BYTE hoShape[8192],hoMark[65536];      /* mark: 1 came, 2 drawn or far, since the last line of the log */
static DWORD hoIndex(DWORD faces,DWORD vertices) { return (faces*2654435761u^vertices*2246822519u)>>16; }
static void hoFree(HoSlot *s) { if(s->mesh) IDirect3DVertexBuffer9_Release(s->mesh); memset(s,0,sizeof *s); }
static void hoRelease(void) {
    for(int i=0;i<HO_SLOTS;i++) hoFree(ho.slot+i);
    if(ho.decl) IDirect3DVertexDeclaration9_Release(ho.decl);
    if(ho.ib) IDirect3DIndexBuffer9_Release(ho.ib);
    if(ho.ps) IDirect3DPixelShader9_Release(ho.ps);
    if(ho.file) HeapFree(GetProcessHeap(),0,ho.file);
    memset(&ho,0,sizeof ho);
}
/* Every offset is checked here once, so the drawing code can trust the list. */
static int hoParse(const BYTE *b,DWORD size) {
    DWORD h[4];
    if(size<16) return 0;
    memcpy(h,b,16);
    if(h[0]!=0x48424341u || h[1]!=3 || !h[2] || h[2]>65536 || h[3]>(1u<<22) || size!=16+h[2]*sizeof(HoEntry)+h[3]*sizeof(HoPoint)) return 0;
    const HoEntry *e=(const HoEntry*)(b+16);
    for(DWORD i=0;i<h[2];i++) {
        if(!e[i].quads || e[i].quads>HO_QUADS || e[i].first>h[3] || e[i].quads*4>h[3]-e[i].first || !e[i].faces || e[i].faces>65535 || !e[i].vertices || e[i].vertices>65536) return 0;
        if(i && (e[i].hash<e[i-1].hash || (e[i].hash==e[i-1].hash && e[i].faces<=e[i-1].faces))) return 0;
        for(int k=0;k<3;k++) if(!(e[i].lo[k]<=e[i].hi[k] && ab(e[i].lo[k])<1e4f && ab(e[i].hi[k])<1e4f)) return 0;
    }
    memset(hoShape,0,sizeof hoShape); memset(hoMark,0,sizeof hoMark);
    for(DWORD i=0;i<h[2];i++) { DWORD k=hoIndex(e[i].faces,e[i].vertices); hoShape[k/8]|=(BYTE)(1<<k%8); }
    ho.entry=e; ho.entries=h[2]; ho.points=h[3]; ho.point=(const HoPoint*)(e+h[2]);
    return 1;
}
static const HoEntry *hoLookup(DWORD hash,DWORD faces) {
    DWORD a=0,b=ho.entries;
    while(a<b) { DWORD m=(a+b)/2; const HoEntry *e=ho.entry+m; if(e->hash<hash || (e->hash==hash && e->faces<faces)) a=m+1; else b=m; }
    return a<ho.entries && ho.entry[a].hash==hash && ho.entry[a].faces==faces ? ho.entry+a : 0;
}
static int hoLoad(void) {
    char p[MAX_PATH+32]; int i=0; const char *q="gfx_r01\\holds.bin";
    while(dir[i] && i<MAX_PATH) { p[i]=dir[i]; i++; }
    while((p[i++]=*q++)) {}
    HANDLE f=CreateFileA(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    if(f==INVALID_HANDLE_VALUE) return 0;
    DWORD z=GetFileSize(f,0),g=0;
    if(z>16 && z<(1u<<24)) ho.file=HeapAlloc(GetProcessHeap(),0,z);
    if(ho.file && !ReadFile(f,ho.file,z,&g,0)) g=0;
    CloseHandle(f);
    return ho.file && g==z && hoParse(ho.file,z) ? 1 : -1;
}
static void hoInit(Dev *d) {
    static const D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_SHORT4,0,D3DDECLUSAGE_POSITION,0},
        {0,8,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,12,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
        {0,16,D3DDECLTYPE_SHORT2N,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_TEXCOORD,4},
        {0,24,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    char v[8]={0};
    int file=0;
    hoRelease(); ho.dev=d; ho.stamp=GetTickCount(); ho.round=1;
    DWORD len=GetEnvironmentVariableA("ACB_HOLDS",v,8);
    ho.on=!len || (len==1 && v[0]=='1');
    if(ho.on) ho.on=(file=hoLoad())>0;
    SwU16 *p=0;
    if(ho.on && (IDirect3DDevice9_CreateVertexDeclaration(d,el,&ho.decl) || IDirect3DDevice9_CreatePixelShader(d,HoCode,&ho.ps) ||
        IDirect3DDevice9_CreateIndexBuffer(d,HO_QUADS*12,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_MANAGED,&ho.ib,0) ||
        IDirect3DIndexBuffer9_Lock(ho.ib,0,0,(void**)&p,0) || !p)) ho.on=0;
    if(p) {
        static const SwU8 Q[6]={0,1,2,0,2,3};
        for(int i=0;i<HO_QUADS;i++) for(int j=0;j<6;j++) *p++=(SwU16)(4*i+Q[j]);
        if(IDirect3DIndexBuffer9_Unlock(ho.ib)) ho.on=0;
    }
    /* file: 1 read, 0 absent or not asked for, -1 damaged */
    Log("HOLDS init on=%d env=%d file=%d meshes=%d",ho.on,(int)len,file,(int)ho.entries);
}
/* The position words of every index in draw order, as in make.py. */
static int hoHash(const SwOld *o,const HoSlot *c,UINT mi,DWORD *hash) {
    D3DVERTEXBUFFER_DESC vd; D3DINDEXBUFFER_DESC id;
    BYTE *p=0; SwU16 *x=0; int ok=0;
    if(IDirect3DVertexBuffer9_GetDesc(o->vb[0],&vd) || IDirect3DIndexBuffer9_GetDesc(o->ib,&id) || vd.Pool!=D3DPOOL_MANAGED ||
       (vd.Usage&D3DUSAGE_DYNAMIC) || id.Pool!=D3DPOOL_MANAGED || (id.Usage&D3DUSAGE_DYNAMIC) || id.Format!=D3DFMT_INDEX16) return 0;
    if(c->first<0 || !c->nv || c->nv>65536 || c->stride>64 || (UINT)c->pos+8>c->stride || c->start>id.Size/2 || c->faces>(id.Size/2-c->start)/3 ||
       c->ofs+(c->first+c->nv)*c->stride>vd.Size) return 0;
    if(IDirect3DIndexBuffer9_Lock(o->ib,c->start*2,c->faces*6,(void**)&x,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) return 0;
    if(x && !IDirect3DVertexBuffer9_Lock(o->vb[0],(UINT)(c->ofs+c->first*c->stride),c->nv*c->stride,(void**)&p,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) {
        DWORD h=0,w[2];
        ok=p!=0;
        for(UINT i=0;ok && i<c->faces*3;i++) {
            DWORD k=x[i]-mi;
            if(k>=c->nv) { ok=0; break; }
            memcpy(w,p+k*c->stride+c->pos,8);
            h=h*0x01000193u+w[0]; h=h*0x01000193u+w[1];
        }
        *hash=h;
        IDirect3DVertexBuffer9_Unlock(o->vb[0]);
    }
    IDirect3DIndexBuffer9_Unlock(o->ib);
    return ok;
}
static int hoPosition(IDirect3DVertexDeclaration9 *decl) {
    D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1]; UINT n=MAXD3DDECLLENGTH+1;
    if(IDirect3DVertexDeclaration9_GetDeclaration(decl,el,&n) || n>MAXD3DDECLLENGTH+1) return -1;
    for(UINT i=0;i<n && el[i].Stream!=0xff;i++)
        if(!el[i].Stream && !el[i].Method && el[i].Usage==D3DDECLUSAGE_POSITION && !el[i].UsageIndex) return el[i].Type==D3DDECLTYPE_SHORT4?el[i].Offset:-1;
    return -1;
}
static HoSlot *hoFind(const HoSlot *k) {
    HoSlot *c=0;
    DWORD h=2166136261u,w[]={(DWORD)(size_t)k->vb,(DWORD)(size_t)k->ib,k->ofs,k->start,k->nv,k->faces,(DWORD)k->first};
    for(int i=0;i<7;i++) h=(h^w[i])*16777619u;
    h^=h>>15;
    /* Freed places leave gaps, so the whole window is searched for the submesh. */
    for(int i=0;i<HO_WINDOW;i++) {
        HoSlot *s=ho.slot+((h+i)&(HO_SLOTS-1));
        if(!s->state) { if(!c || c->state) c=s; continue; }
        if(s->vb==k->vb && s->ib==k->ib && s->ofs==k->ofs && s->stride==k->stride && s->start==k->start && s->nv==k->nv && s->faces==k->faces && s->first==k->first) return s;
        if(ho.frame-s->seen>HO_KEEP && (!c || (c->state && s->seen<c->seen))) c=s;
    }
    if(!c) { ho.n.full++; return 0; }
    hoFree(c); *c=*k; c->state=1; return c;
}
static int hoMesh(Dev *d,HoSlot *c) {
    HoVertex *v=0; const HoPoint *p=ho.point+c->e->first;
    if(IDirect3DDevice9_CreateVertexBuffer(d,c->e->quads*4*sizeof(HoVertex),D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&c->mesh,0) ||
       IDirect3DVertexBuffer9_Lock(c->mesh,0,0,(void**)&v,0)) return 0;
    if(v) for(DWORD i=0;i<c->e->quads*4;i++) {
        memcpy(v[i].p,p[i].p,8); memcpy(v[i].uv,p[i].uv,4);
        memset(v[i].normal,127,4); v[i].normal[2]=254; memset(v[i].tangent,127,4); v[i].tangent[0]=254;
        memset(v[i].light,255,4); memset(v[i].color,255,4);
    }
    return !IDirect3DVertexBuffer9_Unlock(c->mesh) && v;
}
static void hoSubmit(Dev *d,HoSlot *c,const SwOld *o,float weight) {
    static const D3DRENDERSTATETYPE K[]={D3DRS_ALPHABLENDENABLE,D3DRS_BLENDOP,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_SEPARATEALPHABLENDENABLE,
        D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_COLORWRITEENABLE,D3DRS_COLORWRITEENABLE1,D3DRS_CULLMODE,D3DRS_STENCILENABLE};
    static const DWORD N[]={TRUE,D3DBLENDOP_ADD,D3DBLEND_DESTCOLOR,D3DBLEND_SRCCOLOR,FALSE,FALSE,D3DCMP_LESSEQUAL,7,0,D3DCULL_NONE,FALSE};
    enum { STATES=sizeof K/sizeof *K };
    DWORD old[STATES]; float P[8],c0[4],near_[4],w[4]={weight,0,0,0};
    IDirect3DPixelShader9 *ps=0;
    HRESULT r=IDirect3DDevice9_GetVertexShaderConstantF(d,2,P,2),q=0;
    r|=IDirect3DDevice9_GetPixelShaderConstantF(d,0,c0,1);
    for(int i=0;i<STATES;i++) r|=IDirect3DDevice9_GetRenderState(d,K[i],old+i);
    if(!r && old[0] && old[2]==D3DBLEND_BLENDFACTOR) {      /* the house is only partly there, and its edges with it */
        DWORD f=0;
        r|=IDirect3DDevice9_GetRenderState(d,D3DRS_BLENDFACTOR,&f);
        w[0]*=(float)(f>>8&255)*(1.f/255);
    }
    if(r || IDirect3DDevice9_GetPixelShader(d,&ps) || !ps) { ho.n.state++; return; }
    /* z = A*w + B. A larger B moves the depth as if the surface stood closer by a fixed share of its distance. */
    float zz=0,ww=0,zw=0;
    for(int i=0;i<3;i++) { zz+=P[i]*P[i]; ww+=P[4+i]*P[4+i]; zw+=P[i]*P[4+i]; }
    memcpy(near_,P,16);
    if(ww>1e-12f && zw*zw>.999f*zz*ww) {
        near_[3]+=HO_LIFT*(P[3]-zw/ww*P[7]);
        for(int i=0;i<STATES;i++) r|=IDirect3DDevice9_SetRenderState(d,K[i],N[i]);
        r|=IDirect3DDevice9_SetVertexShaderConstantF(d,2,near_,1);
        r|=IDirect3DDevice9_SetPixelShaderConstantF(d,0,w,1);
        r|=baseSP(d,ho.ps);
        r|=IDirect3DDevice9_SetVertexDeclaration(d,ho.decl);
        r|=IDirect3DDevice9_SetStreamSource(d,0,c->mesh,0,sizeof(HoVertex));
        r|=IDirect3DDevice9_SetIndices(d,ho.ib);
        if(!r) r=base(d,D3DPT_TRIANGLELIST,0,0,c->e->quads*4,0,c->e->quads*2);
        q|=IDirect3DDevice9_SetIndices(d,o->ib);
        q|=IDirect3DDevice9_SetStreamSource(d,0,o->vb[0],o->ofs[0],o->stride[0]);
        q|=IDirect3DDevice9_SetVertexDeclaration(d,o->decl);
        q|=baseSP(d,ps);
        q|=IDirect3DDevice9_SetPixelShaderConstantF(d,0,c0,1);
        q|=IDirect3DDevice9_SetVertexShaderConstantF(d,2,P,1);
        for(int i=0;i<STATES;i++) q|=IDirect3DDevice9_SetRenderState(d,K[i],old[i]);
        if(r || q) { ho.error=1; Log("HOLDS error draw=%x restore=%x",r,q); }
        else {
            if(!ho.drawn++) Log("HOLDS draw frame=%d quads=%d",ho.frame,(int)c->e->quads);
            ho.n.drawn++;
            if(c->told!=(int)ho.round) { c->told=(int)ho.round; ho.n.houses++; ho.n.edges+=c->e->edges; }
        }
    } else ho.n.state++;              /* not a plain perspective */
    IDirect3DPixelShader9_Release(ps);
}
/* Every 10 s, counted since the previous line. houses and edges: different submeshes drawn and their holds.
   foreign: draws of a listed shape with other content. state: draws in another pass, such as shadows. lost: listed
   shapes that came but were neither drawn nor far, also those which only cast a shadow. */
static void hoReport(void) {
    DWORD now=GetTickCount();
    if(now-ho.stamp<10000u) return;
    int lost=0;
    for(DWORD i=0;i<ho.entries;i++) {
        const HoEntry *e=ho.entry+i; BYTE *m=hoMark+hoIndex(e->faces,e->vertices);
        if(*m==1) { lost++; if(ho.named<16) { ho.named++; Log("HOLDS lost faces=%d vertices=%d hash=%x",(int)e->faces,(int)e->vertices,e->hash); } }
        *m=0;
    }
    Log("HOLDS count houses=%d edges=%d foreign=%d state=%d drawn=%d lost=%d frame=%d calls=%d vs=%d source=%d unread=%d full=%d changed=%d far=%d",
        ho.n.houses,ho.n.edges,ho.n.foreign,ho.n.state,ho.n.drawn,lost,ho.frame,ho.n.calls,ho.n.shader,ho.n.source,ho.n.unread,ho.n.full,ho.n.changed,ho.n.distant);
    memset(&ho.n,0,sizeof ho.n); ho.stamp=now; ho.round++;
}
/* Call after a successful game draw, with its state still bound. */
static void hoDraw(Dev *d,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(!ho.on || ho.error || ho.dev!=d) return;
    DWORD shape=hoIndex(n,nv);
    if(!(hoShape[shape/8]>>shape%8&1)) return;
    hoMark[shape]|=1;
    if(ho.frame!=frameNo) { ho.frame=frameNo; ho.reads=0; }
    SwOld o={0}; UINT freq=0; HwQuiet quiet;
    hwQuiet(&quiet);
    ho.n.calls++;
    if(!hwPass(d,&o)) { ho.n.state++; goto end; }      /* window_d9.h: a house that fades in has a depth bias */
    if(!swVS(d,&o)) { ho.n.shader++; goto end; }
    if(IDirect3DDevice9_GetVertexDeclaration(d,&o.decl) || !o.decl || IDirect3DDevice9_GetIndices(d,&o.ib) || !o.ib ||
       IDirect3DDevice9_GetStreamSource(d,0,&o.vb[0],&o.ofs[0],&o.stride[0]) || !o.vb[0] ||
       IDirect3DDevice9_GetStreamSourceFreq(d,0,&freq) || freq!=1) { ho.n.source++; goto end; }
    HoSlot k={0};
    k.vb=o.vb[0]; k.ib=o.ib; k.ofs=o.ofs[0]; k.stride=o.stride[0]; k.start=s; k.nv=nv; k.faces=n; k.first=(INT64)b+mi;
    HoSlot *c=hoFind(&k);
    if(!c) goto end;
    c->seen=ho.frame;
    /* A mesh that cannot be read waits like the others, or it would take every read from new houses. */
    /* Right after a frame in which a new mesh found no read left, the known ones leave one read free. */
    int due=c->state<3 && (!c->checked || ho.frame-c->checked>=HO_CHECK),room=c->state==1 || ho.owed<ho.frame-1 ? HO_READS : 1;
    if(due && ho.reads<room) {
        DWORD hash=0;
        ho.reads++; c->checked=ho.frame; c->pos=hoPosition(o.decl);
        int read=c->pos>=0 && hoHash(&o,c,mi,&hash);
        const HoEntry *e=read?hoLookup(hash,n):0;
        if(!read) ho.n.unread++;
        else if(!e && c->state==1 && ho.named<16) { ho.named++; Log("HOLDS foreign faces=%d vertices=%d hash=%x",(int)n,(int)nv,hash); }
        if(c->state==2 && read && e!=c->e) { ho.n.changed++; hoFree(c); goto end; }
        if(c->state==1) {
            c->e=e; c->state=e?2:3; c->born=ho.frame;
            if(e && !hoMesh(d,c)) { ho.error=1; Log("HOLDS error mesh"); goto end; }
        }
    } else if(due && c->state==1 && !c->checked) ho.owed=ho.frame;
    /* The game may put another mesh into a refused buffer. */
    if(c->state==3 && ho.frame-c->checked>=600) hoFree(c);
    if(c->state==3) ho.n.foreign++;
    if(c->state!=2) goto end;
    float far2=0;
    for(int j=0;j<3;j++) { float x=o.eye[j]*o.scale,l=c->e->lo[j]*o.scale-x,h=x-c->e->hi[j]*o.scale,e=l>0?l:h>0?h:0; far2+=e*e; }
    float dist=sq(far2),weight=swEase((HO_FAR-dist)/HO_RAMP)*(1+HO_BOOST*swEase((dist-12)*.1f))*swEase((ho.frame-c->born+1)*(1.f/HO_RISE));
    hoMark[shape]|=2;
    if(weight<=0) ho.n.distant++; else hoSubmit(d,c,&o,weight);
end:
    hwLoud(&quiet);
    hoReport();
    swDrop(&o);
}
#endif
