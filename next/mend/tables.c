/* effects-1: the game makes and drops shaders all session long. The tables must let go of the dropped ones and never of a live one. */
#define nwc nwet
#define DWORD_T unsigned
#include "fake.h"
typedef int Dev; static int wetScan(void *ps, int *cube) { *cube = 1; return 1; }
static DWORD psHash(void *ps) { return 0xb6d3fa4d; }
#define IDirect3DDevice9_GetPixelShaderConstantF(d, i, q, n) (memset(q, 0, sizeof(float)*4*(n)), 0)
#include "cut.h"
int main(void) { Dev d = 0; Obj *live = newObj(0), *first = 0; int gone = 0;
    for (int i = 0; i < 1000; i++) { Obj *o = newObj(0); if (!i) first = o; CHECK(water(&d, o, 2, 20) == 1); CHECK(flame(&d, o) == 1); CHECK(o->refs == 3); CHECK(water(&d, live, 2, 20) == 1 && flame(&d, live) == 1); IUnknown_Release(o); }
    CHECK(first->refs == 0 && live->refs == 3 && nwet <= 64 && nfpc <= 128);
    for (int i = 0; i < 200; i++) water(&d, newObj(0), 2, 20);      /* all alive: full, and nothing is thrown out */
    CHECK(nwet == 64 && water(&d, live, 2, 20) == 1 && live->refs == 3); return 0; }
