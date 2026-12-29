/* cloth-nature-6: the probe of a big stack keeps to its time and still gets to the end. */
#include "fake.h"
#include <math.h>
#define MS 4700000ull
#define T0 unsigned long long t0_ = tsc();
#define T1(x) x += tsc() - t0_;
static unsigned long long now, step, ftC; static unsigned long long tsc(void) { return now += step; }
static float sq(float v) { return sqrtf(v); }
#include "cut.h"
int main(void) { enum { N = 200 }; static BYTE a[N*3*32]; static WORD x[N*3]; for (int i = 0; i < N*3; i++) x[i] = i, ((short *)(a + i*32))[i%3] = i*7;
    static Stk fast, slow; fast.want = slow.want = -1;
    step = 1; probe(&fast, a, x, 0, N); CHECK(fast.seen == 40);      /* a quick machine: as before */
    step = MS/10; ftC = 100*MS; int frames = 0; while (slow.seen < N) { int was = slow.seen; probe(&slow, a, x, 0, N); CHECK(slow.seen - was < 20); CHECK(slow.seen - was >= 8 || slow.seen == N); CHECK(++frames < 100); }      /* even in a frame whose time is spent */
    while (fast.seen < N) probe(&fast, a, x, 0, N); CHECK(!memcmp(fast.vis, slow.vis, N)); CHECK(ftC > 100*MS); return 0; }
