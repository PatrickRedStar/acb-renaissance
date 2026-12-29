/* Metadata only. Call once after a successful paving submission, before
   restoring state. The caller handles rate limits. No buffer is mapped.
   fail (hex): 01 VS, 02 b15, 04 declaration, 08 draw limits, 10 VB0,
   20 required VB1, 40 IB, 80 c100, 100 c128..130. Zero is a candidate,
   not proof of index contents, blend coverage or shader compatibility. */
#ifndef RP_OBSERVE_H
#define RP_OBSERVE_H

static DWORD rpObsVS(Dev *d,UINT *bytes) {
    IDirect3DVertexShader9 *vs=0;
    DWORD hash=0,code[512];
    /* The host GetFunction macro cannot be used for a size query. */
    if(!IDirect3DDevice9_GetVertexShader(d,&vs) && vs &&
       !vs->lpVtbl->GetFunction(vs,0,bytes) && *bytes>=8 &&
       *bytes<=sizeof(code) && !(*bytes&3u)) {
        UINT size=*bytes;
        if(!vs->lpVtbl->GetFunction(vs,code,&size) && size==*bytes) {
            hash=2166136261u;
            for(UINT i=0;i<size;i++) hash=(hash^((const BYTE *)code)[i])*16777619u;
        }
    }
    if(vs) IDirect3DVertexShader9_Release(vs);
    return hash;
}

/* decl in semantic order P,N,T,UV0,AO4,C0. Each hex field encodes
   stream<<16 | D3DDECLTYPE<<8 | byte offset. Zero means absent.
   Require unique, aligned, non-overlapping attributes, no extras. */
static int rpObsDecl(Dev *d,UINT decl[6],UINT extent[2]) {
    D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1];
    IDirect3DVertexDeclaration9 *dc=0;
    UINT count=0,used[2]={0};
    int ok=!IDirect3DDevice9_GetVertexDeclaration(d,&dc) && dc &&
           !IDirect3DVertexDeclaration9_GetDeclaration(dc,0,&count) &&
           count && count<=MAXD3DDECLLENGTH+1 &&
           !IDirect3DVertexDeclaration9_GetDeclaration(dc,el,&count);
    if(dc) IDirect3DVertexDeclaration9_Release(dc);
    if(!ok || !count || count>MAXD3DDECLLENGTH+1) return 0;
    ok=count==7 && el[count-1].Stream==0xff && el[count-1].Type==D3DDECLTYPE_UNUSED;
    for(UINT i=0;i+1<count;i++) {
        UINT stream=el[i].Stream,x=el[i].Offset,t=el[i].Type,u=el[i].Usage,j=el[i].UsageIndex;
        int slot=-1;
        if(!j && u==D3DDECLUSAGE_POSITION) slot=0;
        if(!j && u==D3DDECLUSAGE_NORMAL) slot=1;
        if(!j && u==D3DDECLUSAGE_TANGENT) slot=2;
        if(!j && u==D3DDECLUSAGE_TEXCOORD) slot=3;
        if(j==4 && u==D3DDECLUSAGE_TEXCOORD) slot=4;
        if(!j && u==D3DDECLUSAGE_COLOR) slot=5;
        UINT width=slot==0?8:4;
        if(slot<0 || stream>1 || x>64-width || (x&3) || decl[slot] ||
           el[i].Method!=D3DDECLMETHOD_DEFAULT) { ok=0; continue; }
        decl[slot]=(stream<<16)|(t<<8)|x;
        if((slot<4 && stream) || (slot==0 && (x || t!=D3DDECLTYPE_SHORT4)) ||
           ((slot==1 || slot==2) && t!=D3DDECLTYPE_UBYTE4) ||
           (slot==3 && t!=D3DDECLTYPE_SHORT2N) ||
           (slot>=4 && t!=D3DDECLTYPE_D3DCOLOR && t!=D3DDECLTYPE_UBYTE4N)) ok=0;
        UINT mask=(width==8?3u:1u)<<(x/4);
        if(used[stream]&mask) ok=0;
        used[stream]|=mask;
        if(x+width>extent[stream]) extent[stream]=x+width;
    }
    for(int i=0;i<6;i++) if(!decl[i]) ok=0;
    return ok;
}

/* Coefficients in 1/10000 units. Sentinel for unreadable/non-finite data.
   Admission bounds below match blendOf, independently of rounding. */
static int rpObsFixed(int have,float x) {
    if(!have || !(x>=-1000.f && x<=1000.f)) return -99999999;
    return (int)(x*10000.f+(x<0?-.5f:.5f));
}

