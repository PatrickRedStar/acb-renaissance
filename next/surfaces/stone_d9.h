/* Adaptive relief on selected opaque materials. Included once above wall() in gfx/walls.h.
   Bound to the verified DX9 shader pair. Does not touch collision, physics,
   animation, archives, the proxy DLL, or original vertex/index data. */
#ifndef STONE_D9_H
#define STONE_D9_H
#include "stone_mesh.h"
#include "stone_moulding.h"
#include "stone_rim.h"
#include "stone_time.h"
#include "stone_budget.h"
#include "stone_vs.h"
#include "stone_stencil.h"
#define SW_SLOTS SW_ACTIVE
enum { SW_KNOWN=256 };
enum { SW_IDLE=300 };      /* frames, about five seconds: a mesh not drawn for so long is given back */
typedef struct {
    unsigned candidate, gate, render, shader, source, budget, distant, invalid, busy, pending, drawn;
    unsigned stamp, details, blend, view;
    SwPace pace;
} SwStat;
typedef struct {
    SwInput input;
    SwPlan plan;
    SwGrad grad[SW_LIMIT];
    unsigned tilts,overhang;
    IDirect3DVertexBuffer9 *vb;
    IDirect3DIndexBuffer9 *ib;
    int seen,done,start,lipVertices,soft;
    DWORD key;
    float amplitude,distance;
    SwU8 map[SW_SIDE*SW_SIDE];
    float scale;
} SwSlot;
static struct {
    Dev *dev;
    IDirect3DVertexShader9 *vs[4]; /* indexed like swPrograms */
    struct { IDirect3DVertexShader9 *vs; int k; } known[SW_KNOWN];
    SwBudget budget;
    SwBuildQueue builds;
    SwView sight;
    SwGuess *guess;
    int learned,learnFrame;
    SwStat stats[SW_KINDS];
    int kind;
    IDirect3DVertexDeclaration9 *decl;
    SwSlot slot[SW_SLOTS];
    int lastSlice, mode, logged, error, courses, doors, trim;
    int doorSteps,clay,clayReady,clayReported;
    int mould,mouldReady,mouldReported;
    SwU8 mouldMap[SW_SIDE*SW_SIDE];
    int tilt,lit[4],eaves,corniceLip;
    unsigned seenKeys, drawnKeys, litKeys;
    unsigned badMaps;
    DWORD stagedKey;
    SwU8 stagedMap[SW_SIDE*SW_SIDE],clayMap[SW_SIDE*SW_SIDE];
    unsigned drawn, attempted;
    int idleFrame,freed,told;
} sw;
typedef struct {
    IDirect3DVertexShader9 *vs;
    IDirect3DVertexDeclaration9 *decl;
    IDirect3DVertexBuffer9 *vb[2];
    IDirect3DIndexBuffer9 *ib;
    UINT ofs[2], stride[2];
    float scale,eye[4],ahead[3],near_;
    int colored,partial,program;
    float uvScale[2],mix[2];
    SwPlace id;
} SwOld;
static void swLog(int id,int a,int b) {
    if (sw.logged & (1<<id)) return;
    sw.logged|=1<<id;
    Log("STONE code=%d frame=%d a=%d b=%d",id,frameNo,a,b);
}
/* Diagnostic rows are cumulative per material. The first reason of each
   category is recorded once, including actual pool/usage on refusal. */
static void swDetail(unsigned what,DWORD a,DWORD b) {
    SwStat *z=sw.stats+sw.kind;
    if(z->details & (1u<<what)) return;
    z->details|=1u<<what;
    Log("RELIEF detail=%x code=%d a=%x b=%x",swMat[sw.kind].key,what,a,b);
}
static void swReport(SwStat *z) {
    if((unsigned)frameNo-z->stamp<600u && z->candidate!=1) return;
    z->stamp=frameNo;
    Log("RELIEF count=%x frame=%d seen=%d gate=%d state=%d vs=%d source=%d budget=%d far=%d invalid=%d full=%d pending=%d drawn=%d",
        swMat[sw.kind].key,frameNo,z->candidate,z->gate,z->render,z->shader,z->source,z->budget,z->distant,z->invalid,z->busy,z->pending,z->drawn);
    if(z->render) Log("RELIEF refuse=%x blend=%d view=%d other=%d need_milli=%d",swMat[sw.kind].key,z->blend,z->view,z->render-z->blend-z->view,(int)(sw.sight.need*1000));
}
static void swPace(int k,int event,float weight) {
    SwPace *p=&sw.stats[k].pace;
    if(swRecordPace(p,(unsigned)frameNo,event,weight))
        Log("RELIEF pace=%x frame=%d warm=%d admitted=%d submitted=%d half=%d strong=%d peak=%d",
            swMat[k].key,frameNo,p->n[SW_WARM],p->n[SW_ADMITTED],p->n[SW_DRAW],
            p->n[SW_HALF],p->n[SW_STRONG],p->peak);
}
static void swFreeSlot(SwSlot *c) {
    if(c->vb) IDirect3DVertexBuffer9_Release(c->vb);
    if(c->ib) IDirect3DIndexBuffer9_Release(c->ib);
    c->vb=0; c->ib=0; c->done=0; c->input.count=0;
}
/* Once per frame: return meshes out of use, and say what the buffers really hold. The
   process has 32 bits of address space, and the managed pool may keep a second copy. */
