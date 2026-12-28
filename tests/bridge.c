/* This file is appended ONLY to a disposable copy of blades.c for lab tests.
   No vtable hooks, no game executable. Use the actual wall() path. */
int TestStoneWall(Dev *device, int fr, UINT count, UINT faces,
                                     void (*logger)(const char*,...)) {
    if(fr==1) {
        Log=logger;
        InitializeCriticalSection(&hlL); InitializeCriticalSection(&suL);
        base=device->lpVtbl->DrawIndexedPrimitive;
        wallInit(device);
        swTimeInit(1); /* Synthetic device. No ACBW, no inferred global frame. */
    }
    static const struct { UINT faces,bit; DWORD pair[4]; } material[]={
        {28, 2,{0x37b3f468,0x0ee03349,0,0}},
        {216,1,{0xc3e1033c,0xfc1f7b74,0,0}},
        {238,4,{0xf56101c5,0x8cf6cf8c,0,0}},
        {54, 8,{0x600bb116,0x4ca101b6,0,0}},
        {76,64,{0xd8486d16,0x9f798707,0,0}},
        {160,128,{0x6bd034a2,0x8e294ee9,0,0}},
        {336,256,{0xaa5cbaed,0x0567e7f1,0,0}},
        {88,512,{0xde07949b,0xb1ac1478,0,0}},
        {42,1024,{0x54413647,0x3d35fdda,0,0}},
        {84,2048,{0x46be990d,0x56fe7441,0,0}},
        {112,4096,{0x18164e9f,0x8737c7d1,0,0}},
        {270,8192,{0xd584afbc,0x99ec77c0,0,0}},
        {64,16384,{0x2adde00a,0x0c66edee,0,0}},
        {555,32768,{0xa6ad4fdb,0x5df42f6c,0,0}},
        {152,65536,{0xa1afe833,0xc28cbda0,0,0}},
        {126,65536,{0xa1afe833,0xc28cbda0,0,0}},
        {22,32,{0x678e2727,0xf1349b86,0,0}},
        {236,16,{0xc0998276,0xa9ad9535,0,0}}
    };
    UINT m=0, len=sizeof material/sizeof *material;
    while(m<len && material[m].faces!=faces) ++m;
    if(m==len) return -1;
    frameNo=1000+fr;
    unsigned before=sw.drawn;
    HRESULT result=E_FAIL;
    int did=wall(device,material[m].pair,D3DPT_TRIANGLELIST,0,0,count,0,faces,&result);
    if((did && FAILED(result)) || sw.error) return -1;
    int x=sw.drawn!=before ? 2:did;
    if(fr==80) {
        int passed=sw.drawnKeys==material[m].bit && sw.litKeys==material[m].bit;
        if(faces==216) {
            int formed=0;
            for(int i=0;i<SW_SLOTS;i++) {
                SwSlot *s=sw.slot+i;
                if(s->key==0xfc1f7b74u && s->plan.courses==SW_CLAY_PROFILE && s->done==216) {
                    unsigned diff=0;
                    for(unsigned j=0;j<sizeof s->map;j++) diff|=s->map[j]^sw.clayMap[j];
                    formed+=!diff;
                }
            }
            passed=passed && (sw.logged&0xd8000)==0xd8000 && formed && sw.clayReady
                   && swHeight(0xfc1f7b74u,NULL)==sw.clayMap;
        } else if(sw.clayReady) passed=0;
        swRelease();
        if(!passed || sw.clayReady) return -1;
    }
    return x;
}
