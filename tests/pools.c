/* CPU fixture for the puddle-only ripple adjustment and its draw evidence. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t DWORD;
typedef unsigned UINT;
typedef int32_t HRESULT;
#define FAILED(h) ((h)<0)
static int frameNo,logs;
static void Log(const char *format,int frame,int faces) {
    assert(!strcmp(format,"POOL draw=1 frame=%d faces=%d"));
    assert(frame==27 && faces==36);
    ++logs;
}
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