static void swIdle(void) {
    if(sw.idleFrame==frameNo) return;
    sw.idleFrame=frameNo;
    int kb=0,used=0;
    for(int i=0;i<SW_SLOTS;i++) {
        SwSlot *c=sw.slot+i;
        if(c->input.count && frameNo-c->seen>SW_IDLE) { swForgetBuild(&sw.builds,i); swFreeSlot(c); sw.freed++; }
        if(c->vb) { used++; kb+=(c->plan.vertices*(int)sizeof(SwVertex)+c->plan.indices*2)/1024; }
    }
    if(kb>sw.told+1024 || (frameNo%3600==0 && used)) {
        if(kb>sw.told) sw.told=kb;
        Log("RELIEF memory frame=%d meshes=%d kb=%d peak_kb=%d freed=%d",frameNo,used,kb,sw.told,sw.freed);
    }
}
static void swRelease(void) {
    swTimeClose();
    for(int i=0;i<SW_SLOTS;i++) swFreeSlot(sw.slot+i);
    if(sw.decl) IDirect3DVertexDeclaration9_Release(sw.decl);
    for(int k=0;k<4;k++) if(sw.vs[k]) IDirect3DVertexShader9_Release(sw.vs[k]);
    for(int k=0;k<SW_KNOWN;k++) if(sw.known[k].vs) IDirect3DVertexShader9_Release(sw.known[k].vs);
    memset(&sw,0,sizeof(sw));
}
static void swInit(Dev *d) {
    char v[8]={0};
    swRelease(); sw.dev=d; sw.lastSlice=-1;
    DWORD len=GetEnvironmentVariableA("ACB_STONE",v,8);
    /* Only the separately selected experimental module enables geometry.
       Optional 0 = full bypass, 1 = observation, 2 = geometry. */
    sw.mode=!len ? 2 : (len==1 && v[0]=='2' ? 2 : len==1 && v[0]=='1' ? 1 : 0);
    len=GetEnvironmentVariableA("ACB_COURSES",v,8);
    sw.courses=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_CLAY",v,8);
    sw.clay=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_OVERHANG",v,8);
    sw.eaves=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_CORNICE_LIP",v,8);
    sw.corniceLip=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_DOORS",v,8);
    sw.doors=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_DOOR_STEPS",v,8);
    sw.doorSteps=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_TRIM",v,8);
    sw.trim=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_MOULDING",v,8);
    sw.mould=sw.trim && (!len || (len==1 && v[0]=='1'));
    len=GetEnvironmentVariableA("ACB_PRIORITY",v,8);
    sw.budget.enabled=!len || (len==1 && v[0]=='1');
    len=GetEnvironmentVariableA("ACB_RELIEF_LIGHT",v,8);
    sw.tilt=!len || (len==1 && v[0]=='1');
    if(sw.mode==2) swTimeInit(0);
    swLog(0,sw.mode,SW_NV);
}
static void swDrop(SwOld *o) {
    if(o->vs) IDirect3DVertexShader9_Release(o->vs);
    if(o->decl) IDirect3DVertexDeclaration9_Release(o->decl);
    for(int i=0;i<2;i++) if(o->vb[i]) IDirect3DVertexBuffer9_Release(o->vb[i]);
    if(o->ib) IDirect3DIndexBuffer9_Release(o->ib);
    o->vs=0; o->decl=0; o->vb[0]=o->vb[1]=0; o->ib=0;
}
/* The game's own variants of the two opaque wall programs: plain, with a
   point light, with a light loop, and the short one without shadows. All
   of them only read the vertex outputs which the adapted program keeps. */
static int swPixel(int layers,DWORD ps) {
    if(layers==4) return ps==0x546f0258u;
    return layers==1 && (ps==0x90aab900u || ps==0x2b7b58bau || ps==0x658bcd4eu || ps==0x7bccb436u);
}
/* Only a regular opaque pass which writes depth. Never force ZFUNC.
   Camera check excludes the mirrored view and requires an orthogonal
   transform with uniform scale, so local offsets have a metric bound. */
static int swPass(Dev *d,SwOld *o) {
    static const D3DRENDERSTATETYPE state[]={
        D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHABLENDENABLE,
        D3DRS_ALPHATESTENABLE,D3DRS_COLORWRITEENABLE,D3DRS_DEPTHBIAS,
        D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_STENCILENABLE};
    DWORD r[9]; BOOL deform=TRUE;
    for(int i=0;i<9;i++) if(IDirect3DDevice9_GetRenderState(d,state[i],&r[i])) return 0;
    if(r[0]!=D3DZB_TRUE || !r[1] || (r[2]!=D3DCMP_LESSEQUAL && r[2]!=D3DCMP_LESS) ||
       r[4] || (r[5]&7)!=7 || (r[6]&0x7fffffff) || (r[7]&0x7fffffff)) {
        swDetail(1,r[2],r[0]|r[1]<<2|r[3]<<8|r[4]<<9|r[8]<<10);
        swLog(3,(int)(r[0]|r[1]<<2|r[2]<<3|r[3]<<8|r[4]<<9|r[8]<<10),(int)r[5]);
        return 0;
    }
    if(r[3]) {
        /* Half of the BaseStone and door draws in the game: a house fades by a
           constant factor with the same program and depth writes. The mesh fades
           with it. Other factors are refused and logged as code 25. */
        DWORD src=0,dst=0,op=0;
        if(IDirect3DDevice9_GetRenderState(d,D3DRS_SRCBLEND,&src) || IDirect3DDevice9_GetRenderState(d,D3DRS_DESTBLEND,&dst) ||
           IDirect3DDevice9_GetRenderState(d,D3DRS_BLENDOP,&op)) return 0;
        int same=swBlendSafe(src,dst,op);
        swDetail(25+same,src|dst<<8,op);
        if(!same) { sw.stats[sw.kind].blend++; return 0; }
    }
    if(r[8]) {
        static const D3DRENDERSTATETYPE stencil[]={D3DRS_TWOSIDEDSTENCILMODE,
            D3DRS_STENCILFUNC,D3DRS_STENCILFAIL,D3DRS_STENCILZFAIL,D3DRS_STENCILPASS,
            D3DRS_CCW_STENCILFUNC,D3DRS_CCW_STENCILFAIL,D3DRS_CCW_STENCILZFAIL,D3DRS_CCW_STENCILPASS};
        DWORD q[9];
        for(int i=0;i<9;i++) if(IDirect3DDevice9_GetRenderState(d,stencil[i],&q[i])) return 0;
        int safe=swStencilSafe(q);
        swDetail(16+safe,swStencilPack(q),r[8]);
        if(!safe) return 0;
    }
    float clipZ[4],clipW[4],worldEye[4],w[12];
    if(IDirect3DDevice9_GetVertexShaderConstantB(d,15,&deform,1) || deform) { swDetail(18,deform,0); sw.stats[sw.kind].view++; return 0; }
    if(IDirect3DDevice9_GetPixelShaderConstantF(d,12,worldEye,1) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,2,clipZ,1) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,3,clipW,1) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,8,w,3) ||
       IDirect3DDevice9_GetVertexShaderConstantF(d,12,o->eye,1)) return 0;
    float depth=clipW[3],len=0;
    for(int i=0;i<3;i++) {
        depth+=o->eye[i]*clipW[i];
        float e=w[4*i+3]-worldEye[i];
        for(int j=0;j<3;j++) e+=w[4*i+j]*o->eye[j];
        if(!(ab(e)<.05f)) { swDetail(19,(DWORD)i,(DWORD)(int)(ab(e)<1e5f?ab(e)*1000:-1)); sw.stats[sw.kind].view++; return 0; }
    }
    if(!(ab(depth)<.1f)) { swDetail(20,(DWORD)(int)(ab(depth)<1e5f?ab(depth)*1000:-1),(DWORD)(int)((clipW[0]*clipW[0]+clipW[1]*clipW[1]+clipW[2]*clipW[2])*1000)); sw.stats[sw.kind].view++; return 0; }
    for(int i=0;i<3;i++) for(int j=0;j<=i;j++) {
        float a=0;
        for(int k=0;k<3;k++) a+=w[i*4+k]*w[j*4+k];
        if(!i) len=a;
        if(!(len>=.0625f && len<=16 && ab(a-(i==j?len:0))<.002f*len)) { swDetail(21,(DWORD)(i*3+j),(DWORD)(int)(ab(a)<1e5f?ab(a)*1000:-1)); return 0; }
    }
    memcpy(o->id.world,w,sizeof(w));
    o->scale=sq(len);
    /* The gradient of clip w is the view direction in mesh units. */
    float g=clipW[0]*clipW[0]+clipW[1]*clipW[1]+clipW[2]*clipW[2];
    g=g>1e-12f ? SW_AHEAD/(sq(g)*o->scale) : 0;
    for(int i=0;i<3;i++) o->ahead[i]=o->eye[i]+clipW[i]*g;
    o->near_=swNear(clipZ,clipW);
    return 1;
}
/* Which of the four programs, 4 = none of them. Holds, houses and relief ask for
   nearly every wall, so the answer is kept, a negative one too. The reference keeps
   the program alive: its address cannot pass to another one while it is listed. */
