/* ACB Watch 9. x86, single game render thread, shared file, bounded rings.
 * Only metadata in the normal path. Never wait for a GPU timestamp.
 * Row N is valid when BOTH endpoint words equal N. See trace9.py. */
#define NF9 4096u
#define ND9 262144u
#define NM9 65536u
#define NP9 2048u
#define MAGIC9 0x39574241u
typedef struct {
    DWORD h[1024], f[NF9][64], d[ND9][8], m[NM9][32], p[NP9][32];
} Trace9;
static Trace9 *tw;
static void (WINAPI *stamp9)(LPFILETIME)=GetSystemTimeAsFileTime;
static Dev *td;
static DWORD tid, Fi[64], Mi[32], lastReturn, seq9, pixseq, fr9=1, C9[16], picked;
static DWORD shot[128][32], shotId[128];
static LONG foreign;
static char module9[64];
static int matDirty=1, mode9=1;
static DWORD frameStart9,drawEnd9;
static DWORD qpc(void){ LARGE_INTEGER v; QueryPerformanceCounter(&v); return v.LowPart; }
static int mine(void) { return tw && GetCurrentThreadId()==tid; }
static DWORD tstart(void){ return mine()? qpc() : 0; }
static void charge(int pos,DWORD start) { if(start) Fi[pos]+=qpc()-start; }
static void publish(DWORD *dst,const DWORD *src,int n,DWORD tag){
    InterlockedExchange((volatile LONG *)dst,0);
    memcpy(dst+1,src+1,(n-2)*4);
    dst[n-1]=tag;
    InterlockedExchange((volatile LONG *)dst,(LONG)tag);
}
static struct { void *p; DWORD h; } hashes[32768];
static DWORD shHash(void *obj,DWORD set) {
    if (!obj) return 0;
    DWORD i=((DWORD)obj>>4)*2654435761u >> 17;
    for(int k=0;k<64;k++,i=(i+1)&32767){
        if(!hashes[i].p || hashes[i].p==obj){
            if(set){hashes[i].p=obj;hashes[i].h=set;}
            return hashes[i].h;
        }
    }
    if(set) {hashes[i].p=obj; hashes[i].h=set;}
    return 0;
}
static void shaderTime(void *obj,DWORD hash,int ps,DWORD start){
    if(!start) return;
    if(obj)shHash(obj,hash);
    DWORD cost=qpc()-start;
    Fi[8+ps]+=cost; Fi[20+ps]++;
    int ix=ps?30:32;
    if(cost>Fi[ix+1]) { Fi[ix]=hash; Fi[ix+1]=cost; }
}
static void unlockTime(DWORD start,DWORD key){
    if(!start)return;
    DWORD cost=qpc()-start;
    Fi[11]+=cost; Fi[23]++;
    if(cost>Fi[35]) {Fi[34]=key; Fi[35]=cost;}
}
static void markTex(DWORD slot,void *obj){
    if(slot>=16)return;
    DWORD bit=1u<<slot, id=(DWORD)obj,hd=Mi[9]&~bit,crcMask=Mi[10]&~bit;
    Ent *e=obj?find(obj,0):0;
    if(e && e->key && e->st>=1 && e->st<=3){ id=e->key; hd|=bit; }
    else if(e && e->content){ id=e->content; crcMask|=bit; }
    if(Mi[11+slot]!=id || Mi[9]!=hd || Mi[10]!=crcMask){
        Mi[11+slot]=id; Mi[9]=hd; Mi[10]=crcMask; matDirty=1;
    }
}
static void markShader(void *obj,int ps){
    DWORD hash=shHash(obj,0);
    if(Mi[27+ps]!=(DWORD)obj || Mi[1+ps]!=hash){
        Mi[27+ps]=(DWORD)obj; Mi[1+ps]=hash; matDirty=1;
    }
}
static void markRT(IDirect3DSurface9 *rt){
    D3DSURFACE_DESC s={0};
    Mi[3]=(DWORD)rt; Mi[29]=0;
    if(rt){
        IDirect3DSurface9_GetDesc(rt,&s);
        static const GUID texiid={0x85c31227,0x3de5,0x4f00,{0x9b,0x3a,0xf1,0x1a,0xc3,0x8c,0x18,0xb5}};
        IDirect3DTexture9 *obj=0;
        if(!IDirect3DSurface9_GetContainer(rt,&texiid,(void **)&obj) && obj){
            Mi[29]=(DWORD)obj; IDirect3DTexture9_Release(obj);
        }
    }
    Mi[5]=s.Width;Mi[6]=s.Height;Mi[7]=s.Format;matDirty=1;
}
static HRESULT WINAPI TrackVS(Dev*d,IDirect3DVertexShader9 *s) {
    HRESULT r=O.SetVertexShader((void*)d,s);
    if(SUCCEEDED(r)&&td==d&&mine())markShader(s,0);
    return r;
}
static HRESULT WINAPI TrackPS(Dev*d,IDirect3DPixelShader9 *s) {
    HRESULT r=O.SetPixelShader((void*)d,s);
    if(SUCCEEDED(r)&&td==d&&mine())markShader(s,1);
    return r;
}
/* Read from the actual DXVK vtable, bypassing the plugin's virtual shader state.
 * All references returned by getters live only until the end of this function. */
