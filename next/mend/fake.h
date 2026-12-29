/* Just enough of Windows and D3D9 for the tests of next/mend; each test adds the calls it needs. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef DWORD_T
#define DWORD_T uintptr_t      /* holds a pointer, as in the 32-bit game; the hash tables of addresses want unsigned */
#endif
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef unsigned UINT; typedef DWORD_T DWORD; typedef int INT, HRESULT; typedef unsigned char BYTE; typedef unsigned short WORD;
typedef struct Obj { int refs, n; BYTE *data; UINT size, usage; } Obj;      /* any COM object */
typedef Obj IUnknown, IDirect3DVertexBuffer9, IDirect3DIndexBuffer9, IDirect3DPixelShader9, IDirect3DVertexShader9, IDirect3DVertexDeclaration9, IDirect3DSurface9, IDirect3DBaseTexture9, IDirect3DTexture9;
static int IUnknown_AddRef(IUnknown *o) { return ++o->refs; }
static int IUnknown_Release(IUnknown *o) { CHECK(o->refs > 0); return --o->refs; }
#define IDirect3DVertexBuffer9_Release IUnknown_Release
#define IDirect3DIndexBuffer9_Release IUnknown_Release
#define IDirect3DPixelShader9_Release IUnknown_Release
#define IDirect3DPixelShader9_AddRef IUnknown_AddRef
#define IDirect3DVertexShader9_Release IUnknown_Release
#define IDirect3DVertexDeclaration9_Release IUnknown_Release
#define IDirect3DSurface9_Release IUnknown_Release
#define IDirect3DBaseTexture9_Release IUnknown_Release
typedef int CRITICAL_SECTION;
#define EnterCriticalSection(x) (void)(x)
#define LeaveCriticalSection(x) (void)(x)
#define Log(...) (void)0
#define LB(i) 0
#define LV(i, v) (v)
static int frameNo;
static Obj *newObj(UINT size) { Obj *o = calloc(1, sizeof *o); o->refs = 1; o->size = size; if (size) o->data = aligned_alloc(16, (size + 15) & ~15u), memset(o->data, 0, size); return o; }