static int swProgramOf(IDirect3DVertexShader9 *vs,DWORD *code,UINT room) {
    UINT_PTR a=(UINT_PTR)vs;
    int at=(int)((a>>4^a>>12)&(SW_KNOWN-1)),k=0;
    if(!code) {
        if(sw.known[at].vs==vs) return sw.known[at].k;
        static DWORD own[458]; code=own; room=sizeof(own);
    }
    /* Query the actual size using COM. The host redefines GetFunction's
       C macro as a bounded copy, which refuses a zero byte capacity.
       Keep the bounded copy below, even for an already checked size. */
    UINT need=0;
    if(vs->lpVtbl->GetFunction(vs,0,&need)) return 4;
    UINT size=need;
    DWORD hash=2166136261u;
    if(need>room) k=4;
    else {
        if(IDirect3DVertexShader9_GetFunction(vs,code,&size) || size!=need) return 4;
        for(UINT j=0;j<size;j++) hash=(hash^((BYTE*)code)[j])*16777619u;
        while(k<4 && (size!=swPrograms[k].words*4 || hash!=swPrograms[k].hash)) k++;
    }
    if(k==4) swDetail(2,need,need>room?0:hash);
    if(sw.known[at].vs!=vs) {
        IDirect3DVertexShader9_AddRef(vs);
        if(sw.known[at].vs) IDirect3DVertexShader9_Release(sw.known[at].vs);
        sw.known[at].vs=vs;
    }
    return sw.known[at].k=k;
}
static int swVS(Dev *d, SwOld *o) {
    static DWORD code[458];
    if(IDirect3DDevice9_GetVertexShader(d,&o->vs) || !o->vs) return 0;
    int k=swProgramOf(o->vs,0,0);
    if(k==4 || sw.lit[k]<0) return 0;
    int color=k&1;
    o->program=k; o->colored=color;
    if(sw.mode==1 || sw.vs[k]) return 1;
    if(swProgramOf(o->vs,code,sizeof(code))!=k) return 0;
    UINT size=swPrograms[k].words*4;
    static DWORD program[SW_PROGRAM_WORDS];
    static const D3DVERTEXELEMENT9 el[]={
        {0,0,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_FLOAT2,0,D3DDECLUSAGE_TEXCOORD,0},
        {0,24,D3DDECLTYPE_FLOAT1,0,D3DDECLUSAGE_TEXCOORD,4},
        {0,28,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_NORMAL,0},
        {0,32,D3DDECLTYPE_UBYTE4,0,D3DDECLUSAGE_TANGENT,0},
        {0,36,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,6},
        {0,48,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},D3DDECL_END()};
    if(!sw.decl && IDirect3DDevice9_CreateVertexDeclaration(d,el,&sw.decl)) { sw.error=1; return 0; }
    /* The blend weights of two layers occupy the bytes used by the slope. */
    for(int lit=k<2?sw.tilt:0;lit>=0;lit--) {
        if(!swVertexProgram(program,SW_PROGRAM_WORDS,code,size/4,color,lit)) return 0;
        IDirect3DVertexShader9 *shader=0;
        if(!IDirect3DDevice9_CreateVertexShader(d,program,&shader) && shader) {
            sw.vs[k]=shader;
            sw.lit[k]=lit;
            return 1;
        }
        if(lit) swLog(17,k,0);
    }
    /* Losing the two-layer walls must not switch off the others. */
    if(k>1) { sw.lit[k]=-1; swLog(22,k,0); return 0; }
    sw.error=1; return 0;
}
/* UV scale and blend of a two-layer draw, see the end of the pixel program:
   share = (1+gain)*(W-.5) + gain*((1-a2+a3)/2+bias-.5) + .5. */
