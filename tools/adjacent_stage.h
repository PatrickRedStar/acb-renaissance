/* The reader publishes at most three complete HD01 payloads via rd.
   Borrow one SYSTEMMEM object only for the already published successor.
   Never store the DEFAULT destination, wait for a read or pin an idle pool.
   All transitions run under cs. The slot cannot wrap until up advances. */
static struct {
    IDirect3DDevice9 *device;
    IDirect3DTexture9 *src;
    int slot;
    DWORD w,y,fmt,levels,bytes;
} adj;
static int adjOff, adjDevices;
/* Identity only. A lost secondary device must never stall its neighbour. */
static IDirect3DDevice9 * volatile adjLost;

static void adjClear(void) {
    IDirect3DTexture9 *s=adj.src;
    adj.src=0;
    if (s) { OT.Release(s); }
}
static void adjForget(const Ent *e) {
    if (adj.src && Q[adj.slot].e==e) adjClear();
}
static void adjDevice(int disabled) {
    adjClear();
    /* The upstream queue has no device ID. Do not retain resources in
       multi-device clients, including when a COM address is recycled. */
    adjOff=disabled || adjDevices;
    adjDevices=1;
    adjLost=0;
}
static void adjPause(IDirect3DDevice9 *d,int lost) {
    adjClear();
    if (lost) adjLost=d;
}
static int adjShape(int i,DWORD w,DWORD y,DWORD fmt,DWORD m,DWORD bytes) {
    const DWORD *h=(const DWORD *)Q[i].buf;
    return h && Q[i].n==bytes && bytes>=20 && h[0]==0x31304448 &&
           h[1]==w && h[2]==y && h[3]==fmt && h[4]==m;
}
static IDirect3DTexture9 *adjTake(IDirect3DDevice9 *d,int i,int live) {
    if (!adj.src) return 0;
    if (adj.device!=d || adj.slot!=i || !live || adjLost==d || adjOff ||
        !adjShape(i,adj.w,adj.y,adj.fmt,adj.levels,adj.bytes)) {
        adjClear();
        return 0;
    }
    IDirect3DTexture9 *s=adj.src;
    adj.src=0;
    return s;
}
static int adjGive(IDirect3DDevice9 *d,IDirect3DTexture9 *s,
                   DWORD w,DWORD y,DWORD fmt,DWORD m,DWORD bytes) {
    /* Exactly four measured shapes, including all mips. The HD01 reader
       already checks the byte count for every level before publication. */
    if (!s || adj.src || adjOff || adjLost==d || rpMode!=RP_ON || fmt!=D3DFMT_DXT5 ||
        (w!=2048 && w!=4096) || (y!=2048 && y!=4096) ||
        m!=((w==2048 && y==2048)?12u:13u) || bytes>22369668u || rd-up<2)
        return 0;
    int i=(up+1)&4095;
    if (!adjShape(i,w,y,fmt,m,bytes)) return 0;
    const Ent *e=Q[i].e;
    if (!e || e->st!=1 || e->pending!=(DWORD)i+1 ||
        e->tex!=Q[i].tex || e->key!=Q[i].key) return 0;
    adj.device=d; adj.slot=i; adj.w=w; adj.y=y; adj.fmt=fmt;
    adj.levels=m; adj.bytes=bytes; adj.src=s;
    return 1;
}

/* rpHeader validated the source. Never publish a partial mip. A full
   writable level-zero LockRect marks the texture dirty again. */
static int adjCopy(D3DLOCKED_RECT q,const BYTE *p,DWORD width,DWORD rows,int reused) {
    if (!q.pBits || q.Pitch<=0 || (DWORD)q.Pitch<width || !width || (width&3) ||
        !rows || (DWORD)q.Pitch>0xffffffffu/rows) return 0;
    if (reused && (DWORD)q.Pitch==width) {
        __movsd((DWORD *)q.pBits,(const DWORD *)p,width*rows/4);
    } else {
        for (DWORD row=0; row<rows; row++)
            __movsd((DWORD *)((BYTE *)q.pBits+row*q.Pitch),
                    (const DWORD *)(p+row*width),width/4);
    }
    return 1;
}