static void actual(Dev*d){
    IDirect3DPixelShader9 *p=0; IDirect3DVertexShader9 *v=0;
    IDirect3DSurface9 *s=0;
    O.GetVertexShader((void*)d,&v);O.GetPixelShader((void*)d,&p);
    markShader(v,0);markShader(p,1);
    if(v)IDirect3DVertexShader9_Release(v);
    if(p)IDirect3DPixelShader9_Release(p);
    for(DWORD i=0;i<16;++i){
        IDirect3DBaseTexture9 *t=0;
        O.GetTexture((void*)d,i,&t);markTex(i,t);
        if(t)IDirect3DBaseTexture9_Release(t);
    }
    O.GetRenderTarget((void*)d,0,&s);markRT(s);
    if(s)IDirect3DSurface9_Release(s);
    s=0; O.GetDepthStencilSurface((void*)d,&s); Mi[4]=(DWORD)s;
    if(s)IDirect3DSurface9_Release(s);
    DWORD z=0,write=0,blend=0,alpha=0,mask=0;
    O.GetRenderState((void*)d,D3DRS_ZFUNC,&z);O.GetRenderState((void*)d,D3DRS_ZWRITEENABLE,&write);
    O.GetRenderState((void*)d,D3DRS_ALPHABLENDENABLE,&blend);O.GetRenderState((void*)d,D3DRS_ALPHATESTENABLE,&alpha);
    O.GetRenderState((void*)d,D3DRS_COLORWRITEENABLE,&mask);
    Mi[30]=(z&15)|((write&1)<<4)|((blend&1)<<5)|((alpha&1)<<6)|((mask&15)<<8);
    matDirty=1;
}
static DWORD material(int deep){
    DWORD flags=(deep?1:0)|(inSh?2:0)|(((Mi[27]&&!Mi[1])||(Mi[28]&&!Mi[2]))?4:0);
    if(!deep && Mi[30]){ Mi[30]=0;matDirty=1; }
    if(!matDirty&&Mi[8]==flags)return Mi[0];
    Mi[8]=flags;
    DWORD h=2166136261u;
    for(int i=1;i<31;i++)h=(h^Mi[i])*16777619u;
    h^=h>>16;
    if(!h)h=1;
    /* Eight choices in the table keep almost all materials resident even
       when the low 16 bits collide. A stale key is rejected by the reader. */
    DWORD *dest=0,base=h;
    for(int attempt=0;attempt<8;attempt++){
        dest=tw->m[h&65535];
        if(!dest[0]){publish(dest,Mi,32,h);break;}
        if(dest[0]==h){
            int equal=1;
            for(int i=1;i<31;i++)if(dest[i]!=Mi[i]){equal=0;break;}
            if(equal)break;
        }
        if(attempt==7){
            h=base;dest=tw->m[base&65535];
            if(dest[0]==h){Mi[0]=0;matDirty=1;return 0;}
            tw->h[10]++;
            publish(dest,Mi,32,h);
        }else{h+=0x9e3779b9u;if(!h)h=1;}
    }
    matDirty=0;
    return Mi[0]=h;
}