static int swLayers(Dev *d,SwOld *o) {
    o->uvScale[0]=o->uvScale[1]=1; o->mix[0]=o->mix[1]=0;
    if(o->program<2) return 1;
    float s[4],c[8];
    if(IDirect3DDevice9_GetVertexShaderConstantF(d,100,s,1) ||
       IDirect3DDevice9_GetPixelShaderConstantF(d,129,c,2)) return 0;
    float g=c[0],b=c[4];
    if(!(ab(s[0])>.01f && ab(s[0])<64 && ab(s[1])>.01f && ab(s[1])<64 &&
         g>=0 && g<64 && b>-8 && b<8)) { swDetail(22,(DWORD)(int)(ab(g)<1e5f?g*1000:-1),(DWORD)(int)(ab(b)<1e5f?b*1000:-1)); return 0; }
    o->uvScale[0]=s[0]; o->uvScale[1]=s[1];
    o->mix[0]=1+g; o->mix[1]=g*b-.5f*g;
    return 1;
}
/* Read into staging before evicting or fading an existing placement.
   One candidate can be promoted over several frames. Keep the CPU copy
   by immutable material key, never a borrowed D3D texture pointer. */
static int swMapRead(IDirect3DTexture9 *tex) {
    D3DSURFACE_DESC desc; D3DLOCKED_RECT r;
    if(!tex || IDirect3DTexture9_GetLevelDesc(tex,2,&desc)) return 1;
    if(desc.Format!=D3DFMT_L8 || desc.Pool!=D3DPOOL_MANAGED) return 2;
    if(desc.Width!=SW_SIDE || desc.Height!=SW_SIDE) return 3;
    if(IDirect3DTexture9_LockRect(tex,2,&r,0,D3DLOCK_READONLY)) return 4;
    int valid=r.pBits && r.Pitch>=SW_SIDE && r.Pitch<=65536;
    if(valid) for(int j=0;j<SW_SIDE;j++)
        memcpy(sw.stagedMap+j*SW_SIDE,(BYTE*)r.pBits+j*r.Pitch,SW_SIDE);
    if(IDirect3DTexture9_UnlockRect(tex,2)) return 6;
    return valid?0:5;
}
static const SwU8 *swHeight(DWORD key,IDirect3DTexture9 *tex) {
    /* Retain the two immutable fitted fields across slot evictions.
       swRelease clears the fit and the cache on device reinit. */
    if(key==0xfc1f7b74u && sw.clayReady) return sw.clayMap;
    if(key==SW_MOULD_KEY && sw.mouldReady) return sw.mouldMap;
    if(sw.stagedKey==key) return sw.stagedMap;
    for(int i=0;i<SW_SLOTS;i++) {
        SwSlot *s=sw.slot+i;
        if(s->input.count && s->key==key && !s->soft) return s->map;
    }
    sw.stagedKey=0;
    int reason=swMapRead(tex);
    if(reason) {
        sw.badMaps|=1u<<sw.kind;
        sw.stats[sw.kind].invalid++;
        Log("STONE code=14 frame=%d a=%d b=%d key=%08x",frameNo,sw.kind,reason,key);
        return 0;
    }
    if(key==0xfc1f7b74u && sw.courses && sw.clay) {
        sw.clayReady=swClayPrepare(sw.stagedMap);
        if(!sw.clayReported || sw.clayReady)
            Log("CLAY fit=%d frame=%d key=%08x",sw.clayReady,frameNo,key);
        sw.clayReported=1;
        if(sw.clayReady) {
            memcpy(sw.clayMap,sw.stagedMap,sizeof sw.clayMap);
            return sw.clayMap;
        }
    }
    if(key==SW_MOULD_KEY && sw.mould) {
        sw.mouldReady=swMouldPrepare(key,sw.stagedMap);
        if(!sw.mouldReported || sw.mouldReady)
            Log("MOULD fit=%d frame=%d key=%08x",sw.mouldReady,frameNo,key);
        sw.mouldReported=1;
        if(sw.mouldReady) {
            memcpy(sw.mouldMap,sw.stagedMap,sizeof sw.mouldMap);
            return sw.mouldMap;
        }
    }
    swPrepareMap(key,sw.stagedMap);
    sw.stagedKey=key;
    return sw.stagedMap;
}
static int swSpan(UINT ofs,UINT stride,UINT size,UINT start,UINT num,UINT *at) {
    if(!stride || ofs>size || start>(size-ofs)/stride) return 0;
    *at=ofs+start*stride;
    return num && num<=(size-*at)/stride;
}
static int swSource(Dev *d,SwOld *o,INT b,UINT mi,UINT nv,UINT s,UINT faces,SwInput *in) {
    D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1];
    UINT ne=MAXD3DDECLLENGTH+1,at;
    if(nv<3 || nv>SW_LIMIT || mi>65536-nv || b<-(INT)mi || b>0x7fffffff-(INT)mi ||
       IDirect3DDevice9_GetVertexDeclaration(d,&o->decl) || !o->decl ||
       IDirect3DVertexDeclaration9_GetDeclaration(o->decl,el,&ne) ||
       !ne || ne>MAXD3DDECLLENGTH+1) return 0;
    int col=-1,cstream=0,swap=0;
    int pos=-1,nor=-1,tan=-1,uv=-1,ao=-1,src=0,chan=0,maxoff=0;
    int dump=!(sw.stats[sw.kind].details & (1u<<3));
    sw.stats[sw.kind].details|=1u<<3;
    for(UINT i=0;i<ne && el[i].Stream!=0xff;i++) {
        int u=el[i].Usage, t=el[i].Type, j=el[i].UsageIndex, x=el[i].Offset;
        if(dump) Log("STONE decl key=%x stream=%d off=%d type=%d usage=%d index=%d",swMat[sw.kind].key,
                (int)el[i].Stream,x,t,u,j);
        if(el[i].Stream>1 || el[i].Method!=0) return 0;
        if(u==D3DDECLUSAGE_TEXCOORD && j==4 &&
           (t==D3DDECLTYPE_D3DCOLOR || t==D3DDECLTYPE_UBYTE4N)) {
            ao=x; src=el[i].Stream; chan=t==D3DDECLTYPE_D3DCOLOR?2:0;
        }
        if(o->colored && u==D3DDECLUSAGE_COLOR && !j &&
           (t==D3DDECLTYPE_D3DCOLOR || t==D3DDECLTYPE_UBYTE4N)) {
            col=x; cstream=el[i].Stream; swap=t==D3DDECLTYPE_UBYTE4N;
        }
        if(el[i].Stream || j) continue;
        if(u==D3DDECLUSAGE_POSITION && t==D3DDECLTYPE_SHORT4) pos=x;
        if(u==D3DDECLUSAGE_NORMAL && t==D3DDECLTYPE_UBYTE4) nor=x;
        if(u==D3DDECLUSAGE_TANGENT && t==D3DDECLTYPE_UBYTE4) tan=x;
        if(u==D3DDECLUSAGE_TEXCOORD && t==D3DDECLTYPE_SHORT2N) uv=x;
    }
    swLog(4,(int)nv,ao);
    if(pos<0 || nor<0 || tan<0 || uv<0 || ao<0 || (o->colored && col<0)) return 0;
    maxoff=swLarger(swLarger(pos+8,uv+4),swLarger(nor+4,tan+4));
    UINT first=(UINT)(b+(INT)mi);
    in->count=nv; in->faces=faces;
    for(int i=0;i<=swLarger(src,cstream);i++) {
        D3DVERTEXBUFFER_DESC vd; UINT freq;
        if(IDirect3DDevice9_GetStreamSourceFreq(d,i,&freq) || freq!=1 ||
           IDirect3DDevice9_GetStreamSource(d,i,&o->vb[i],&o->ofs[i],&o->stride[i]) ||
           !o->vb[i] || IDirect3DVertexBuffer9_GetDesc(o->vb[i],&vd)) return 0;
        /* The game creates its static meshes WRITEONLY. The managed pool
           keeps a system copy, which blades.c and pots_game.h read too. */
        if(vd.Pool!=D3DPOOL_MANAGED || (vd.Usage&D3DUSAGE_DYNAMIC)) {
            swDetail(4+i,vd.Pool,vd.Usage); return 0;
        }
        if(o->stride[i]>64 || (!i && o->stride[i]<(UINT)maxoff) ||
           (src==i && o->stride[i]<(UINT)ao+4) ||
           (col>=0 && cstream==i && o->stride[i]<(UINT)col+4) ||
           !swSpan(o->ofs[i],o->stride[i],vd.Size,first,nv,&at)) return 0;
        if(!i && (at || vd.Size!=o->stride[i]*nv)) o->partial|=1;
        BYTE *p=0;
        if(IDirect3DVertexBuffer9_Lock(o->vb[i],at,o->stride[i]*nv,(void**)&p,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) return 0;
        int valid=p!=0;
        if(p) for(UINT j=0;j<nv;j++,p+=o->stride[i]) {
            SwVertex *v=&in->v[j];
            if(!i) {
                short q[4],a[2];
                memcpy(q,p+pos,8); memcpy(a,p+uv,4);
                if(!q[3]) valid=0;
                float scale=ab(q[3]*3.81481368e-6f);
                for(int k=0;k<3;k++) v->p[k]=q[k]*scale;
                v->p[3]=q[3]<0?-1.f:1.f;
                for(int k=0;k<2;k++) v->uv[k]=a[k]==-32768?-1.f:a[k]*(1.f/32767);
                memcpy(v->normal,p+nor,4); memcpy(v->tangent,p+tan,4);
            }
            if(!o->colored) memset(v->color,255,4);
            else if(i==cstream) {
                memcpy(v->color,p+col,4);
                if(swap) { BYTE tmp=v->color[2]; v->color[2]=v->color[0]; v->color[0]=tmp; }
            }
            if(i==src) v->light=p[ao+chan]*(1.f/255.f);
        }
        if(IDirect3DVertexBuffer9_Unlock(o->vb[i]) || !valid) return 0;
    }
    D3DINDEXBUFFER_DESC id;
    if(IDirect3DDevice9_GetIndices(d,&o->ib) || !o->ib ||
       IDirect3DIndexBuffer9_GetDesc(o->ib,&id) || id.Format!=D3DFMT_INDEX16) return 0;
    if(id.Pool!=D3DPOOL_MANAGED || (id.Usage&D3DUSAGE_DYNAMIC)) {
        swDetail(6,id.Pool,id.Usage); return 0;
    }
    if(!swSpan(0,2,id.Size,s,faces*3,&at)) return 0;
    if(at || id.Size!=faces*6) o->partial|=2;
    SwU16 *ip=0;
    if(IDirect3DIndexBuffer9_Lock(o->ib,at,faces*6,(void**)&ip,D3DLOCK_READONLY|D3DLOCK_NOOVERWRITE)) return 0;
    int valid=ip!=0;
    if(ip) for(unsigned j=0;j<faces*3;j++) {
        if(ip[j]<mi || ip[j]>=mi+nv) valid=0;
        in->ix[j]=(SwU16)(ip[j]-mi);
    }
    if(IDirect3DIndexBuffer9_Unlock(o->ib)) return 0;
    return valid;
}
static int swEqualInput(const SwInput *a,const SwInput *b) {
    if(a->count!=b->count || a->faces!=b->faces) return 0;
    const unsigned char *p=(const unsigned char*)a->v,*q=(const unsigned char*)b->v;
    for(unsigned j=0;j<a->count*sizeof(SwVertex);j++) if(p[j]!=q[j]) return 0;
    for(unsigned j=0;j<a->faces*3;j++) if(a->ix[j]!=b->ix[j]) return 0;
    return 1;
}
static float swBoxRank(const SwOld *o,const float *lo,const float *hi,float dist) {
    SwPlan p; float size=0;
    memcpy(p.lo,lo,12); memcpy(p.hi,hi,12);
    for(int i=0;i<3;i++) if(hi[i]-lo[i]>size) size=hi[i]-lo[i];
    return swRank(dist,sq(swDist2(&p,o->ahead))*o->scale,size*o->scale);
}
static void swBox(const SwInput *in,float *lo,float *hi) {
    for(int j=0;j<3;j++) lo[j]=hi[j]=in->v[0].p[j];
    for(unsigned i=1;i<in->count;i++) for(int j=0;j<3;j++) {
        float x=in->v[i].p[j];
        if(x<lo[j]) lo[j]=x;
        if(x>hi[j]) hi[j]=x;
    }
}
/* Decide from the remembered box alone. 1 = inspect, 0 = refused and counted,
   -1 = first sight, the caller reads the box. */
