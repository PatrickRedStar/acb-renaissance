"""Reproduce the installed y6 DLLs in a new directory. No game or Steam access."""
import argparse, hashlib, json, os, shutil, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FLAGS=['-DHG=0.24f','-DDENS=1.35f']
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def clone_tree(target):
    if target.exists(): raise ValueError('Choose a fresh build directory')
    inc=Path(os.environ.get('MINGW_INC','/mnt/windows-vlc/Strawberry/c/x86_64-w64-mingw32/include'))
    if not (inc/'d3d9.h').is_file(): inc=Path('/usr/i686-w64-mingw32/include')
    if not (inc/'d3d9.h').is_file(): raise ValueError('Set MINGW_INC to the MinGW headers directory')
    os.environ['MINGW_INC']=str(inc.resolve())
    target.mkdir(parents=True)
    gfx=target/'gfx'
    shutil.copytree(ROOT/'upstream/gfx',gfx)
    (gfx/'out').mkdir()
    return gfx
def plugin(gfx,name,stamp=0,flags=FLAGS):
    script=gfx/'plug.sh'
    orig=script.read_text()
    if (gfx/'stone_time.h').is_file():
        if orig.count('GetTickCount@0')!=1: raise ValueError('Check kernel32 imports')
        orig=orig.replace('GetTickCount@0','GetTickCount@0 QueryPerformanceCounter@4 '
                          'QueryPerformanceFrequency@4 CreateFileMappingA@24 MapViewOfFile@20 '
                          'UnmapViewOfFile@4 GetCurrentProcessId@0')
    if orig.count('lld-link /dll ')!=1: raise ValueError('Review plug.sh')
    cmd=gfx/'compile-local.sh'
    cmd.write_text(orig.replace('lld-link /dll ',f'lld-link /timestamp:{stamp:d} /dll '))
    subprocess.run(['bash',cmd,'blades',name,*flags],check=True,cwd=gfx)
    return gfx/'out'/(name+'.dll')
def reproduce(dest):
    gfx=clone_tree(dest)
    release=json.loads((ROOT/'stable/release.json').read_text())
    spec=release['files']
    subprocess.run(['bash',gfx/'build.sh'],cwd=gfx,check=True)
    plugin(gfx,'gfx_y6',spec['gfx_y6.dll']['timestamp'])
    for name in ('d3d9.dll','gfx_y6.dll'):
        digest=sha(gfx/'out'/name)
        print(digest,name)
        if digest!=spec[name]['sha256']: raise ValueError('Not a byte-identical build of '+name)
    return gfx
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,required=True)
    reproduce(p.parse_args().out.resolve())
