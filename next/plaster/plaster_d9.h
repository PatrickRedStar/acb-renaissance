/* Fallen plaster on the device: which layer is plaster, the variant program,
   three textures and per-draw numbers. Everything here falls back to the
   ordinary wall program. ACB_PLASTER=0 switches the layer off. */
#ifndef PLASTER_D9_H
#define PLASTER_D9_H
#include "plaster.h"
typedef struct {
    IDirect3DVertexBuffer9 *vb;      /* identity only, never dereferenced */
    UINT ofs,first,nv;
    float row[4],low,box[4];
    int born,seen;
} PlMesh;
typedef struct { IDirect3DPixelShader9 *ps,*sh; int sl[3]; } PlSlot;
static struct {
    int mode,bad,sl[3],drawn,missing,ns;
    PlSlot slot[16];
    unsigned said;
    IDirect3DTexture9 *tex[3];      /* brick colour, brick normal, mask */
    PlMesh near_[256];
    int nm,readFrame,reads;
    float c[20];
} pl;
/* Codes, each logged once: 1 brick map missing, 2 mask texture, 3 program not supported,
   4 world matrix, 5 restore, 6 bind, 7 samplers, 8 state. 5 to 8 turn the layer off. */
static void plSay(int id,int a,int b) {
    if(pl.said>>id&1) return;
    pl.said|=1u<<id;
    Log("PLASTER code=%d frame=%d a=%x b=%x",id,frameNo,a,b);
}
static void plRelease(void) { for(int i=0;i<3;i++) DROP(pl.tex[i]); memset(&pl,0,sizeof pl); }
static void plInit(void) {
    char v[8]={0};
    plRelease();
    DWORD n=GetEnvironmentVariableA("ACB_PLASTER",v,8);
    pl.mode=!n || (n==1 && v[0]=='1');
    Log("PLASTER mode=%d",pl.mode);
}
static int plKey(DWORD k) { return k==0x570fea68u || k==0xf3b755f5u || k==0xe8cd95dau; }
/* 1 = first layer, 2 = second. Colour maps sit in s2/s3, or in s1 for one layer. */
static int plLayer(const DWORD *key,int lay) {
    if(lay==1) return plKey(key[1]);
    if(lay!=4) return 0;
    return plKey(key[3]) ? 2 : plKey(key[2]) ? 1 : 0;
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
/* Lowest world point and footprint of the drawn vertices: a building's submesh
   starts at its foot. Unreadable meshes simply get no ground or corner bonus. */
static float plLow(Dev *d,IDirect3DVertexBuffer9 *vb,UINT at,UINT st,UINT nv,const float *row,float *box) {
    IDirect3DVertexDeclaration9 *dc=0; D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1]; UINT n=MAXD3DDECLLENGTH+1;
    int pos=-1; float low=1e9f; BYTE *p=0;
    for(int i=0;i<4;i++) box[i]=0;
    if(IDirect3DDevice9_GetVertexDeclaration(d,&dc) || !dc) return -1e9f;
    if(!IDirect3DVertexDeclaration9_GetDeclaration(dc,el,&n) && n<=MAXD3DDECLLENGTH+1)
        for(UINT i=0;i<n && el[i].Stream!=0xff;i++)
            if(!el[i].Stream && el[i].Usage==D3DDECLUSAGE_POSITION && !el[i].UsageIndex && el[i].Type==D3DDECLTYPE_SHORT4) pos=el[i].Offset;
    IDirect3DVertexDeclaration9_Release(dc);
    if(pos<0 || (UINT)pos+8>st || nv>20000 || !vbFits(vb,at,nv*st) ||
       IDirect3DVertexBuffer9_Lock(vb,at,nv*st,(void**)&p,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) return -1e9f;
    for(UINT i=0;p && i<nv;i++) {
        short q[4]; memcpy(q,p+i*st+pos,8);
        float s=ab((float)q[3])*3.81481368e-6f,z=(q[0]*row[0]+q[1]*row[1]+q[2]*row[2])*s+row[3];
        if(z<low) low=z;
        for(int a=0;a<2;a++) { float v=q[a]*s; if(!i || v<box[2*a]) box[2*a]=v; if(!i || v>box[2*a+1]) box[2*a+1]=v; }
    }
    IDirect3DVertexBuffer9_Unlock(vb);
    return p ? low : -1e9f;
}
static PlMesh *plMesh(Dev *d,INT b,UINT mi,UINT nv,const float *row) {
    IDirect3DVertexBuffer9 *vb=0; UINT ofs=0,st=0;
    if(b<-(INT)mi || IDirect3DDevice9_GetStreamSource(d,0,&vb,&ofs,&st) || !vb) return 0;
    UINT first=(UINT)(b+(INT)mi);
    PlMesh *old=pl.near_,*r=0;
    for(int i=0;i<pl.nm && !r;i++) {
        PlMesh *q=pl.near_+i;
        if(q->vb==vb && q->ofs==ofs && q->first==first && q->nv==nv && q->row[0]==row[0] && q->row[1]==row[1] && q->row[2]==row[2] && q->row[3]==row[3]) r=q;
        else if(q->seen<old->seen) old=q;
    }
    if(!r && (pl.nm<256 || frameNo-old->seen>60)) {
        if(pl.readFrame!=frameNo) { pl.readFrame=frameNo; pl.reads=0; }
        if(pl.reads<2) {
            pl.reads++;
            r=pl.nm<256 ? pl.near_+pl.nm++ : old;
            r->vb=vb; r->ofs=ofs; r->first=first; r->nv=nv; memcpy(r->row,row,16);
            r->low=plLow(d,vb,ofs+first*st,st,nv,row,r->box); r->born=frameNo;
        }
    }
    IDirect3DVertexBuffer9_Release(vb);
    /* A wall which was out of sight grows its patches again from zero. */
    if(r) { if(frameNo-r->seen>30) r->born=frameNo; r->seen=frameNo; }
    return r;
}
/* The plaster variant when all of it is ready, else the ordinary program. */
static Wsh *plWall(Dev *d,IDirect3DPixelShader9 *ps,int have,const DWORD *key,int lay,INT b,UINT mi,UINT nv,int *on) {
    int layer=pl.mode && !pl.bad ? plLayer(key,lay) : 0;
    *on=0;
    if(layer && plTextures(d)) {
        Wsh *q=wallOf(d,ps,have|layer<<3);
        if(q && !q->sh && frameNo-q->fr>1) plSay(3,psHash(ps),lay);
        if(q && q->sh && frameNo-q->fr>=30) {
            float w[12],tint[4];
            PlMesh *m;
            if(!IDirect3DDevice9_GetVertexShaderConstantF(d,8,w,3) &&
               !IDirect3DDevice9_GetPixelShaderConstantF(d,lay==1?128:layer==1?131:132,tint,1) &&
               (m=plMesh(d,b,mi,nv,w+8))) {
                float f=(float)(frameNo-m->born)*(1.f/40);
                if(plNumbers(w,m->low,m->box,tint,f>1?1:f,pl.c)) { *on=1; return q; }
                plSay(4,(int)(w[0]*1000),(int)(w[4]*1000));
            }
        }
    }
    return wallOf(d,ps,have);
}
typedef struct { IDirect3DBaseTexture9 *tex[3]; DWORD state[3][7]; float c[20]; int n; } PlOld;
static const D3DSAMPLERSTATETYPE plState[7]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE,D3DSAMP_MIPMAPLODBIAS};
static HRESULT plUnbind(Dev *d,PlOld *o) {
    HRESULT h=0;
    for(int i=0;i<o->n;i++) {
        h|=IDirect3DDevice9_SetTexture(d,pl.sl[i],o->tex[i]);
        if(o->tex[i]) IDirect3DBaseTexture9_Release(o->tex[i]);
        for(int j=0;j<7;j++) h|=IDirect3DDevice9_SetSamplerState(d,pl.sl[i],plState[j],o->state[i][j]);
    }
    if(o->n) { h|=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_TINT,o->c,2); h|=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_AXIS,o->c+8,2); h|=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_EDGE,o->c+16,1); }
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
    int colour=lay==1 ? 1 : plLayer(key,lay)+1,normal=lay==1 ? 0 : plLayer(key,lay)-1;
    for(int j=0;j<7;j++) if(IDirect3DDevice9_GetSamplerState(d,colour,plState[j],&as[0][j]) || IDirect3DDevice9_GetSamplerState(d,normal,plState[j],&as[1][j])) { pl.bad=1; plSay(8,0,0); return E_FAIL; }
    if(IDirect3DDevice9_GetPixelShaderConstantF(d,PL_TINT,o->c,2) || IDirect3DDevice9_GetPixelShaderConstantF(d,PL_AXIS,o->c+8,2) || IDirect3DDevice9_GetPixelShaderConstantF(d,PL_EDGE,o->c+16,1)) { pl.bad=1; plSay(8,1,0); return E_FAIL; }
    HRESULT h=0;
    for(int i=0;i<3 && !h;i++) {
        for(int j=0;j<7 && !h;j++) h=IDirect3DDevice9_GetSamplerState(d,sl[i],plState[j],&o->state[i][j]);
        if(!h) h=IDirect3DDevice9_GetTexture(d,sl[i],&o->tex[i]);
        if(h) break;
        o->n=i+1;
        static const DWORD plain[7]={D3DTADDRESS_WRAP,D3DTADDRESS_WRAP,D3DTEXF_LINEAR,D3DTEXF_LINEAR,D3DTEXF_LINEAR,0,0};
        h=IDirect3DDevice9_SetTexture(d,sl[i],(IDirect3DBaseTexture9*)pl.tex[i]);
        for(int j=0;j<7 && !h;j++) h=IDirect3DDevice9_SetSamplerState(d,sl[i],plState[j],i==2||j<2?plain[j]:as[i][j]);
    }
    if(!h) h=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_TINT,pl.c,2);
    if(!h) h=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_AXIS,pl.c+8,2);
    if(!h) h=IDirect3DDevice9_SetPixelShaderConstantF(d,PL_EDGE,pl.c+16,1);
    if(h) { plSay(6,h,0); pl.bad=1; plUnbind(d,o); }
    return h;
}
static void plDrawn(const DWORD *key,int lay,UINT faces) {
    if(!pl.drawn++ || pl.drawn%20000==0) Log("PLASTER draw=%d frame=%d key=%x faces=%d meshes=%d",pl.drawn,frameNo,key[lay==1?1:plLayer(key,lay)+1],faces,pl.nm);
}
#endif