static int swSight(Dev *d,SwOld *o,const SwMaterial *m,SwStat *z) {
    IDirect3DVertexBuffer9 *vb=0; UINT a,b;
    if(IDirect3DDevice9_GetStreamSource(d,0,&vb,&a,&b) || !vb) return 1;
    IDirect3DVertexBuffer9_Release(vb);
    swViewTick(&sw.sight,(unsigned)frameNo);
    SwGuess *g=sw.guess=swGuess(&sw.sight,&o->id,(unsigned)(size_t)vb+a);
    if(g->dead && (unsigned)frameNo-g->dead<600) { z->invalid++; return 0; }
    if(g->dead) { g->dead=0; g->hi[0]=g->lo[0]-1; }      /* try such a mesh again every ten seconds */
    if(g->hi[0]<g->lo[0]) return -1;
    SwPlan p; memcpy(p.lo,g->lo,12); memcpy(p.hi,g->hi,12);
    float dist=sq(swDist2(&p,o->eye))*o->scale;
    if(dist>=m->outer) { z->distant++; return 0; }
    if(!swDeserves(&sw.sight,swBoxRank(o,g->lo,g->hi,dist)) && !swResident(&sw.budget,&o->id)) { z->budget++; return 0; }
    return 1;
}
static SwSlot *swFind(const SwInput *in,const SwOld *o,DWORD key,float *weight,float *rank,int probe,IDirect3DTexture9 *tex) {
    SwStat *z=sw.stats+sw.kind;
    const SwMaterial *m=swMat+sw.kind;
    /* A material break can look like an exposed geometric edge. Never
       extend the edge of a subset of a larger position/index buffer.
       Preserve ordinary stone relief on those subsets. Include the
       decision in the cache lookup even for byte-identical inputs. */
    int layered=o->program>=2;
    int lip=!layered && sw.corniceLip && m->form==SW_CORNICE &&
            m->key==0x99ec77c0u && m->normal==0xd584afbcu;
    if(lip && o->partial) { swDetail(7,o->partial,0); lip=0; }
    SwSlot *c=0,*vacant=0;
    for(int i=0;i<SW_SLOTS;i++) {
        SwSlot *s=sw.slot+i;
        if(s->input.count && s->key==key && s->plan.cornice==lip && s->plan.layered==layered &&
           s->plan.scale[0]==o->uvScale[0] && s->plan.scale[1]==o->uvScale[1] &&
           s->plan.mix[0]==o->mix[0] && s->plan.mix[1]==o->mix[1] &&
           ab(s->scale-o->scale)<.0001f && swEqualInput(&s->input,in)) { c=s; break; }
        if(!s->input.count) vacant=s;
        else if(!swCacheBusy(&sw.budget,i) && (sw.budget.enabled || frameNo-s->seen>36) &&
                (!vacant || (vacant->input.count && s->seen<vacant->seen))) vacant=s;
    }
    if(probe!=SW_SCAN && !c && !vacant && sw.mode==2) { z->busy++; swLog(8,SW_SLOTS,0); return 0; }
    SwPlan plan={0};
    if(!c) {
        /* All vertices, including unused ones. A conservative bound may
           cost a full plan, but cannot reject intersecting geometry. */
        swBox(in,plan.lo,plan.hi);
        if(swDist2(&plan,o->eye)*o->scale*o->scale>=m->outer*m->outer) { z->distant++; return 0; }
        if(!swPlan(in,&plan)) { z->invalid++; swLog(6,0,0); if(sw.guess) sw.guess->dead=(unsigned)frameNo; return 0; }
        plan.layered=layered;
        for(int j=0;j<2;j++) { plan.scale[j]=o->uvScale[j]; plan.mix[j]=o->mix[j]; }
        /* The share is linear in W. If no corner shows this layer, no
           interior point does, and a slot would be spent on a flat copy. */
        unsigned open=0;
        while(open<in->count && swCover(&plan,in->v[open].normal[3])<=0) open++;
        if(open==in->count) { z->invalid++; swDetail(23,in->count,in->faces); if(sw.guess) sw.guess->dead=(unsigned)frameNo; return 0; }
    }
    float dist=sq(swDist2(c?&c->plan:&plan,o->eye))*o->scale;
    swLog(7,(int)(dist*100),(int)(o->scale*100));
    *weight=swEase((m->outer-dist)/m->ramp);
    *rank=swBoxRank(o,c?c->plan.lo:plan.lo,c?c->plan.hi:plan.hi,dist);
    if(*weight<=0) { z->distant++; return 0; }
    if(sw.mode==1) { z->pending++; return 0; }
    /* A weak challenger cannot pass swConfirm. Do not fetch it. */
    if(probe==SW_SCAN && !swCanChallenge(&sw.budget,*rank)) { z->budget++; return 0; }
    const SwU8 *height=c?c->map:swHeight(key,tex);
    if(!height) return 0;
    if(probe==SW_SCAN){
        swConfirm(&sw.budget,&o->id,*rank);
        z->budget++; return 0;
    }
    if(!c) {
        if(!vacant) { swLog(8,SW_SLOTS,0); return 0; }
        c=vacant; swFreeSlot(c);
        if(height!=c->map) memcpy(c->map,height,sizeof(c->map));
        c->soft=swSoftRadius(in,&plan);
        if(c->soft) { swSoften(c->map,c->soft); swDetail(24,(DWORD)c->soft,(DWORD)plan.div); }
        swForgetBuild(&sw.builds,(int)(c-sw.slot));
        c->scale=o->scale; c->key=key;
        c->amplitude=m->height;
        /* Feet stay on the original plane. Keep stone floors at the 12 mm
           used for paving, so that shoes do not sink into them. */
        if(m->form==SW_STONE && swUpward(in,o->id.world+8,o->scale)>.7f && c->amplitude>.012f)
            c->amplitude=.012f;
        c->plan=plan;
        c->plan.courses=sw.courses && !layered && m->form==SW_TILES;
        if(c->plan.courses && key==0xfc1f7b74u && sw.clayReady)
            c->plan.courses=SW_CLAY_PROFILE;
        /* Higher tiles must not cost short faces their lip, see docs/roof.md. */
        if(c->plan.courses) c->plan.lip=SW_TILE_LIP/c->scale;
        c->plan.cornice=lip;
        c->plan.panels=swPanelMode(m,sw.doorSteps);
        c->plan.trim=m->form==SW_CASTLE ? 3 : m->form==SW_ORNAMENT ? 2 : m->form==SW_TRIM;
        c->lipVertices=0; c->tilts=0; c->overhang=0;
        c->input.count=in->count; c->input.faces=in->faces;
        memcpy(c->input.v,in->v,in->count*sizeof(SwVertex));
        memcpy(c->input.ix,in->ix,in->faces*6);
    }
    c->distance=dist; c->seen=frameNo; return c;
}
/* Work in bounded slices. No partial mesh is visible. */
static int swBuild(Dev *d,SwSlot *c) {
    if(c->done==(int)c->input.faces) return 1;
    int count=swBuildCount(&sw.builds,sw.budget.enabled,frameNo,&sw.lastSlice,
                           (int)(c-sw.slot),c->distance,(int)c->input.faces-c->done,c->plan.vpf);
    if(!count) return 0;
    SwWatch timing;
    timing.step=0; swMark(&timing);
    if(!c->done && ((sw.eaves && c->plan.courses) || c->plan.cornice)){
        swRimBoundaries(&c->input,c->plan.exposed);
        c->plan.overhang=&c->overhang;
    }
    if(!c->done && sw.tilt && !c->plan.layered) {
        swPrepareTilt(&c->input,&c->plan,c->grad);
        c->plan.tilts=&c->tilts;
    }
    swMark(&timing);
    if(!c->vb && (IDirect3DDevice9_CreateVertexBuffer(d,c->plan.vertices*sizeof(SwVertex),0,0,D3DPOOL_MANAGED,&c->vb,0) ||
       IDirect3DDevice9_CreateIndexBuffer(d,c->plan.indices*2,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&c->ib,0))) goto bad;
    swMark(&timing);
    SwVertex *v=0; SwU16 *ii=0;
    if(IDirect3DVertexBuffer9_Lock(c->vb,c->done*c->plan.vpf*sizeof(*v),count*c->plan.vpf*sizeof(*v),(void**)&v,0)) goto bad;
    if(IDirect3DIndexBuffer9_Lock(c->ib,c->done*c->plan.ipf*2,count*c->plan.ipf*2,(void**)&ii,0)) {
        IDirect3DVertexBuffer9_Unlock(c->vb); goto bad;
    }
    swMark(&timing);
    if(v && ii) for(int j=0;j<count;j++) c->lipVertices+=swFace(&c->input,&c->plan,c->map,c->done+j,
                                                c->amplitude/c->scale,v+j*c->plan.vpf,ii+j*c->plan.ipf);
    swMark(&timing);
    HRESULT vh=IDirect3DVertexBuffer9_Unlock(c->vb),ih=IDirect3DIndexBuffer9_Unlock(c->ib);
    if(vh || ih || !v || !ii) goto bad;
    swTimePublish(&timing,c->key,c->done,count,c->input.faces,count*c->plan.vpf,0);
    c->done+=count;
    if(c->done!=(int)c->input.faces) return 0;
    c->start=frameNo;
    swLog(10,c->plan.vertices,c->plan.indices/3);
    if(c->plan.courses && c->lipVertices>0) swLog(15,c->lipVertices,c->plan.vertices);
    if(c->overhang) swLog(c->plan.cornice?20:18,c->overhang,c->plan.vertices);
    return 1;
bad:
    swTimePublish(&timing,c->key,c->done,count,c->input.faces,count*c->plan.vpf,1);
    swLog(11,c->done,0); swFreeSlot(c); sw.error=1; return 0;
}
static int swSubmit(Dev *d,SwSlot *c,SwOld *o,float weight,HRESULT *result) {
    float pv[4],pp[4],blend[4]={weight,weight*SW_SLOPE,o->near_*(1-SW_DEPTH),SW_GRAZE*c->amplitude/c->scale};
    if(IDirect3DDevice9_GetVertexShaderConstantF(d,255,pv,1) ||
       IDirect3DDevice9_GetPixelShaderConstantF(d,220,pp,1)) return 0;
    /* Hand most of the parallax offset to the real mesh in close-ups.
       Retain cavity lighting and a small-scale residual from walls.h. */
    float rest=1-.80f*weight,par[4]={pp[0]*rest,pp[1]*rest,pp[2],pp[3]};
    int set=!IDirect3DDevice9_SetVertexDeclaration(d,sw.decl) &&
        !IDirect3DDevice9_SetStreamSource(d,0,c->vb,0,sizeof(SwVertex)) &&
        !IDirect3DDevice9_SetIndices(d,c->ib) &&
        !IDirect3DDevice9_SetVertexShader(d,sw.vs[o->program]) &&
        !IDirect3DDevice9_SetVertexShaderConstantF(d,255,blend,1) &&
        !IDirect3DDevice9_SetPixelShaderConstantF(d,220,par,1);
    HRESULT h=set?base(d,D3DPT_TRIANGLELIST,0,0,c->plan.vertices,0,c->plan.indices/3):E_FAIL;
    HRESULT back=IDirect3DDevice9_SetPixelShaderConstantF(d,220,pp,1);
    back|=IDirect3DDevice9_SetVertexShaderConstantF(d,255,pv,1);
    back|=IDirect3DDevice9_SetVertexShader(d,o->vs);
    back|=IDirect3DDevice9_SetIndices(d,o->ib);
    back|=IDirect3DDevice9_SetStreamSource(d,0,o->vb[0],o->ofs[0],o->stride[0]);
    back|=IDirect3DDevice9_SetVertexDeclaration(d,o->decl);
    if(back) { sw.error=1; swLog(13,(int)back,0); *result=back; return 1; }
    if(FAILED(h)) { sw.error=1; swLog(12,(int)h,0); return 0; }
    sw.drawn++;
    if(sw.drawn==1 || sw.drawn%1800==0) Log("STONE draw=%d candidate=%d frame=%d weight_milli=%d",
        sw.drawn,sw.attempted,frameNo,(int)(weight*1000));
    *result=h; return 1;
}
static int swDraw(Dev *d,IDirect3DTexture9 *tex,INT b,UINT mi,UINT nv,UINT s,UINT faces,DWORD key,HRESULT *result) {
    if(!sw.mode || sw.error || sw.dev!=d || !faces || faces>SW_MAXF) return 0;
    swIdle();
    SwOld o={0}; static SwInput input;
    float weight=0,rank=0; int done=0;
    int k=0;
    while(k<SW_KINDS && swMat[k].key!=key) k++;
    if(k==SW_KINDS || (sw.badMaps&(1u<<k)) || (!sw.doors && swMat[k].form==SW_DOOR) ||
       (!sw.trim && (swMat[k].form==SW_TRIM || swMat[k].form==SW_ORNAMENT ||
                     swMat[k].form==SW_CASTLE || swMat[k].form==SW_CORNICE))) return 0;
    sw.kind=k;
    SwStat *z=sw.stats+k;
    z->candidate++;
    sw.attempted++; swLog(1,(int)nv,(int)faces);
    unsigned bit=1u<<k;
    if(!(sw.seenKeys&bit)) { sw.seenKeys|=bit; Log("RELIEF candidate=%x vertices=%d faces=%d",key,(int)nv,(int)faces); }
    if(!swPass(d,&o)) { z->render++; swLog(2,0,0); goto end; }
    o.id.key=key; o.id.first=(unsigned)b+mi; o.id.start=s; o.id.nv=nv; o.id.faces=faces;
    sw.guess=0;
    int look=sw.budget.enabled ? swSight(d,&o,swMat+k,z) : 1;
    if(!look) goto end;
    if(look<0) {
        if(sw.learnFrame!=frameNo) { sw.learnFrame=frameNo; sw.learned=0; }
        if(sw.learned>=SW_PROBES || !swVS(d,&o) || !swLayers(d,&o)) { z->pending++; goto end; }
        sw.learned++;
        if(!swSource(d,&o,b,mi,nv,s,faces,&input)) { z->source++; sw.guess->dead=(unsigned)frameNo; goto end; }
        swBox(&input,sw.guess->lo,sw.guess->hi);
        if(swSight(d,&o,swMat+k,z)<=0) goto end;
        swDrop(&o);      /* the checks below take their own references */
    }
    int probe=swProbe(&sw.budget,&o.id,frameNo);
    if(probe<0) { z->budget++; goto end; }
    if(!swVS(d,&o)) { z->shader++; swLog(5,sw.error,0); goto end; }
    if(!swLayers(d,&o)) { z->render++; goto end; }
    if(!swSource(d,&o,b,mi,nv,s,faces,&input)) { z->source++; swLog(9,(int)o.stride[0],(int)o.stride[1]); goto end; }
    SwSlot *c=swFind(&input,&o,key,&weight,&rank,probe,tex);
    if(!c) goto end;
    if(!swAdmit(&sw.budget,&o.id,probe,(int)(c-sw.slot),rank)) { z->budget++; goto end; }
    swPace(k,SW_ADMITTED,0);
    if(sw.budget.reserved && probe==SW_ACTIVE &&
       (sw.budget.promoted==1 || !(sw.budget.promoted%128)))
        Log("RELIEF priority=%x frame=%d scans=%d promoted=%d",key,frameNo,
            sw.budget.scans,sw.budget.promoted);
    if(!swBuild(d,c)) { z->pending++; goto end; }
    float meshGain=swEase((frameNo-c->start)/18.f),placeGain=swGain(&sw.budget,probe);
    weight*=meshGain<placeGain?meshGain:placeGain;
    if(weight>0) done=swSubmit(d,c,&o,weight,result);
    if(done && !sw.error) {
        z->drawn++;
        swPace(k,SW_DRAW,weight);
        if(sw.lit[o.program] && c->tilts && !(sw.litKeys&bit)) {
            sw.litKeys|=bit;
            Log("RELIEF slope=%x frame=%d tilted=%d vertices=%d",key,frameNo,c->tilts,c->plan.vertices);
        }
        if(c->plan.courses && c->lipVertices>0) swLog(16,c->lipVertices,c->plan.vertices);
        if(c->overhang && weight>=(c->plan.cornice?1.f:.90f))
            swLog(c->plan.cornice?21:19,c->overhang,c->plan.vertices);
    }
    else if(sw.error) z->invalid++;
    else z->pending++;
    if(done && !sw.error && !(sw.drawnKeys&bit)) {
        sw.drawnKeys|=bit;
        if(key==SW_MOULD_KEY && sw.mouldReady)
            Log("MOULD draw=%08x frame=%d vertices=%d",key,frameNo,c->plan.vertices);
        if(c->plan.courses==SW_CLAY_PROFILE)
            Log("CLAY draw=%08x frame=%d vertices=%d",key,frameNo,c->plan.vertices);
        Log("RELIEF draw=%x faces=%d out=%d color=%d",key,(int)faces,c->plan.indices/3,o.colored);
    }
end:
    swReport(z); swDrop(&o); return done;
}
#endif
