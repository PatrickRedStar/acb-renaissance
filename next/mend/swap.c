/* cloth-nature-3: a module left behind by a hot swap gives every buffer back, once. */
#include "fake.h"
#define DROP(x) do { if (x) IUnknown_Release((IUnknown *)(x)); } while (0)
static int heap; static void *GetProcessHeap(void) { return 0; } static void HeapFree(void *h, int f, void *p) { free(p); heap--; } static void *hp(void) { heap++; return malloc(8); }
#include "cut.h"
int main(void) { Obj *all[64]; int n = 0;
#define NEW (all[n++] = newObj(0))
    for (int turn = 0; turn < 2; turn++) { n = 0; St[7].v = NEW; stix = NEW; Bi[255].w = NEW; Gs[23].b.v = NEW; Gs[23].b.ao = hp(); Po[47].v = NEW; Po[47].w = NEW; Po[47].i = NEW; Bs[63].v = NEW; Bs[63].ib = NEW; Bs[63].ao = hp(); Ci[2].c = hp(); Ci[2].c->ready = 1; Ci[2].vb = NEW; Ci[2].ib = NEW; Ci[2].ns = 1; Ci[2].s[0].b = NEW;
        natRelease(); natRelease(); for (int i = 0; i < n; i++) CHECK(all[i]->refs == 0); CHECK(!heap && !stix && !St[7].v && !Ci[2].c); }
    return 0; }
