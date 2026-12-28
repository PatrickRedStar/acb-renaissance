/* Fallen plaster on the device: which layer is plaster, the variant program,
   three textures and per-draw numbers. Everything here falls back to the
   ordinary wall program. ACB_PLASTER=0 switches the layer off, ACB_STREAKS=0
   only the dirt below ledges, and with it everything done to stone walls. */
#ifndef PLASTER_D9_H
#define PLASTER_D9_H
#include "plaster.h"
#include "plaster_holds.h"
enum { PL_MESHES=128, PL_PARTS=64, PL_IDLE=600 };      /* PL_IDLE frames out of sight and a map is given back */
typedef struct { IDirect3DVertexBuffer9 *vb; INT b; UINT start,n; float at[3]; } PlPart;      /* vb: identity only, never dereferenced */
typedef struct {
    PlPart part,part_[PL_PARTS];
    float w[12],axis[2][4];
    PlFrame frame;
    IDirect3DTexture9 *map;
    int born,seen,change,built,held,parts,blind,unread,told,first,stone,cards;
} PlMesh;
typedef struct { IDirect3DPixelShader9 *ps,*sh; int sl[4]; } PlSlot;
static struct {
    int mode,bad,mapFrame,sl[4],drawn,missing,ns;
    PlSlot slot[16];
    unsigned said;
    IDirect3DTexture9 *tex[3];      /* brick colour, brick normal, mask */
    PlMesh near_[PL_MESHES];
    PlBits bits[PL_MESHES],wall[PL_MESHES];
    int nm,houses,walls,readFrame,reads;
    struct { DWORD tag; int first,seen; } still[1024];
    float c[24];
    IDirect3DTexture9 *hold;
} pl;
/* Codes, each logged once: 1 brick map missing, 2 mask texture, 3 program not supported,
   4 world matrix, 5 restore, 6 bind, 7 samplers, 8 state. 5 to 8 turn the layer off.
   9 unreadable plaster mesh, 11 hold map: that house stays whole. 10 more parts than fit,
   12 a part of a house in an unknown format (a = vertices, faces, b = type of position): left out. */
