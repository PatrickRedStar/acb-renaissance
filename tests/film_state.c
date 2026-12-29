/* Include the actual generated draw block and inject single D3D9 failures. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef unsigned UINT;
typedef uint32_t DWORD;
typedef int HRESULT;
typedef struct {int index;} IDirect3DPixelShader9;
typedef struct {float constants[7][4]; IDirect3DPixelShader9 *shader;} Dev;
#define E_FAIL (-1)
#define SUCCEEDED(x) ((x)>=0)
#define FAILED(x) ((x)<0)
#define DROP(x) do { if(x) {assert((x)==&variant);++releases;} } while(0)
enum { GOOD,DISABLED,WARM,CREATE,GET,SET_CONSTANTS,SET_SHADER,SET_BOTH,
       DRAW,RESTORE_SHADER,RESTORE_CONSTANTS,NO_FACES,OVERFLOW,UNTRACKED,OTHER_WATER };
static IDirect3DPixelShader9 incoming={1},regularPS={2},variant={3};
static IDirect3DPixelShader9 *wtPS[4]={NULL,&regularPS,&regularPS,&regularPS};
static int frameNo=55,mode,draws,creates,releases,writes,applied,original,failed;
static float initial[7][4],live[7][4];
static void Log(const char *fmt,...) {
    if(strstr(fmt,"FILM failed="))++failed;
    else if(strstr(fmt,"FILM draw="))++applied;
    else if(strstr(fmt,"POOL draw="))++original;
    else abort();
}
static DWORD GetEnvironmentVariableA(const char *key,char *dst,unsigned capacity){
    assert(!strcmp(key,"ACB_FILM") && capacity>=2);
    dst[0]=mode==DISABLED?'0':'1';dst[1]=0;
    return 1;
}
static int ripe(void *p){assert(p==&variant);return mode!=WARM;}
static HRESULT IDirect3DDevice9_CreatePixelShader(Dev *d,const DWORD *code,IDirect3DPixelShader9 **result){
    assert(d && code[0]==0xffff0300u);
    ++creates;
    if(mode==CREATE)return E_FAIL;
    *result=&variant;
    return 0;
}
static HRESULT IDirect3DDevice9_GetPixelShaderConstantF(Dev *d,UINT offset,float *p,UINT n){
    assert(offset==190 && n==7);
    if(mode==GET)return E_FAIL;
    memcpy(p,d->constants,sizeof d->constants);
    return 0;
}
static HRESULT IDirect3DDevice9_SetPixelShaderConstantF(Dev *d,UINT offset,const float *p,UINT n){
    assert(offset==190 && n==7 && ++writes<=2);
    if((mode==SET_CONSTANTS && writes==1)||(mode==RESTORE_CONSTANTS && writes==2))return E_FAIL;
    memcpy(d->constants,p,sizeof d->constants);
    return 0;
}
static HRESULT IDirect3DDevice9_SetPixelShader(Dev *d,IDirect3DPixelShader9 *p){
    if((mode==SET_SHADER && p==&variant)||(mode==SET_BOTH && p!=&incoming)||
       (mode==RESTORE_SHADER && p==&incoming))return E_FAIL;
    d->shader=p;return 0;
}
static HRESULT base(Dev *d,int t,int b,UINT mi,UINT nv,UINT s,UINT faces){
    int use=mode!=SET_SHADER && mode!=WARM && mode!=CREATE && mode!=DISABLED
            && mode!=UNTRACKED && mode!=OTHER_WATER;
    int pad=mode!=UNTRACKED && mode!=OTHER_WATER;
    assert(d->shader==(use?&variant:&regularPS));
    assert(!memcmp(d->constants,live,sizeof live));
    assert(t==4 && b==-1 && mi==1 && nv==141 && s==(pad?13:7) && faces==(pad?139:143));
    ++draws;
    return mode==DRAW?E_FAIL:0;
}
#include "pools.h"
#include "film_d9.h"
static void submit(Dev *d,int input) {
    struct {int a,z;} trim={2,2},*wpCur=mode==UNTRACKED?NULL:&trim;
    struct {int pos;} param={input},*c=&param;
    IDirect3DPixelShader9 *ps=&incoming;
    int t=4,b=-1,kind=mode==OTHER_WATER?1:2;
    UINT mi=1,nv=141,n=mode==NO_FACES?4:143,s=mode==OVERFLOW?0xfffffffeu:7;
    DWORD key[]={0x09300ea9u,0xf0b2b110u,0xaea32aa1u};
    float old[7][4],k[7][4];
    memcpy(k,live,sizeof k);
    int poolAdjusted=poolAdjust(k,kind,wpCur!=NULL,7,key);
    assert(poolAdjusted==(mode!=UNTRACKED && mode!=OTHER_WATER));
    memcpy(live,k,sizeof k);
#include "film_submit.h"
}
int main(int argc,char **argv){
    assert(argc==3);
    mode=atoi(argv[1]);int pos=atoi(argv[2]);
    for(int i=0;i<7;i++)for(int j=0;j<4;j++){initial[i][j]=(float)(i*4+j);live[i][j]=-initial[i][j];}
    Dev dev={0};dev.shader=&incoming;
    memcpy(dev.constants,initial,sizeof initial);
    submit(&dev,pos);
    int sent=mode!=GET && mode!=SET_CONSTANTS && mode!=SET_BOTH && mode!=NO_FACES && mode!=OVERFLOW;
    int changed=mode!=UNTRACKED && mode!=OTHER_WATER;
    assert(draws==sent && creates==(changed && mode!=DISABLED));
    assert(failed==(mode==CREATE));
    assert(original==(sent && changed && mode!=DRAW && mode!=RESTORE_SHADER && mode!=RESTORE_CONSTANTS));
    assert(applied==(mode==GOOD));
    assert((dev.shader==&incoming)==(mode!=RESTORE_SHADER));
    assert((memcmp(initial,dev.constants,sizeof initial)==0)==(mode!=RESTORE_CONSTANTS));
    if(mode==CREATE){
        assert(filmSelect(&dev,&regularPS,1,pos)==&regularPS && creates==1 && failed==1);
    }
    filmRelease();
    assert(releases==(creates && mode!=CREATE));
    return 0;
}
