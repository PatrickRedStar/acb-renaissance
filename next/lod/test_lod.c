/* CPU: lod.h itself on a made-up image of the game. argv[1] = the per cent ACB_LOD must give. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef uint8_t BYTE; typedef uint16_t WORD; typedef uint32_t DWORD;
typedef struct { DWORD State, Protect; } MEMORY_BASIC_INFORMATION;
typedef struct { DWORD Signature; struct { DWORD SizeOfImage; } OptionalHeader; } IMAGE_NT_HEADERS;
enum { PAGE_EXECUTE_READ = 0x20, PAGE_EXECUTE_READWRITE = 0x40, PAGE_READWRITE = 4, MEM_COMMIT = 0x1000 };
static int frameNo, logs, off, prot[2], protects; static BYTE *image; static double heap;
static void Log(const char *f, ...) { logs++; off += !strncmp(f, "LOD off", 7) || !strncmp(f, "LOD far off", 11); CHECK(!strncmp(f, "LOD ", 4)); }
static DWORD GetEnvironmentVariableA(const char *k, char *e, DWORD n) { const char *v = getenv(k); if (!v) return 0; if (strlen(v) >= n) return (DWORD)strlen(v) + 1; strcpy(e, v); return (DWORD)strlen(v); }
static int VirtualProtect(void *p, size_t n, DWORD to, DWORD *old) { CHECK(n == 4 && (BYTE *)p == image + 0x684426); CHECK(protects < 2); prot[protects++] = to; *old = PAGE_EXECUTE_READ; return 1; }
static size_t VirtualQuery(const void *p, MEMORY_BASIC_INFORMATION *m, size_t n) { (void)p; (void)n; m->State = MEM_COMMIT; m->Protect = PAGE_READWRITE; return sizeof *m; }
static void *GetModuleHandleA(const char *n) { CHECK(!n); return image; }
#define GetProcessHeap() 0
#define HeapAlloc(h, f, n) ((void)(h), (void)(f), (n) == sizeof heap ? &heap : 0)
#include "lod.h"
static const BYTE site[14] = { 0x8B, 0xCF, 0xDC, 0x0D, 0, 0, 0, 0, 0xD9, 0x9E, 0xB0, 0x02, 0x00, 0x00 };
static uint32_t sum(void) { uint32_t s = 0; for (size_t i = 0; i < LOD_IMAGE; i += 4) { uint32_t v; memcpy(&v, image + i, 4); s = s*31 + v; } return s; }
int main(int argc, char **argv) {
    CHECK(argc == 2); int pct = atoi(argv[1]); const double K = 2.414212942123413; double k = 0; uint32_t at = (uint32_t)(uintptr_t)image, whole;
    image = calloc(1, LOD_IMAGE); CHECK(image); at = (uint32_t)(uintptr_t)(image + LOD_K);
    memcpy(image + LOD_SITE, site, 14); memcpy(image + LOD_SITE + 4, &at, 4); memcpy(image + LOD_K, &K, 8);
    image[0] = 'M'; image[1] = 'Z'; image[0x3C] = 0x40; memcpy(image + 0x40, &(IMAGE_NT_HEADERS){ 0x4550, { LOD_IMAGE } }, sizeof(IMAGE_NT_HEADERS));
    int *cfg = (int *)(image + LOD_CFG); cfg[13] = 70; cfg[14] = 90; float engine[0x30] = { 0 }, *g = engine + 0xB0/4; g[0] = 70; g[1] = 20; g[2] = 90; g[3] = 40;
    memcpy(image + LOD_ENGINE, &(BYTE *){ (BYTE *)engine }, sizeof(BYTE *)); whole = sum();
    CHECK(lodPercent() == pct);
    /* wrong bytes: nothing written, each said once */
    for (int i = 0; i < 14; i++) { BYTE *b = image + LOD_SITE + i, was = *b; *b ^= 0x10; uint32_t bad = sum(); int said = off;
        CHECK(!lodCode(image, 50, &k) && sum() == bad && off == said + 1 && !protects && k == 0); *b = was; }
    { double other = 1.0; memcpy(image + LOD_K, &other, 8); uint32_t bad = sum(); CHECK(!lodCode(image, 50, &k) && sum() == bad && !protects); memcpy(image + LOD_K, &K, 8); }
    CHECK(sum() == whole && !lodFar(g, cfg, 100) && g[0] == 70 && g[2] == 90);
    /* the real way in */
    logs = off = 0; lodInit(); lodInit(); CHECK(ld.pct == pct && logs == 1 && !off);
    for (frameNo = 0; frameNo < 200; frameNo++) lodPulse();
    if (pct == 100) { CHECK(sum() == whole && !protects && !ld.code && logs == 1 && g[0] == 70 && g[2] == 90); puts("lod: 100, untouched"); return 0; }
    uint32_t now; memcpy(&now, image + LOD_SITE + 4, 4); CHECK(ld.code && now == (uint32_t)(uintptr_t)&heap && heap == K*pct/100);
    CHECK(protects == 2 && prot[0] == PAGE_EXECUTE_READWRITE && prot[1] == PAGE_EXECUTE_READ);
    memcpy(image + LOD_SITE + 4, &at, 4); CHECK(sum() == whole);      /* only the operand changed */
    CHECK(g[0] == 70*100.f/pct && g[2] == 90*100.f/pct && g[1] == 20 && g[3] == 40 && logs == 2);
    g[0] = 70; g[2] = 90; frameNo = 256; lodPulse(); CHECK(g[0] == 70*100.f/pct && logs == 3);      /* the options were applied again */
    g[0] = 55; g[2] = 90; for (frameNo = 320; frameNo < 600; frameNo++) lodPulse(); CHECK(g[0] == 55 && g[2] == 90 && logs == 4 && off == 1);      /* not the settings' numbers: left alone, said once */
    cfg[13] = 5; g[0] = 5; frameNo = 640; lodPulse(); CHECK(g[0] == 5 && logs == 4);
    free(image); printf("lod: %d ok\n", pct); return 0; }