static void plSay(int id,int a,int b) {
    if(pl.said>>id&1) return;
    pl.said|=1u<<id;
    Log("PLASTER code=%d frame=%d a=%x b=%x",id,frameNo,a,b);
}
static void plRelease(void) { for(int i=0;i<3;i++) DROP(pl.tex[i]); for(int i=0;i<pl.nm;i++) DROP(pl.near_[i].map); memset(&pl,0,sizeof pl); }
static void plInit(void) {
    char v[8]={0};
    plRelease();
    DWORD n=GetEnvironmentVariableA("ACB_PLASTER",v,8);
    pl.mode=!n || (n==1 && v[0]=='1');
    v[0]=0; n=GetEnvironmentVariableA("ACB_STREAKS",v,8);
    plStreaks=!n || (n==1 && v[0]=='1');
    Log("PLASTER mode=%d streaks=%d",pl.mode,plStreaks);
}
static int plKey(DWORD k) { return k==0x570fea68u || k==0xf3b755f5u || k==0xe8cd95dau; }
/* Stone walls without plaster: BaseStone, OldStone, Marble, BrokenMarble, EmbossStone. */
static int plStone(DWORD k) { return k==0x8cf6cf8cu || k==0x0ee03349u || k==0x2b8ea71fu || k==0x4ca101b6u || k==0x97e85d8bu; }
/* 1 = first layer, 2 = second, PL_STONE = a stone wall which only gets streaks. Colour maps sit in s2/s3, or in s1 for one layer. */
static int plLayer(const DWORD *key,int lay) {
    if(lay==1) return plKey(key[1]) ? 1 : plStreaks && plStone(key[1]) ? PL_STONE : 0;
    if(lay!=4) return 0;
    return plKey(key[3]) ? 2 : plKey(key[2]) ? 1 : plStreaks && plStone(key[2]) ? PL_STONE : 0;
}
/* One texture per frame. A missing file is asked for once. */
static int plTextures(Dev *d) {
    static const char *const name[2][2]={
        {"gfx_r01\\0b0e13b5.tex","gfx_hd\\0b0e13b5.tex"},{"gfx_r01\\f24cd70c.tex","gfx_hd\\f24cd70c.tex"}};
    static int fr;
    if(pl.tex[0] && pl.tex[1] && pl.tex[2]) return 1;
    if(pl.missing || fr==frameNo) return 0;
    fr=frameNo;
    for(int i=0;i<2;i++) if(!pl.tex[i]) {
        for(int j=0;j<2 && !pl.tex[i];j++) {
            char p[MAX_PATH+32]; int n=0;
            while(dir[n]) { p[n]=dir[n]; n++; }
            for(const char *q=name[i][j];(p[n++]=*q);q++) {}
            if(GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES) pl.tex[i]=load(d,name[i][j]);
        }
        if(!pl.tex[i]) { pl.missing=1; plSay(1,i,0); }
        return 0;
    }
    DWORD *a=HeapAlloc(GetProcessHeap(),0,PL_TEXELS*4),*q=a;
    IDirect3DTexture9 *t=0;
    HRESULT h=a ? IDirect3DDevice9_CreateTexture(d,PL_NOISE,PL_NOISE,9,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t,0) : E_FAIL;
    if(!h) plTexture(a);
    for(int l=0,n=PL_NOISE;!h && l<9;l++,n/=2) {
        D3DLOCKED_RECT r;
        if((h=IDirect3DTexture9_LockRect(t,l,&r,0,0))) break;
        for(int y=0;y<n;y++,q+=n) memcpy((BYTE*)r.pBits+y*r.Pitch,q,n*4);
        h=IDirect3DTexture9_UnlockRect(t,l);
    }
    if(a) HeapFree(GetProcessHeap(),0,a);
    if(h) { DROP(t); pl.missing=1; plSay(2,h,0); } else pl.tex[2]=t;
    return 0;
}
static int plSame(const float *a,const float *b,int n) { for(int i=0;i<n;i++) if(a[i]!=b[i]) return 0; return 1; }
/* House metres: the two level axes of the house, then world height. */
static void plFrameOf(const PlMesh *m,const float *w,float *T) {
    for(int k=0;k<4;k++) {
        for(int a=0;a<2;a++) { float t=0; for(int i=0;i<3;i++) t+=m->axis[a][i]*w[4*i+k]; T[4*a+k]=t-(k==3?m->axis[a][3]:0); }
        T[8+k]=w[8+k];
    }
}
/* Reads the bound triangles. own: the plastered mesh, which also sets the frame
   of the house. Otherwise a neighbour which may be a hold. 0 = unreadable. */
