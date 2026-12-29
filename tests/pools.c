/* CPU fixture for the puddle-only ripple adjustment and its draw evidence. */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t DWORD;
typedef unsigned UINT;
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef int32_t HRESULT;
#define FAILED(h) ((h)<0)
static int frameNo,logs;
static DWORD GetEnvironmentVariableA(const char *name,char *v,DWORD n) { (void)name; (void)v; (void)n; return 0; }
static void Log(const char *format,int frame,...) {
    if(strncmp(format,"POOL draw",9)) return;
    va_list a; va_start(a,frame); int faces=va_arg(a,int); va_end(a);
    assert(!strcmp(format,"POOL draw=1 frame=%d faces=%d"));
    assert(frame==27 && faces==36);
    ++logs;
}
#include "../upstream/gfx/wet_keys.h"
#include "../next/pools/pool_gate.h"
#include "../next/pools/pools.h"

static void check(int kind,int tracked,DWORD used,const DWORD *key,int match) {
    float k[7][4],want[7][4];
    for(int row=0;row<7;row++) for(int col=0;col<4;col++)
        k[row][col]=(float)(4*row+col)*.125f;
    k[5][0]=kind==2 ? .035f:.1f;
    memcpy(want,k,sizeof(k));
    if(match) want[5][0]=.025f;
    assert(poolAdjust(k,kind,tracked,used,key)==match);
    assert(!memcmp(k,want,sizeof(k)));
}

int main(void) {
    DWORD key[]={0x09300ea9u,0xf0b2b110u,0xaea32aa1u,0};
    for(DWORD mask=0;mask<16;mask++) {
        check(2,1,mask,key,(mask&7u)==7u);
        check(2,0,mask,key,0);
        check(1,1,mask,key,0);
    }
    for(int j=0;j<4;j++) {
        key[j]^=1u;
        check(2,1,0xffffu,key,j==3);
        key[j]^=1u;
    }
    /* Texture sets of the owner's frames: only the river reflects, a puddle and the film over a dry street stay with the game. */
    const DWORD puddle[4]={0x09300ea9u,0xf0b2b110u,0xaea32aa1u,0},villa[4]={0x085f3a61u,0x61d9ee34u,0x1e794383u,0};
    const DWORD film[4]={0x09300ea9u,0x3a3a7777u,0,0},film2[4]={0x2024434du,0x3a3a7777u,0,0},river[4]={0x2024434du,0,0,0};
    assert(poolReal(1,15,river));
    assert(!poolReal(2,15,puddle) && !poolReal(2,15,villa));      /* a puddle stays as the game draws it */
    assert(!poolReal(2,15,film) && !poolReal(1,15,film2));
    assert(poolReal(1,13,film2));      /* the river shader does not read slot 1: what lies there is left over */
    assert(!poolEverywhere());
    poolNote(0,36,0,0);
    poolNote(1,0,0,0);
    poolNote(1,36,-1,0);
    poolNote(1,36,0,-1);
    assert(!logs);
    frameNo=27;
    poolNote(1,36,0,0);
    assert(logs==1);
    ++frameNo;
    poolNote(1,48,0,0);
    assert(logs==1);
    puts("Puddle sampler gates, unchanged surrounding constants and one successful draw log OK");
}
