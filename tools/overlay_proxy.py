#!/usr/bin/env python3
"""Build a standalone, opt-in Rome 01 HD loader from the shared y6/y8/y9 proxy.

No installed files, game data, launchers or selectors are read by this tool.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BASE = "b9399dac2aaf3b8a061424a2462928f0e012edc3c1e1c0434961c09ae989a7e6"
SOURCES = {
    "d3d9.c": "e9278f2b7d06d431d20f673263b042e6e016e697b23e1f0af3870071242e3e41",
    "build.sh": "61ed4826f3a5d4936986ec2ce3ec631c42cb5f585596522b99e466f66444c1fc",
    "telemetry.h": "f5db0e8f00efda02e82e32911002389143db4f4d6020fcb42fd13cadb94550a7",
    "pixels.h": "ba41b67d3c5d4b8da902b7a2b58e74fc4a93b975c8ecc55a330878675aaf6888",
}

# The cache has no pack identifier. Decide once, before the loader publishes
# its first entry. The render thread never waits for the texture reader.
LAYER = r'''
enum { RP_BASE, RP_WAIT, RP_ON };
static volatile LONG rpMode;
static int rpSelected(const char *b, DWORD z) {
    static const char name[] = "gfx_roma01.dll";
    if (z && b[z-1] == '\n') { z--; if (z && b[z-1] == '\r') z--; }
    if (z != sizeof(name)-1) return 0;
    for (DWORD i=0; i<z; ++i) if (b[i] != name[i]) return 0;
    return 1;
}
static HANDLE rpOpen(const char *name) {
    char p[MAX_PATH + 32]; path(p,name);
    return CreateFileA(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
}
static int rpEligible(void) {
    char p[MAX_PATH + 32], b[17]; DWORD r=0;
    HANDLE f=rpOpen("gfx_auto.txt");
    if (f==INVALID_HANDLE_VALUE) return 0;
    int ok=ReadFile(f,b,sizeof(b),&r,0) && rpSelected(b,r);
    CloseHandle(f);
    if (!ok) return 0;
    path(p,"gfx_plug.txt");
    if (GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND) return 0;
    path(p,"gfx_r01");
    DWORD a=GetFileAttributesA(p);
    return (a & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))==FILE_ATTRIBUTE_DIRECTORY;
}
static void rpFinish(int attached) {
    if (rpMode!=RP_WAIT) return;
    LONG mode=(attached && rpEligible()) ? RP_ON : RP_BASE;
    if (InterlockedCompareExchange(&rpMode,mode,RP_WAIT)==RP_WAIT)
        L("R01 overlay=%d", (int)mode==RP_ON);
}
static void rpWait(void) {
    if (rpMode!=RP_WAIT) return;
    DWORD start=GetTickCount();
    while (rpMode==RP_WAIT) {
        if ((DWORD)(GetTickCount()-start)>=5000u) { rpFinish(0); break; }
        Sleep(1);
    }
}
/* Header and file length agree before allocation. Files are held open from
   header to payload. The existing upload loop understands only these formats. */
static int rpHeader(HANDLE f, DWORD h[5], DWORD *size) {
    DWORD hi=0, len=GetFileSize(f,&hi), got=0;
    if (hi || len<20 || len>(32u<<20) || !ReadFile(f,h,20,&got,0) || got!=20) return 0;
    DWORD w=h[1], y=h[2], fmt=h[3], m=h[4], total=20;
    if (h[0]!=0x31304448 || !w || !y || w>16384 || y>16384 || !m || m>15) return 0;
    if (fmt!=D3DFMT_DXT1 && fmt!=D3DFMT_DXT3 && fmt!=D3DFMT_DXT5 && fmt!=D3DFMT_A8R8G8B8) return 0;
    for (DWORD l=0; l<m; ++l) {
        if (l && w==1 && y==1) return 0;
        if (l) { if (w>1) w>>=1; if (y>1) y>>=1; }
        DWORD bytes=fmt==D3DFMT_A8R8G8B8 ? w*y*4 : ((w+3)/4)*((y+3)/4)*(fmt==D3DFMT_DXT1 ? 8 : 16);
        if (bytes>len-total) return 0;
        total+=bytes;
    }
    if (total!=len) return 0;
    *size=len; return 1;
}
static BYTE *rpPayload(HANDLE f, const DWORD h[5], DWORD size) {
    BYTE *data=HeapAlloc(GetProcessHeap(),0,size); DWORD got=0;
    if (!data) return 0;
    memcpy(data,h,20);
    if (ReadFile(f,data+20,size-20,&got,0) && got==size-20) return data;
    HeapFree(GetProcessHeap(),0,data); return 0;
}
static BYTE *rpTexture(const char *base, DWORD key, DWORD *size) {
    static DWORD hits, rejects;
    DWORD h[5], n; BYTE *data=0;
    *size=0;
    HANDLE src=rpOpen(base);
    if (src==INVALID_HANDLE_VALUE) return 0;
    if (rpHeader(src,h,&n)) {
        if (rpMode==RP_ON) {
            char alt[]="gfx_r01\\00000000.tex", p[MAX_PATH+32];
            for (int j=0; j<8; ++j) alt[15-j]="0123456789abcdef"[key>>(4*j)&15];
            path(p,alt);
            DWORD a=GetFileAttributesA(p);
            if (!(a & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) {
                HANDLE f=rpOpen(alt);
                if (f!=INVALID_HANDLE_VALUE) {
                    DWORD o[5], z;
                    if (rpHeader(f,o,&z) && z==n && h[1]==o[1] && h[2]==o[2] && h[3]==o[3] && h[4]==o[4])
                        data=rpPayload(f,o,z);
                    CloseHandle(f);
                }
                if (data) { if (hits++<4) L("R01 loaded=%08x",key); }
                else if (rejects++<4) L("R01 fallback=%08x",key);
            }
        }
        if (!data) data=rpPayload(src,h,n);
        if (data) *size=n;
    }
    CloseHandle(src); return data;
}
'''


def digest(b):
    return hashlib.sha256(b).hexdigest()


def patch(text):
    def replace(src, old, new):
        if src.count(old) != 1:
            raise ValueError("Unexpected d3d9.c anchor: " + old)
        return src.replace(old, new)

    start = "static DWORD WINAPI loader(void *x)"
    text = replace(text, start, LAYER + start)
    text = replace(text, "if (nix) { sem =",
                   "if (nix) { if (rpEligible()) rpMode=RP_WAIT; sem =")
    text = replace(text, "WaitForSingleObject(sem, INFINITE);",
                   "WaitForSingleObject(sem, INFINITE); rpWait();")
    text = replace(text, "Q[i].buf = slurp(n, &Q[i].n);",
                   "Q[i].buf = rpTexture(n, Q[i].key, &Q[i].n);")
    text = replace(text, "char *b = slurp(l, &z); if (!b) return;",
                   "char *b = slurp(l, &z); if (!b) return; int rpAuto=!del && rpSelected(b,z);")
    text = replace(text, "f(d,HdKey,Log); markPlug(n);",
                   "f(d,HdKey,Log); markPlug(n); if (rpAuto) rpFinish(1);")
    text = replace(text, 'plug(d, "gfx_plug.txt", 1);',
                   'if (rpMode!=RP_ON) plug(d, "gfx_plug.txt", 1);')
    end = "if(trace){charge(7,tm);end9(d,ret,utc,r);}"
    return replace(text, end, "if (frame==30) rpFinish(0);\n    " + end)


def checked_sources(root):
    for manifest in ("stable/release.json", "upstream/y8/release.json", "upstream/y9/release.json"):
        expected = json.loads((root / manifest).read_text())["files"]["d3d9.dll"]
        if expected["sha256"] != BASE or expected["bytes"] != 39424:
            raise ValueError("Changed proxy manifest: " + manifest)
    if digest((root / "stable/d3d9.dll").read_bytes()) != BASE:
        raise ValueError("Changed stable proxy")
    files = {}
    for name, sha in SOURCES.items():
        path = root / "upstream/gfx" / name
        if path.is_symlink() or not path.is_file() or digest(data := path.read_bytes()) != sha:
            raise ValueError("Changed proxy source: " + name)
        files[name] = data
    return files


def compile_proxy(folder, files):
    folder.mkdir()
    for name, data in files.items():
        (folder / name).write_bytes(data)
    env = os.environ.copy()
    inc = Path(env.get("MINGW_INC", "/usr/i686-w64-mingw32/include")).resolve()
    if not (inc / "d3d9.h").is_file():
        raise ValueError("Set MINGW_INC to the MinGW headers directory")
    env["MINGW_INC"] = str(inc)
    subprocess.run(["bash", "build.sh"], cwd=folder, env=env, check=True)
    return (folder / "d3d9.dll").read_bytes()


def build(out):
    dest = out.resolve()
    if out.is_symlink() or dest.exists() or dest.is_relative_to(ROOT):
        raise ValueError("Use a fresh output directory outside this repository")
    files = checked_sources(ROOT)
    dest.mkdir(parents=True)
    if digest(compile_proxy(dest / "base", files)) != BASE:
        raise ValueError("Base proxy is not byte-identical")
    files["d3d9.c"] = patch(files["d3d9.c"].decode()).encode()
    binary = compile_proxy(dest / "proxy", files)
    if not binary.startswith(b"MZ") or digest(binary) == BASE:
        raise ValueError("Unexpected overlay proxy")
    info = {"base_proxy_sha256": BASE, "proxy_sha256": digest(binary), "bytes": len(binary),
            "module": "gfx_roma01.dll", "folder": "gfx_r01", "max_texture_bytes": 32 << 20}
    dist = dest / "dist"
    dist.mkdir()
    (dist / "d3d9.dll").write_bytes(binary)
    (dist / "overlay.json").write_text(json.dumps(info, indent=2) + "\n")
    return info


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out", type=Path, required=True)
    print(json.dumps(build(cli.parse_args().out)))