/* Timestamp queries bracket the first through last draw submission of a
   frame. Driver queueing and idle time are included. Never D3DGETDATA_FLUSH. */
typedef struct { IDirect3DQuery9 *q[4]; DWORD frame; int open; } Gpu9;
static Gpu9 g9[12];
static int gpuOff;
static void gpuRelease(void){
    for(int i=0;i<12;i++){
        for(int j=0;j<4;j++) if(g9[i].q[j]) IDirect3DQuery9_Release(g9[i].q[j]);
    }
    memset(g9,0,sizeof g9);
}
static void gpuOpen(Dev*d){
    if(gpuOff)return;
    Gpu9 *q=&g9[fr9%12]; if(q->frame || q->open)return;
    static const D3DQUERYTYPE ty[]={D3DQUERYTYPE_TIMESTAMPDISJOINT,D3DQUERYTYPE_TIMESTAMPFREQ,D3DQUERYTYPE_TIMESTAMP,D3DQUERYTYPE_TIMESTAMP};
    for(int i=0;i<4;i++)if(!q->q[i] && (FAILED(O.CreateQuery((void*)d,ty[i],&q->q[i]))||!q->q[i])){
        gpuOff=1;gpuRelease();return;
    }
    if(FAILED(IDirect3DQuery9_Issue(q->q[0],D3DISSUE_BEGIN))){gpuOff=2;gpuRelease();return;}
    q->open=1;
    if(FAILED(IDirect3DQuery9_Issue(q->q[1],D3DISSUE_END))||FAILED(IDirect3DQuery9_Issue(q->q[2],D3DISSUE_END))){
        IDirect3DQuery9_Issue(q->q[0],D3DISSUE_END);gpuOff=3;gpuRelease();
    }
}
static void gpuEnd(void){
    Gpu9 *q=&g9[fr9%12];
    if(!q->open)return;
    HRESULT r=IDirect3DQuery9_Issue(q->q[3],D3DISSUE_END);
    HRESULT s=IDirect3DQuery9_Issue(q->q[0],D3DISSUE_END);
    q->open=0;
    if(FAILED(r)||FAILED(s)){gpuOff=4;gpuRelease();return;}
    q->frame=fr9;
}
static void gpuPoll(void){
    if(gpuOff)return;
    for(int i=0;i<12;i++){
        Gpu9 *q=&g9[i];
        if(!q->frame || fr9-q->frame<3)continue;
        BOOL dis=TRUE;LARGE_INTEGER freq={0},a={0},b={0};
        HRESULT r=IDirect3DQuery9_GetData(q->q[3],&b,8,0);
        if(!r)r=IDirect3DQuery9_GetData(q->q[2],&a,8,0);
        if(!r)r=IDirect3DQuery9_GetData(q->q[1],&freq,8,0);
        if(!r)r=IDirect3DQuery9_GetData(q->q[0],&dis,4,0);
        if(r==S_FALSE && fr9-q->frame<60)continue;
        DWORD *f=tw->f[q->frame&4095];
        if(!r && !dis && freq.QuadPart>0 && b.QuadPart>a.QuadPart && f[0]==q->frame){
            double us=(double)(b.QuadPart-a.QuadPart)*1000000.0/(double)freq.QuadPart;
            if(us>=1 && us<20000000){ f[28]=(DWORD)us;InterlockedExchange((LONG*)&f[29],(LONG)q->frame); }
        }
        q->frame=0;
    }
}
static void px_result(DWORD fid,DWORD drawId,DWORD rt,DWORD w,DWORD h,DWORD fmt,DWORD status,DWORD changed,DWORD delta,DWORD before,DWORD after,DWORD x,DWORD y){
    DWORD p[32]={0, C9[1],fid,drawId,rt,w,h,fmt,status,changed,delta,before,after,x,y};
    for(DWORD i=0;i<picked;++i)if(shotId[i]==drawId){
        DWORD *m=shot[i];
        p[15]=m[0];p[16]=m[1];p[17]=m[2];p[18]=m[9];p[19]=m[10];
        for(int j=0;j<8;j++)p[20+j]=m[11+j];
        break;
    }
    ++pixseq;publish(tw->p[pixseq&2047],p,32,pixseq);tw->h[6]=pixseq;
}
#include "pixels.h"