static int plRead(Dev *d,PlMesh *m,const float *w,INT b,UINT mi,UINT nv,UINT s,UINT n,int own) {
    IDirect3DVertexBuffer9 *vb=0; IDirect3DIndexBuffer9 *ib=0; IDirect3DVertexDeclaration9 *dc=0;
    D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1]; D3DVERTEXBUFFER_DESC vd; D3DINDEXBUFFER_DESC id;
    UINT ne=MAXD3DDECLLENGTH+1,ofs=0,st=0; int pos=-1,type=-1,ok=0; BYTE *v=0; WORD *x=0; float T[12];
    if(nv<3 || nv>20000 || !n || n>8000 || b<-(INT)mi) return 0;
    if(IDirect3DDevice9_GetVertexDeclaration(d,&dc) || !dc) return 0;
    if(!IDirect3DVertexDeclaration9_GetDeclaration(dc,el,&ne) && ne<=MAXD3DDECLLENGTH+1)
        for(UINT i=0;i<ne && el[i].Stream!=0xff;i++)
            if(!el[i].Stream && el[i].Usage==D3DDECLUSAGE_POSITION && !el[i].UsageIndex) { pos=el[i].Offset; type=el[i].Type; }
    IDirect3DVertexDeclaration9_Release(dc);
    int size=type==D3DDECLTYPE_SHORT4?8:type==D3DDECLTYPE_FLOAT3?12:type==D3DDECLTYPE_FLOAT4?16:0;
    if(pos<0 || !size) { if(!own) plSay(12,(int)(nv<<16|n),type); return 0; }
    if(IDirect3DDevice9_GetStreamSource(d,0,&vb,&ofs,&st) || !vb) return 0;
    UINT at=ofs+(UINT)(b+(INT)mi)*st;
    if(IDirect3DDevice9_GetIndices(d,&ib) || !ib || (UINT)(pos+size)>st || st>64 || IDirect3DVertexBuffer9_GetDesc(vb,&vd) || vd.Pool!=D3DPOOL_MANAGED || !vbFits(vb,at,nv*st) ||
       IDirect3DIndexBuffer9_GetDesc(ib,&id) || id.Format!=D3DFMT_INDEX16 || id.Pool!=D3DPOOL_MANAGED || s>id.Size/2 || n*3>id.Size/2-s) goto end;
    plFrameOf(m,w,T);
    if(IDirect3DVertexBuffer9_Lock(vb,at,nv*st,(void**)&v,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) goto end;
    if(IDirect3DIndexBuffer9_Lock(ib,s*2,n*6,(void**)&x,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) { IDirect3DVertexBuffer9_Unlock(vb); goto end; }
    #define PL_POINT(i,o) { float q[3],g=1; if(size==8) { short e[4]; memcpy(e,v+(i)*st+pos,8); g=ab((float)e[3])*3.81481368e-6f; q[0]=e[0]; q[1]=e[1]; q[2]=e[2]; } else memcpy(q,v+(i)*st+pos,12); for(int r=0;r<3;r++) (o)[r]=(T[4*r]*q[0]+T[4*r+1]*q[1]+T[4*r+2]*q[2])*g+T[4*r+3]; }
    if(v && x) {
        ok=1;
        if(own) for(UINT i=0;i<nv;i++) {
            float o[3]; PL_POINT(i,o)
            for(int r=0;r<3;r++) { if(!i || o[r]<m->frame.lo[r]) m->frame.lo[r]=o[r]; if(!i || o[r]>m->frame.hi[r]) m->frame.hi[r]=o[r]; }
        }
        for(int r=0;r<3;r++) if(!(m->frame.hi[r]-m->frame.lo[r]>.1f)) m->frame.hi[r]=m->frame.lo[r]+.1f;
        for(UINT i=0;i<n && ok;i++) {
            float o[3][3];
            for(int k=0;k<3;k++) { UINT j=x[3*i+k]; if(j<mi || j>=mi+nv) { ok=0; break; } PL_POINT(j-mi,o[k]) }
            if(ok) plHold(pl.bits[m-pl.near_],own?pl.wall[m-pl.near_]:0,&m->frame,(const float(*)[3])o);
        }
    }
    #undef PL_POINT
    IDirect3DIndexBuffer9_Unlock(ib); IDirect3DVertexBuffer9_Unlock(vb);
end:
    if(ib) IDirect3DIndexBuffer9_Release(ib);
    IDirect3DVertexBuffer9_Release(vb);
    return ok;
}
static int plBudget(void) {
    if(pl.readFrame!=frameNo) { pl.readFrame=frameNo; pl.reads=0; }
    return pl.reads++<2;
}
static int plCards(PlMesh *m);
static PlMesh *plMesh(Dev *d,INT b,UINT mi,UINT nv,UINT s,UINT n,const float *w,int stone) {
    IDirect3DVertexBuffer9 *vb=0; UINT ofs=0,st=0; PlMesh *old=pl.near_,*r=0;
    if(pl.nm) { PlMesh *q=pl.near_+frameNo%pl.nm; if(q->map && frameNo-q->seen>PL_IDLE) { DROP(q->map); q->map=0; q->built=0; } }
    if(IDirect3DDevice9_GetStreamSource(d,0,&vb,&ofs,&st) || !vb) return 0;
    IDirect3DVertexBuffer9_Release(vb);
    for(int i=0;i<pl.nm && !r;i++) {
        PlMesh *q=pl.near_+i;
        if(q->part.vb==vb && q->part.b==b && q->part.start==s && q->part.n==n && plSame(q->w,w,12)) r=q;
        else if(q->seen<old->seen) old=q;
    }
    if(!r && (pl.nm<PL_MESHES || frameNo-old->seen>60) && plBudget()) {
        float len=w[0]*w[0]+w[4]*w[4]+w[8]*w[8];
        if(!(len>.0625f && len<16)) { plSay(4,(int)(w[0]*1000),(int)(w[4]*1000)); return 0; }
        r=pl.nm<PL_MESHES ? pl.near_+pl.nm++ : old;
        IDirect3DTexture9 *keep=r->map;
        memset(r,0,sizeof *r); memset(pl.bits[r-pl.near_],0,sizeof *pl.bits); memset(pl.wall[r-pl.near_],0,sizeof *pl.wall);
        r->map=keep; r->stone=stone; r->part.vb=vb; r->part.b=b; r->part.start=s; r->part.n=n; memcpy(r->w,w,48);
        for(int a=0;a<2;a++) for(int i=0;i<3;i++) { r->axis[a][i]=w[4*i+a]*(1/sq(len)); r->axis[a][3]+=r->axis[a][i]*w[4*i+3]; }
        r->blind=!plRead(d,r,w,b,mi,nv,s,n,1); r->born=r->change=r->first=frameNo;
        if(r->blind) plSay(9,nv,n);
    }
    /* A wall which was out of sight grows its patches again from zero. */
    if(r) { if(frameNo-r->seen>30) r->born=frameNo; r->seen=frameNo; }
    return r;
}
/* Has this object stood in one place for eight frames? A cart passing by would leave its print at every step. */
static int plStill(const void *vb,INT b,UINT s,UINT n,const float *w) {
    DWORD h=2166136261u,k[7]={(DWORD)(size_t)vb,(DWORD)b,s,n}; memcpy(k+4,w+3,4); memcpy(k+5,w+7,4); memcpy(k+6,w+11,4);
    for(int i=0;i<7;i++) h=(h^k[i])*16777619u;
    h^=h>>15; if(!h) h=1;
    int g=h&1023;
    for(int i=0;i<4;i++) {
        int q=(h+i)&1023;
        if(pl.still[q].tag==h) {
            if(frameNo-pl.still[q].seen>2) pl.still[q].first=frameNo;
            pl.still[q].seen=frameNo; return frameNo-pl.still[q].first>=8;
        }
        if(pl.still[q].seen<pl.still[g].seen) g=q;
    }
    pl.still[g].tag=h; pl.still[g].first=pl.still[g].seen=frameNo; return 0;
}
/* Every opaque draw which is not plaster: part of a house in view, or an object placed on it? */
static void plNeighbour(Dev *d,const DWORD *key,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    /* The game draws every mesh again into the shadow map and the depth pass, with one texture and
       s1 empty. A wall seen there does not look like plaster and was taken for a hold in front of itself. */
    if(!pl.nm || pl.bad || !key[1] || plKey(key[1]) || plKey(key[2]) || plKey(key[3])) return;
    IDirect3DVertexBuffer9 *vb=0; UINT ofs,st; float w[12]; int skin=-1,wall=plStone(key[1]) || plStone(key[2]) || plStone(key[3]);
    if(IDirect3DDevice9_GetVertexShaderConstantF(d,8,w,3)) return;
    for(int i=0;i<pl.nm;i++) {
        PlMesh *m=pl.near_+i; int same=w[3]==m->w[3] && w[7]==m->w[7] && plSame(w,m->w,12),k=0;
        if(m->blind || frameNo-m->seen>60 || (m->stone && wall)) continue;      /* one stone wall is no ledge of another */
        if(!same) {
            float o[3]; for(int a=0;a<2;a++) o[a]=m->axis[a][0]*w[3]+m->axis[a][1]*w[7]+m->axis[a][2]*w[11]-m->axis[a][3]; o[2]=w[11];
            for(int a=0;a<3;a++) if(!(o[a]>m->frame.lo[a]-.5f && o[a]<m->frame.hi[a]+.5f)) k=1;
            if(k || m->parts>=PL_PARTS/2) continue;
        }
        if(!vb) { if(IDirect3DDevice9_GetStreamSource(d,0,&vb,&ofs,&st) || !vb) return; IDirect3DVertexBuffer9_Release(vb); }
        if(vb==m->part.vb && b==m->part.b && s==m->part.start && n==m->part.n) continue;
        for(k=0;k<m->parts;k++) { const PlPart *q=m->part_+k; if(q->vb==vb && q->b==b && q->start==s && q->n==n && q->at[0]==w[3] && q->at[1]==w[7] && q->at[2]==w[11]) break; }
        if(k<m->parts) continue;
        if(skin<0) skin=skinDecl(d);
        if(skin) return;
        if(!same && !plStill(vb,b,s,n,w)) continue;
        if(k==PL_PARTS) { plSay(10,k,0); continue; }
        if(!plBudget()) return;
        PlPart *q=m->part_+m->parts++;
        q->vb=vb; q->b=b; q->start=s; q->n=n; q->at[0]=w[3]; q->at[1]=w[7]; q->at[2]=w[11];
        if(plRead(d,m,w,b,mi,nv,s,n,0)) { m->change=frameNo; m->held+=same; }
        else m->unread+=same;      /* one odd card must not keep a whole house from falling into ruin */
    }
}
/* No holes until the holds of the house are known: some were read and none new for a while.
   A house whose windows are all separate objects never shows a part of its own: two seconds are enough. */
static int plKnown(Dev *d,PlMesh *m) {
    if(m->blind && !m->told && frameNo-m->first>300 && pl.houses++<120) {
        m->told=1;
        Log("PLASTER whole=%d,%d,%d reason=%s faces=%d parts=%d unread=%d",(int)m->w[3],(int)m->w[7],(int)m->w[11],m->stone?"unreadable stone":"unreadable",m->part.n,m->parts,m->unread);
    }
    if(m->blind || (!m->held && (m->stone || frameNo-m->first<120))) return 0;
    if(m->built>m->change) return 1;
    if(frameNo-m->change<20 || pl.mapFrame==frameNo) return m->built>0;
    pl.mapFrame=frameNo;
    if(m->unread && !m->cards && (m->cards=plCards(m))<0 && frameNo-m->change<200) { m->cards=0; return m->built>0; }
    static unsigned short out[4*PLH_N*PLH_N]; D3DLOCKED_RECT r;
    if(!m->map && IDirect3DDevice9_CreateTexture(d,2*PLH_N,2*PLH_N,1,0,D3DFMT_R5G6B5,D3DPOOL_MANAGED,&m->map,0)) m->map=0;
    if(!m->map || IDirect3DTexture9_LockRect(m->map,0,&r,0,0)) { m->blind=1; plSay(11,0,0); return 0; }
    float house[3],wide=m->frame.hi[0]-m->frame.lo[0],deep=m->frame.hi[1]-m->frame.lo[1]; int more[4]; plHouse(m->w,wide>deep?wide:deep,m->frame.hi[2]-m->frame.lo[2],house);
    plHoldMap(pl.bits[m-pl.near_],pl.wall[m-pl.near_],&m->frame,house,out,more);
    /* open = per cent of each front given to brick, before the fine detail takes about a third of it.
       All 0 on a wall of 4 x 4 m: something covers it. */
    if((m->stone ? pl.walls++ : pl.houses++)<120) Log("PLASTER house=%d,%d,%d stone=%d size=%d,%d,%d share_milli=%d (below 0: clean on purpose) parts=%d held=%d unread=%d cards=%d more=%d,%d,%d,%d open=%d,%d,%d,%d",(int)m->w[3],(int)m->w[7],(int)m->w[11],m->stone,
        (int)(m->frame.hi[0]-m->frame.lo[0]),(int)(m->frame.hi[1]-m->frame.lo[1]),(int)(m->frame.hi[2]-m->frame.lo[2]),(int)(house[0]*1000),m->parts,m->held,m->unread,m->cards,more[0],more[1],more[2],more[3],plOpen[0],plOpen[1],plOpen[2],plOpen[3]);
    for(int y=0;y<2*PLH_N;y++) memcpy((BYTE*)r.pBits+y*r.Pitch,out+y*2*PLH_N,4*PLH_N);
    IDirect3DTexture9_UnlockRect(m->map,0);
    if(!m->built) m->born=frameNo;
    m->built=frameNo;
    return 1;
}
/* The plaster variant when all of it is ready, else the ordinary program. */
static Wsh *plWall(Dev *d,IDirect3DPixelShader9 *ps,int have,const DWORD *key,int lay,INT b,UINT mi,UINT nv,UINT s,UINT n,int *on) {
    int layer=pl.mode && !pl.bad ? plLayer(key,lay) : 0;
    *on=0;
    if(layer && plTextures(d)) {
        Wsh *q=wallOf(d,ps,have|layer<<3);
        if(q && !q->sh && frameNo-q->fr>1) plSay(3,psHash(ps),lay);
        if(q && q->sh && frameNo-q->fr>=30) {
            float w[12],tint[4];
            PlMesh *m;
            if(!IDirect3DDevice9_GetVertexShaderConstantF(d,8,w,3) &&
               !IDirect3DDevice9_GetPixelShaderConstantF(d,lay==1?128:layer==2?132:131,tint,1) &&
               (m=plMesh(d,b,mi,nv,s,n,w,layer==PL_STONE)) && plKnown(d,m)) {
                const float box[4]={m->frame.lo[0],m->frame.hi[0],m->frame.lo[1],m->frame.hi[1]};
                float f=(float)(frameNo-m->born)*(1.f/40);
                if(plNumbers(w,m->frame.lo[2],m->frame.hi[2],box,tint,f>1?1:f,pl.c)) { pl.hold=m->map; *on=1; return q; }
                plSay(4,(int)(w[0]*1000),(int)(w[4]*1000));
            }
        }
    }
    return wallOf(d,ps,have);
}
typedef struct { IDirect3DBaseTexture9 *tex[4]; DWORD state[4][7]; float c[24]; int n; } PlOld;
static const int plConst[4][3]={{PL_TINT,0,2},{PL_AXIS,8,2},{PL_EDGE,16,1},{PL_HOLD,20,1}};      /* register, first float, count */
static const D3DSAMPLERSTATETYPE plState[7]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE,D3DSAMP_MIPMAPLODBIAS};
static HRESULT plUnbind(Dev *d,PlOld *o) {
    HRESULT h=0;
    for(int i=0;i<o->n;i++) {
        h|=IDirect3DDevice9_SetTexture(d,pl.sl[i],o->tex[i]);
        if(o->tex[i]) IDirect3DBaseTexture9_Release(o->tex[i]);
        for(int j=0;j<7;j++) h|=IDirect3DDevice9_SetSamplerState(d,pl.sl[i],plState[j],o->state[i][j]);
    }
    if(o->n) for(int i=0;i<4;i++) h|=IDirect3DDevice9_SetPixelShaderConstantF(d,plConst[i][0],o->c+plConst[i][1],plConst[i][2]);
    o->n=0;
    if(h) { pl.bad=1; plSay(5,h,0); }
    return h;
}
/* Free samplers of a wall program, worked out once for each. */
static const int *plSlots(const Wsh *q) {
    static DWORD a[8192]; UINT sz=sizeof a,used=0; int col;
    for(int i=0;i<16;i++) if(pl.slot[i].ps==q->ps && pl.slot[i].sh==q->sh) return pl.slot[i].sl;
    if(IDirect3DPixelShader9_GetFunction(q->ps,a,&sz)) return 0;
    PlSlot *s=pl.slot+(pl.ns++&15);
    s->ps=s->sh=0;
    if(!plSource(a,sz/4,&col,&used) || !plSamplers(used,q->sl,s->sl)) return 0;
    s->ps=q->ps; s->sh=q->sh;
    return s->sl;
}
/* Colour copies the filter and gamma of the plaster map it stands in for. Any
   failure turns the layer off, the caller then draws the game's own wall. */
