#include "trim_metric.h"
#include <assert.h>
#include <string.h>
#define P(r,g,b) (0xff000000u|((unsigned)(r)<<16)|((unsigned)(g)<<8)|(b))
int main(void) {
    TrimMetric m={0};
    uint32_t a[]={P(40,255,1),P(24,255,0),P(5,0,9),P(16,255,2),P(0,0,1),P(0,99,0)};
    uint32_t b[]={P(48,255,9),P(8,255,12),P(9,255,250),P(0,0,8),P(7,255,0),P(9,0,0)};
    uint32_t c[]={P(38,255,18),P(75,255,0),P(0,0,4),P(16,255,7),P(8,255,9),P(0,0,0)};
    tmAdd(&m,a,b,c,6);
    assert(m.invalid==1 && m.all.n==5 && m.all.sum==44 && m.all.ge4==4 && m.all.ge16==2);
    assert(m.covered.n==2 && m.covered.sum==24 && m.covered.peak==16 && m.covered.ge8==2);
    assert(m.covered.upper8==1 && m.edge.upper==1 && !m.edge.upper8);
    assert(m.isolated==1 && m.holes==1 && m.edge.n==2 && m.edge.sum==20);
    assert(m.depth.n==2 && m.depth.sum==12 && m.depth.ge8==1 && m.depth.upper8==1);
    assert(m.jumps==3 && m.jumpWindows==2 && m.jumpPeak==12 && m.coincident8==2);
    tmAdd(&m,a,a,c,1);
    assert(m.all.sum==44 && m.covered.n==3 && m.jumps==4 && m.coincident8==2);
    for(int i=0;i<256;i++) for(int j=0;j<256;j++) {
        TrimBand v={0};
        assert(tmRecord(&v,i,j,i)==(unsigned)(i<j?j-i:i-j));
        assert(!tmRecord(&v,0,i,255) && !tmRecord(&v,i,j,j));
    }
    m.all.n=UINT64_C(5000000000);
    FILE *f=tmpfile(); assert(f);
    tmPrint(f,&m); rewind(f);
    char text[1024]={0};
    size_t n=fread(text,1,sizeof text-1,f);
    assert(feof(f) && n>2 && text[0]=='{' && text[n-1]=='}' && !strchr(text,'\n'));
    assert(strstr(text,"\"n\":5000000000") && strstr(text,"\"coincident8\":2}"));
    assert(!fclose(f));
    puts("PASS trim metric");
    return 0;
}