static void cmd9(void){
    if(C9[2]||fr9%6)return;
    char path9[MAX_PATH+16];path(path9,"acbw.req");
    if(GetFileAttributesA(path9)==INVALID_FILE_ATTRIBUTES)return;
    HANDLE h=CreateFileA(path9,GENERIC_READ,0,0,OPEN_EXISTING,0,0);
    if(h==INVALID_HANDLE_VALUE)return;
    DWORD b[16],n9=0;
    if(GetFileSize(h,0)==sizeof b)ReadFile(h,b,sizeof b,&n9,0);
    CloseHandle(h);
    if(n9!=sizeof b || b[0]!=0x39505241u || !b[1] || !b[2] || b[2]>8 || !b[6] || !b[7] || b[7]>128 || b[12]>1 || b[13]>128)return;
    if(!DeleteFileA(path9))return;
    memcpy(C9,b,sizeof b);tw->h[7]=b[1];tw->h[8]=b[2];
}
static void start9(void){
    frameStart9=qpc();drawEnd9=0;
    memset(Fi,0,sizeof Fi);Fi[14]=seq9+1;picked=0;
    if(C9[2]){
        Fi[24]=C9[1];Fi[26]|=8;
        if(C9[12])pix_begin(td,fr9,C9[8],C9[9],C9[10],C9[7]);
    }
}
static void finish9(void){
    if(!C9[2])return;
    DWORD a=qpc();
    if(C9[12])pix_end(td);
    Fi[25]+=qpc()-a;
    --C9[2];C9[6]+=C9[13];tw->h[8]=C9[2];
}
typedef struct { DWORD start,mat,n,kind; int px; } Draw9;
static Draw9 enter9(Dev*d, DWORD kind,DWORD pt,DWORD n){
    Draw9 a={0};
    if(!tw||d!=td)return a;
    if(!mine()){InterlockedIncrement(&foreign);return a;}
    DWORD ord=Fi[15]+1;
    DWORD boundary=qpc();
    if(ord==1){Fi[57]=boundary-frameStart9;gpuOpen(d);}
    else if(drawEnd9 && boundary-drawEnd9>Fi[58]){Fi[58]=boundary-drawEnd9;Fi[59]=ord;}
    int deep=C9[2] && picked<C9[7] && ord>=C9[6];
    if(deep){
        DWORD p=qpc();
        actual(d);
        DWORD m=material(1);
        int match=(!C9[3]||C9[3]==Mi[2]) && (!C9[4]||C9[4]==Mi[1]) && (!C9[11]||C9[11]==Mi[3]) && (!C9[10]||C9[10]==Mi[7]);
        if(match && C9[5]){
            match=0;
            for(int j=0;j<16;j++)if(C9[5]==Mi[11+j])match=1;
        }
        if(match){
            shotId[picked]=ord;
            memcpy(shot[picked++],Mi,sizeof Mi);
            if(C9[12]){ pix_before(d,ord);a.px=1; }
        }
        a.mat=m;
        Fi[25]+=qpc()-p;
    } else a.mat=material(0);
    a.n=n;a.kind=kind|(pt<<8);a.start=qpc();
    return a;
}
static HRESULT leave9(Draw9 a,HRESULT r,Dev*d){
    if(!a.start)return r;
    drawEnd9=qpc();DWORD dur=drawEnd9-a.start;
    if(a.px){DWORD p=qpc();pix_after(d);Fi[25]+=qpc()-p;}
    ++seq9;
    DWORD row[]={0,fr9,a.mat,dur,a.n,a.kind,(DWORD)r,0};
    publish(tw->d[seq9&(ND9-1)],row,8,seq9);
    Fi[15]++;Fi[12]+=dur;
    if(dur>Fi[16]){Fi[16]=dur;Fi[17]=seq9;}
    return r;
}
static void reset9(Dev*d){
    if(!tw||td!=d)return;
    pix_reset();gpuEnd();gpuRelease();
    memset(Mi,0,sizeof Mi);matDirty=1;
    C9[2]=0;tw->h[8]=0;
    tw->h[9]++;Fi[26]|=2;
}
static void markPlug(const char*n){
    if(!mine())return;
    memset(module9,0,sizeof module9);
    for(int i=0;i<60&&n[i];i++)module9[i]=n[i];
    Fi[26]|=4;
}
static void end9(Dev*d,DWORD ret,FILETIME utc,HRESULT r){
    Fi[1]=utc.dwLowDateTime;Fi[2]=utc.dwHighDateTime;
    Fi[3]=lastReturn?ret-lastReturn:0;lastReturn=ret;
    Fi[19]=qt-up;Fi[27]=(DWORD)r;Fi[37]=nhd;
    Fi[38]=(DWORD)InterlockedExchange(&foreign,0);
    if(Fi[38])Fi[26]|=16;
    Fi[56]=gpuOff;
    gpuPoll();
    publish(tw->f[fr9&4095],Fi,64,fr9);
    tw->h[5]=seq9;InterlockedExchange((LONG*)&tw->h[4],(LONG)fr9);
    fr9++;cmd9();start9();
}
static void init9(Dev *d){
    if(tw)return;
    char p[MAX_PATH+32];
    path(p,"acbw.off");
    if(GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES)return;
    path(p,"acbw.nogpu");
    if(GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES)gpuOff=9;
    LARGE_INTEGER hz,stamp;
    if(!QueryPerformanceFrequency(&hz)||hz.HighPart||!hz.LowPart)return;
    QueryPerformanceCounter(&stamp);
    path(p,"acbw.bin");
    HANDLE f=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE){L("ACBW open failed %x",GetLastError());return;}
    DWORD size=GetFileSize(f,0);
    if(size){
        DWORD b[2],nr=0;
        if(size!=sizeof(Trace9) || !ReadFile(f,b,8,&nr,0)||nr!=8||b[0]!=MAGIC9||b[1]!=1){CloseHandle(f);L("ACBW invalid existing file");return;}
    }
    HANDLE mapping=CreateFileMappingA(f,0,PAGE_READWRITE,0,sizeof(Trace9),0);CloseHandle(f);
    if(!mapping){L("ACBW mapping failed");return;}
    Trace9 *m=MapViewOfFile(mapping,FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(Trace9));CloseHandle(mapping);
    if(!m){L("ACBW view failed");return;}
    InterlockedExchange((LONG*)&m->h[0],0);
    memset(m,0,sizeof *m);
    m->h[1]=1;
    m->h[2]=(stamp.LowPart^GetCurrentProcessId()^GetTickCount())|1;
    m->h[3]=hz.LowPart;
    m->h[11]=GetCurrentProcessId();m->h[13]=mode9;
    HMODULE kernel=GetModuleHandleA("kernel32.dll");
    FARPROC precise=kernel?GetProcAddress(kernel,"GetSystemTimePreciseAsFileTime"):0;
    if(precise)stamp9=(void*)precise;
    tid=GetCurrentThreadId();td=d;tw=m;
    actual(d);start9();
    InterlockedExchange((LONG*)&m->h[0],MAGIC9);
    L("ACBW v1 run %x bytes %u qpc %u",m->h[2],sizeof *m,hz.LowPart);
}