static HRESULT plBind(Dev *d,const Wsh *q,int lay,const DWORD *key,PlOld *o) {
    DWORD as[2][7];
    const int *sl=plSlots(q);
    memset(o,0,sizeof *o);
    if(!sl) { pl.bad=1; plSay(7,0,0); return E_FAIL; }
    memcpy(pl.sl,sl,sizeof pl.sl);
    int two=lay==4 && plLayer(key,lay)==2,colour=lay==1 ? 1 : 2+two,normal=two;
    for(int j=0;j<7;j++) if(IDirect3DDevice9_GetSamplerState(d,colour,plState[j],&as[0][j]) || IDirect3DDevice9_GetSamplerState(d,normal,plState[j],&as[1][j])) { pl.bad=1; plSay(8,0,0); return E_FAIL; }
    for(int i=0;i<4;i++) if(IDirect3DDevice9_GetPixelShaderConstantF(d,plConst[i][0],o->c+plConst[i][1],plConst[i][2])) { pl.bad=1; plSay(8,1,0); return E_FAIL; }
    HRESULT h=0;
    for(int i=0;i<4 && !h;i++) {
        for(int j=0;j<7 && !h;j++) h=IDirect3DDevice9_GetSamplerState(d,sl[i],plState[j],&o->state[i][j]);
        if(!h) h=IDirect3DDevice9_GetTexture(d,sl[i],&o->tex[i]);
        if(h) break;
        o->n=i+1;
        static const DWORD plain[2][7]={{D3DTADDRESS_WRAP,D3DTADDRESS_WRAP,D3DTEXF_LINEAR,D3DTEXF_LINEAR,D3DTEXF_LINEAR,0,0},{D3DTADDRESS_CLAMP,D3DTADDRESS_CLAMP,D3DTEXF_LINEAR,D3DTEXF_LINEAR,D3DTEXF_NONE,0,0}};
        h=IDirect3DDevice9_SetTexture(d,sl[i],(IDirect3DBaseTexture9*)(i==3?pl.hold:pl.tex[i]));
        for(int j=0;j<7 && !h;j++) h=IDirect3DDevice9_SetSamplerState(d,sl[i],plState[j],i>1||j<2?plain[i==3][j]:as[i][j]);
    }
    for(int i=0;i<4 && !h;i++) h=IDirect3DDevice9_SetPixelShaderConstantF(d,plConst[i][0],pl.c+plConst[i][1],plConst[i][2]);
    if(h) { plSay(6,h,0); pl.bad=1; plUnbind(d,o); }
    return h;
}
static void plDrawn(const DWORD *key,int lay,UINT faces) {
    if(!pl.drawn++ || pl.drawn%20000==0) Log("PLASTER draw=%d frame=%d key=%x faces=%d meshes=%d",pl.drawn,frameNo,key[lay==1?1:plLayer(key,lay)==2?3:2],faces,pl.nm);
}
#endif
