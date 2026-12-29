/* effects-4: a new shader waits RIPE frames in the background before anything is drawn with it. */
#define DWORD_T unsigned
#include "fake.h"
#define RIPE 30
typedef int Dev; static BYTE FireP[4], FireQ[4], SparkP[4], FireV[4]; static int made;
static void *load(Dev *d, const char *f) { return newObj(0); }
static HRESULT mk(Obj **o) { made++; *o = newObj(0); return 0; }
#define IDirect3DDevice9_CreatePixelShader(d, c, o) mk(o)
#define IDirect3DDevice9_CreateVertexShader(d, c, o) mk(o)
static Obj *tree; static HRESULT IDirect3DDevice9_GetVertexShader(Dev *d, Obj **o) { IUnknown_AddRef(*o = tree); return 0; }
#include "cut.h"
static Obj *crownMake(Dev *d, Obj *vs) { made++; return newObj(0); }
int main(void) { Dev d = 0; Cyp k; tree = newObj(0); for (frameNo = 100; frameNo < 200; frameNo++) { int f = fire(&d), c = cypOn(&d, &k); if (c) IUnknown_Release(tree); CHECK(made == 5); CHECK(f == (frameNo >= 130) && c == (frameNo >= 130)); CHECK(tree->refs == 2); } return 0; }
