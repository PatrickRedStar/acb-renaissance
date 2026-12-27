/* Three-sample luminance reversal, in 8-bit output codes. Monotonic
   movement gives zero. Meaningful only against the matched control. */
#ifndef ROME_MOTION_METRIC
#define ROME_MOTION_METRIC
static unsigned pulse_luma(unsigned pixel) {
    return (54*((pixel>>16)&255)+183*((pixel>>8)&255)+19*(pixel&255)+128)>>8;
}
static unsigned pulse_height(int left,int center,int right) {
    int a=center-left,b=center-right;
    if(a<0&&b<0) return (unsigned)(a>b?-a:-b);
    if(a>0&&b>0) return (unsigned)(a<b?a:b);
    return 0;
}
typedef struct { unsigned count,sum,peak; } Pulse;
static void pulse_record(Pulse *p,unsigned v) {
    p->count+=v>=8;p->sum+=v;
    if(v>p->peak)p->peak=v;
}
#endif