static void rpObserve(Dev *d,int k,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    UINT bytes=0,decl[6]={0},extent[2]={0},span=0,full=0;
    DWORD hash=rpObsVS(d,&bytes);
    UINT fail=(bytes==1832 && hash==0xeccbb5a1u)?0u:1u;
    BOOL deform=0;
    int b15=IDirect3DDevice9_GetVertexShaderConstantB(d,15,&deform,1)?-1:!!deform;
    if(b15) fail|=2;
    if(!rpObsDecl(d,decl,extent)) fail|=4;
    int valid=nv>=3 && nv<=65536 && mi<=65536-nv && b>=-(INT)mi && b<=0x7fffffff-(INT)mi;
    if(!valid || nv>2048 || !n || n>768) fail|=8;
    UINT first=(UINT)b+mi;
    D3DVERTEXBUFFER_DESC vd[2]={{0}};
    UINT stride[2]={0},freq[2]={0};
    for(UINT i=0;i<2;i++) {
        IDirect3DVertexBuffer9 *v=0;
        UINT off=0,bit=1u<<i;
        int ordinary=!IDirect3DDevice9_GetStreamSourceFreq(d,i,&freq[i]) && freq[i]==1;
        int have=!IDirect3DDevice9_GetStreamSource(d,i,&v,&off,&stride[i]) && v &&
                 !IDirect3DVertexBuffer9_GetDesc(v,&vd[i]);
        if(v) IDirect3DVertexBuffer9_Release(v);
        if(have && valid && stride[i] && off<=vd[i].Size) {
            UINT capacity=(vd[i].Size-off)/stride[i];
            if(first<=capacity && nv<=capacity-first) {
                span|=bit;
                if(!off && !first && nv*stride[i]==vd[i].Size) full|=bit;
            }
        }
        if((!i || extent[i]) && (!(span&bit) || !ordinary ||
           vd[i].Type!=D3DRTYPE_VERTEXBUFFER || vd[i].Format!=D3DFMT_VERTEXDATA ||
           vd[i].Pool!=D3DPOOL_MANAGED || (vd[i].Usage&(D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC)) ||
           stride[i]<extent[i] || stride[i]>64)) fail|=16u<<i;
    }
    IDirect3DIndexBuffer9 *ib=0;
    D3DINDEXBUFFER_DESC id={0};
    int indexed=!IDirect3DDevice9_GetIndices(d,&ib) && ib && !IDirect3DIndexBuffer9_GetDesc(ib,&id);
    if(ib) IDirect3DIndexBuffer9_Release(ib);
    UINT width=id.Format==D3DFMT_INDEX16?2:id.Format==D3DFMT_INDEX32?4:0;
    if(indexed && width && n && s<=id.Size/width && n<=(id.Size/width-s)/3) {
        span|=4;
        if(!s && n*3*width==id.Size) full|=4;
    }
    if(!(span&4) || width!=2 || id.Type!=D3DRTYPE_INDEXBUFFER || id.Pool!=D3DPOOL_MANAGED ||
       (id.Usage&(D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC))) fail|=64;
    float u[4]={0},c[12]={0};
    int uv=!IDirect3DDevice9_GetVertexShaderConstantF(d,100,u,1);
    int ps=!IDirect3DDevice9_GetPixelShaderConstantF(d,128,c,3);
    if(!uv || !(u[0]>-64 && u[0]<64 && u[1]>-64 && u[1]<64 && u[0]!=0 && u[1]!=0)) fail|=128;
    if(!ps || !(c[0]>-256 && c[0]<256 && c[1]>-256 && c[1]<256 && c[0]!=0 && c[1]!=0 &&
                c[4]>=0 && c[4]<64 && c[8]>-8 && c[8]<8)) fail|=256;
    /* v0,v1,ib: bytes,format,type,usage,pool[,stride,frequency].
       Format/type/usage/pool/frequency and masks are hex. span/full bits
       1,2,4 denote VB0,VB1,IB respectively. One write for both lines. */
    Log("PAVEMESH family=%d frame=%d nv=%u faces=%u vs=%08x bytes=%u b15=%d fail=%x "
        "decl=%x,%x,%x,%x,%x,%x uv=%d,%d mix=%d,%d,%d,%d\n"
        "PAVEBUF family=%d frame=%d v0=%u,%x,%x,%x,%x,%u,%x v1=%u,%x,%x,%x,%x,%u,%x "
        "ib=%u,%x,%x,%x,%x span=%x full=%x",
        k,frameNo,nv,n,hash,bytes,b15,fail,decl[0],decl[1],decl[2],decl[3],decl[4],decl[5],
        rpObsFixed(uv,u[0]),rpObsFixed(uv,u[1]),rpObsFixed(ps,c[0]),rpObsFixed(ps,c[1]),
        rpObsFixed(ps,c[4]),rpObsFixed(ps,c[8]),k,frameNo,
        vd[0].Size,vd[0].Format,vd[0].Type,vd[0].Usage,vd[0].Pool,stride[0],freq[0],
        vd[1].Size,vd[1].Format,vd[1].Type,vd[1].Usage,vd[1].Pool,stride[1],freq[1],
        id.Size,id.Format,id.Type,id.Usage,id.Pool,span,full);
}
#endif
