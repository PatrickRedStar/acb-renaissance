/* Synchronous square HD01 support maps only. Keep the existing managed texture
   path and logging. Leave asynchronous diffuse/normal overlays to the proxy. */
#include "material_time.h"
static IDirect3DTexture9 *load(Dev *d, const char *q) {
    char p[MAX_PATH+32];
    int i=0;
    IDirect3DTexture9 *t=0;
    while(dir[i]) { p[i]=dir[i]; i++; }
    while((p[i++]=*q++)) {}
    MrWatch watch;
    mrStart(&watch,p);
    DWORD failure=2, unlockError=0;
    HANDLE f=CreateFileA(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    if(f==INVALID_HANDLE_VALUE){
        mrStep(&watch,MR_SETUP);
        Log("нет карты высоты %s",p);
        mrStep(&watch,MR_LOG);
        mrEnd(&watch,0,1);
        return 0;
    }
    DWORD z=GetFileSize(f,0),g=0,w=0,m=0,B=0,l8=0;
    BYTE *b=z>20 && z<(1u<<28) ? HeapAlloc(GetProcessHeap(),0,z):0;
    mrStep(&watch,MR_SETUP);
    if(b) {
        if(!ReadFile(f,b,z,&g,0)) g=0;
        mrStep(&watch,MR_READ);
    }
    CloseHandle(f);
    if(b && g==z) failure=3;
    HRESULT r=E_FAIL;
    DWORD *h=(DWORD*)b,y=20;
    if(b && g==z && h[0]==0x31304448 && h[1]==h[2]){
        w=h[1];m=h[4];l8=h[3]==D3DFMT_L8;
        B=l8?1:h[3]==D3DFMT_DXT1?8:h[3]==D3DFMT_DXT5 || h[3]==D3DFMT_DXT3?16:0;
    }
    if(B && w && w<=16384 && !(w&(w-1)) && m && m<16 && (w>>(m-1))){
        failure=4;
        mrStep(&watch,MR_COUNT);
        r=IDirect3DDevice9_CreateTexture(d,w,w,m,0,h[3],D3DPOOL_MANAGED,&t,0);
        mrStep(&watch,MR_CREATE);
        if(!r) failure=5;
    }
    for(DWORD l=0;!r && l<m;l++){
        D3DLOCKED_RECT k;
        DWORD x=l8?w>>l:((w>>l)+3)/4;
        if(x*x*B>z-y){r=E_FAIL;break;}
        mrStep(&watch,MR_COUNT);
        r=IDirect3DTexture9_LockRect(t,l,&k,0,0);
        mrStep(&watch,MR_LOCK);
        if(r) break;
        if(k.Pitch<0 || (DWORD)k.Pitch<x*B) r=E_FAIL;
        else for(DWORD j=0;j<x;j++,y+=x*B) memcpy((BYTE*)k.pBits+j*k.Pitch,b+y,x*B);
        mrStep(&watch,MR_COPY);
        if(IDirect3DTexture9_UnlockRect(t,l)) unlockError=5;
        mrStep(&watch,MR_UNLOCK);
    }
    if(b) HeapFree(GetProcessHeap(),0,b);
    if(r && t){IDirect3DTexture9_Release(t);t=0;}
    mrStep(&watch,MR_COUNT);
    Log("карта высоты %s: %x",i>=16?p+i-16:p,r);
    mrStep(&watch,MR_LOG);
    mrEnd(&watch,g,r?failure:unlockError);
    return t;
}
