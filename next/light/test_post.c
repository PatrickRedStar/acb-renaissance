/* Fault injection. The caller in post_fixture.inc is extracted from the
   actual transformed AO code for both supported releases. */
#include <assert.h>
#include <stdio.h>
typedef int Dev,HRESULT,IDirect3DStateBlock9,IDirect3DSurface9,IDirect3DBaseTexture9;
enum {aZ,aAs,aCs,D3DRS_POINTSIZE,D3DTEXF_NONE};
static int scene,depthObject,tex,ambient,color,rt,ds,block,srcObject;
static int *aoRT=&scene,*aoDS=&depthObject;
static struct { int *r[3]; } obj={{&tex,&ambient,&color}},*aoR=&obj;
static int frameNo,aoZf,busy,fail,calls,logs[14],lit,temporal,clarified;
static int check(int step) {
    calls |= 1<<step;
    return fail==step ? -1:0;
}
static void logged(int step,int frame){
    assert(step>=1 && step<=13 && frame==frameNo);
    ++logs[step];
}
#define FAILED(hr) ((hr)<0)
#define Log(fmt,step,frame) logged(step,frame)
#define IDirect3DDevice9_SetRenderTarget(d,s,t) check((t)==&scene?1:(t)==&ambient?6:15)
#define IDirect3DDevice9_SetDepthStencilSurface(d,t) check((t)==&depthObject?2:(t)==&ds?16:7)
#define IDirect3DDevice9_SetTexture(d,s,t) check((t)==&tex?3:17+(s))
#define IDirect3DDevice9_SetRenderState(d,s,x) check((x)==0x3F800000?5:4)
#define baseSR(d,s,u,t,v,f) check((t)==&color && (s)==&srcObject ? 8:19)
#define IDirect3DStateBlock9_Apply(sb) check((sb)==&block?13:19)
#define light(d,dst,format,error) do { assert(busy==1 && aoZf==frameNo); lit++; \
    if(fail>=9 && fail<=12) *(error)=fail; } while(0)
#define taa(d,dst) (++temporal)
#define clar(d,dst) (++clarified)
#include "post_state.h"
static void simulate(Dev *d, IDirect3DSurface9 *dst){
    IDirect3DSurface9 *rt0=&rt, *ds0=&ds;
    IDirect3DStateBlock9 *sb=&block;
    #include "post_fixture.inc"
}
static void run(int fault){
    fail=fault;
    lit=temporal=clarified=calls=0;
    frameNo++; aoZf=frameNo-1; busy=42;
    simulate(NULL,&srcObject);
    assert(busy==42);
    assert(aoZf==(fault?-99:frameNo));
    assert(lit==(!fault || fault>8));
    assert(temporal==clarified && temporal==(!fault || fault==13));
    for(int i=1;i<=8;i++)
        assert(!!(calls & (1<<i))==(!fault || i<=fault || (fault==4 && i==5)));
    for(int i=15;i<=18;i++) assert(calls & (1<<i));
    assert(calls & (1<<13));
    assert(!(calls & (1<<19)));
}
int main(void){
    run(0);
    for(int i=1;i<=13;i++){
        run(i); run(i);
        assert(logs[i]==1);
        run(0);
    }
    puts("Post: 13 fault stages, restoration, one-shot reporting and recovery OK.");
}
