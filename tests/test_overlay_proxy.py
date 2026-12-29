"""Run the actual proxy layer with synthetic Win32 files, without D3D or Wine."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch as fake

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import overlay_proxy as proxy

PRELUDE = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t BYTE;
typedef uint32_t DWORD;
typedef int32_t LONG;
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE NULL
#define INVALID_FILE_ATTRIBUTES UINT32_MAX
#define FILE_ATTRIBUTE_DIRECTORY 16
#define FILE_ATTRIBUTE_REPARSE_POINT 1024
#define ERROR_FILE_NOT_FOUND 2
#define D3DFMT_DXT1 0x31545844
#define D3DFMT_DXT3 0x33545844
#define D3DFMT_DXT5 0x35545844
#define D3DFMT_A8R8G8B8 21
#define GENERIC_READ 1
#define FILE_SHARE_READ 2
#define OPEN_EXISTING 3
#define HeapFree(h,f,p) free(p)
#define HeapAlloc(h,f,n) malloc(n)
#define L(...) ((void)0)
static const char src[]="gfx_hd\\01abc0ef.tex", alt[]="gfx_r01\\01abc0ef.tex";
typedef struct {
    DWORD words[64], len, high, pos;
    int shortPayload, open, reads;
} File, *HANDLE;
static File cfg, base, extra;
static DWORD now, errorCode=2, folder=16, attr;
static int pending, probes, signals;
static const char *selected="gfx_roma01.dll";
static void path(char *p, const char *name) { strcpy(p,name); }
static DWORD GetLastError(void) { return errorCode; }
static DWORD GetFileAttributesA(const char *p) {
    if (!strcmp(p,"gfx_plug.txt")) return pending ? 0 : INVALID_FILE_ATTRIBUTES;
    if (!strcmp(p,"gfx_r01")) return folder;
    assert(!strcmp(p,alt)); ++probes; return attr;
}
static HANDLE CreateFileA(const char *p,int a,int b,int c,int d,int e,int f) {
    assert(a==1 && b==2 && !c && d==3 && !e && !f);
    File *s=!strcmp(p,"gfx_auto.txt") ? &cfg : !strcmp(p,src) ? &base : &extra;
    if (s==&extra) assert(!strcmp(p,alt));
    if (!s->len) return NULL;
    assert(!s->open); s->open=1; s->pos=0; return s;
}
static DWORD GetFileSize(HANDLE f,DWORD *high) { *high=f->high; return f->len; }
static int ReadFile(HANDLE f,void *b,DWORD n,DWORD *got,int x) {
    assert(f->open && !x);
    if (f->pos && f->shortPayload) --n;
    if (n>f->len-f->pos) n=f->len-f->pos;
    assert(f->pos+n<=sizeof f->words);
    memcpy(b,(BYTE*)f->words+f->pos,n); f->pos+=n; *got=n; ++f->reads; return 1;
}
static void CloseHandle(HANDLE f) { assert(f->open); f->open=0; }
static LONG InterlockedCompareExchange(volatile LONG *p,LONG v,LONG expected) {
    LONG old=*p; if(old==expected) *p=v; return old;
}
static DWORD GetTickCount(void) { return now; }
static void rpFinish(int);
static void Sleep(int ticks) { now+=ticks; if (signals) rpFinish(1); }
'''

DRIVER = r'''
static void selectFile(const char *s) {
    cfg.len=strlen(s); memcpy(cfg.words,s,cfg.len);
}
static void image(File *f, DWORD fmt, DWORD w, DWORD y, DWORD m, DWORD n, BYTE color) {
    *f=(File){{0x31304448,w,y,fmt,m},.len=n};
    memset(f->words+5,color,sizeof f->words-20);
}
static void check(int color) {
    DWORD n=99; BYTE *data=rpTexture(src,0x01abc0ef,&n);
    assert(!base.open && !extra.open && !cfg.open);
    if (color<0) { assert(!data && !n); return; }
    assert(data && n==base.len && !memcmp(data,base.words,20));
    for (DWORD i=20; i<n; i++) assert(data[i]==color);
    free(data);
}
int main(void) {
    const char *bad[]={"","gfx_roma01.dl","gfx_roma01.dllX","GFX_ROMA01.DLL","gfx_y8.dll",
                       "gfx_roma01.dll junk","gfx_roma01.dll\n\n","gfx_roma01.dll\r"};
    for (unsigned i=0; i<sizeof bad/sizeof *bad; i++) {
        selectFile(bad[i]); assert(!rpEligible());
    }
    assert(!rpSelected("gfx_roma01.dll\0",15));
    selectFile("gfx_roma01.dll\r\n"); assert(rpEligible());
    selectFile("gfx_roma01.dll\n"); assert(rpEligible());
    selectFile(selected); assert(rpEligible());
    pending=1; assert(!rpEligible()); pending=0;
    errorCode=5; assert(!rpEligible()); errorCode=2;
    folder=INVALID_FILE_ATTRIBUTES; assert(!rpEligible());
    folder=0; assert(!rpEligible());
    folder=16|1024; assert(!rpEligible()); folder=16;
    image(&base,D3DFMT_DXT1,8,4,4,60,11);
    image(&extra,D3DFMT_DXT1,8,4,4,60,77);
    rpMode=RP_WAIT; rpFinish(0); rpFinish(1); check(11);
    rpMode=RP_WAIT; pending=1; rpFinish(1); pending=0; check(11);
    rpMode=RP_WAIT; selectFile("gfx_y6.dll"); rpFinish(1); selectFile(selected); check(11);
    rpMode=RP_WAIT; now=UINT32_MAX-400; rpWait(); rpFinish(1); check(11);
    assert(now==4599 && !probes && !extra.reads);
    rpMode=RP_WAIT; signals=1; rpWait(); rpFinish(0);
    assert(rpMode==RP_ON); int reads=base.reads; check(77);
    assert(base.reads==reads+1 && probes==1 && extra.reads==2);
    attr=INVALID_FILE_ATTRIBUTES; check(11);
    attr=1024; check(11); attr=16; check(11); attr=0;
    assert(extra.reads==2);
    File valid=extra;
    extra.len=0; check(11); extra.len=19; check(11);
    extra=valid; extra.shortPayload=1; check(11);
    extra=valid; extra.high=1; check(11);
    extra=valid; extra.len=UINT32_MAX; check(11);
    extra=valid; extra.len--; check(11); extra.len+=2; check(11);
    extra=valid; extra.words[0]=0; check(11);
    extra=valid; extra.words[1]=0; check(11); extra.words[1]=65536; check(11);
    extra=valid; extra.words[3]=50; check(11);
    extra=valid; extra.words[4]=0; check(11); extra.words[4]=16; check(11);
    extra=valid; extra.words[4]=5; extra.len=68; check(11);
    image(&extra,D3DFMT_DXT1,4,8,4,60,77); check(11);
    image(&extra,D3DFMT_DXT1,8,4,1,36,77); check(11);
    image(&base,D3DFMT_DXT3,5,3,1,52,22);
    image(&extra,D3DFMT_DXT5,5,3,1,52,88); check(22);
    base.words[3]=D3DFMT_DXT5; check(88);
    image(&base,D3DFMT_A8R8G8B8,2,2,2,40,11);
    image(&extra,D3DFMT_A8R8G8B8,2,2,2,40,77); check(77);
    base.len=0; check(-1); base.len=39; check(-1);
    base.len=40; base.shortPayload=1; extra.shortPayload=1; check(-1);
    rpMode=RP_BASE; base.shortPayload=extra.shortPayload=0; check(11);
    puts("PASS selector, startup queue, formats, exact layout, fallback");
}
'''


class Overlay(unittest.TestCase):
    def test_native_loader(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "loader"
            subprocess.run(["clang", "-x", "c", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                            "-o", exe, "-"], input=PRELUDE + proxy.LAYER + DRIVER, text=True, check=True)
            subprocess.run([exe], check=True)

    def test_patch_scope(self):
        original = proxy.checked_sources(proxy.ROOT)["d3d9.c"].decode()
        mod = proxy.patch(original)
        self.assertIn("rpMode!=RP_ON) plug(d,", mod)
        self.assertIn("if (frame==30) rpFinish(0)", mod)
        self.assertIn("!del && rpSelected(b,z)", mod)
        self.assertLess(mod.index("f(d,HdKey,Log)"), mod.index("if (rpAuto) rpFinish(1)"))
        self.assertLess(mod.index("WaitForSingleObject(sem"), mod.index("rpWait();"))
        self.assertLess(mod.index("rpWait();"), mod.index("Q[i].buf = rpTexture"))
        self.assertIn('ix = slurp("gfx_hd\\\\index.bin", &z)', mod)
        self.assertEqual(original[original.index("static void caOut"):original.index("static void plug(")],
                         mod[mod.index("static void caOut"):mod.index("static void plug(")])
        for broken in (mod, original + original, original.replace("markPlug(n)", "markPlug(0)")):
            with self.assertRaises(ValueError):
                proxy.patch(broken)

    def test_queue_guard_and_clock_scope(self):
        original = proxy.checked_sources(proxy.ROOT)["d3d9.c"].decode()
        mod = proxy.patch(original)
        guarded = proxy.protect_pending(mod)
        full = proxy.instrument_proxy(guarded)
        for src in (guarded, full):
            self.assertIn('e->pending==(DWORD)i+1 && e->key==Q[i].key', src)
            self.assertIn('e->locked=b?0:(BYTE *)r->pBits', src)
            self.assertIn('!h && !l && !(f & D3DLOCK_READONLY)', src)
            self.assertIn('sum < 8u << 20', src)
            self.assertEqual(src[src.index("static HRESULT WINAPI SetTexture("):src.index("static void plug(")],
                             mod[mod.index("static HRESULT WINAPI SetTexture("):mod.index("static void plug(")])
        self.assertLess(full.index("stEnqueue(i,"), full.index("qt++;"))
        self.assertLess(full.index("stStep(ticket,14)"), full.index("InterlockedIncrement(&rd)"))
        self.assertLess(full.index("stEnd(ticket,fr9"), full.index("up++;"))
        self.assertLess(full.index("upload(d);"), full.index("end9(d,ret"))
        self.assertLess(full.index("stDefer(sum,Q[i].n)"), full.index("stBegin(ticket,ready"))
        self.assertLess(full.index("sgBegin(d,fr9"), full.index("r = O.UpdateTexture("))
        cleanup = full[full.index("stStep(ticket,22)"):full.index("stEnd(ticket,fr9")]
        self.assertIn("if (s) { stStep(ticket,0); OT.Release(s); stStep(ticket,ST_RELEASE_SYSTEM); }",
                      cleanup)
        self.assertIn("if (b) { stStep(ticket,0); HeapFree(GetProcessHeap(), 0, b); "
                      "stStep(ticket,ST_HEAP_FREE); } Q[i].buf = 0;", cleanup)
        self.assertLess(cleanup.index("ST_RELEASE_SYSTEM"), cleanup.index("LeaveCriticalSection"))
        self.assertLess(cleanup.index("LeaveCriticalSection"), cleanup.index("ST_HEAP_FREE"))
        self.assertLess(full.index("up++;"), full.index("sgEnd(fr9,stRing"))
        self.assertLess(full.index("sgReset(); reset9(d);"), full.index("O.Reset((void *)d"))
        self.assertLess(full.index("O.Reset((void *)d"), full.index("sgInit(d,gpuOff"))
        self.assertLess(full.index("sgPoll(fr9)"), full.index("end9(d,ret"))
        with self.assertRaises(ValueError):
            proxy.protect_pending(mod.replace("e->st != 1", "changed"))
        with self.assertRaises(ValueError):
            proxy.instrument_proxy(guarded.replace("qt++;", "changed"))

    def test_reject_drift_and_existing_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "fresh"
            with fake.object(proxy, "compile_proxy", return_value=b"changed") as compiler:
                with self.assertRaisesRegex(ValueError, "byte-identical"):
                    proxy.build(out)
                self.assertEqual(compiler.call_count, 1)
                self.assertFalse((out / "dist").exists())
                with self.assertRaisesRegex(ValueError, "fresh"):
                    proxy.build(out)
            with fake.dict(proxy.SOURCES, {"build.sh": "bad"}):
                with self.assertRaisesRegex(ValueError, "source"):
                    proxy.checked_sources(proxy.ROOT)
            with self.assertRaisesRegex(ValueError, "fresh"):
                proxy.build(proxy.ROOT / "never-use-this-output")


if __name__ == "__main__":
    unittest.main()
