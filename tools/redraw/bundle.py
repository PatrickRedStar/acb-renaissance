"""Lay repainted maps over an existing Rome 01 bundle and refresh its module. Local output only.
bundle.py --base BUNDLE --maps DIR --game GAME --build BUILD/dist --proxy PROXY/dist --out NEW [--holds holds.bin]"""
import argparse, hashlib, json, shutil
from pathlib import Path

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for n in ('base', 'maps', 'game', 'build', 'proxy', 'out'): p.add_argument('--'+n, required=True, type=Path)
    p.add_argument('--holds', type=Path, help='list of climbing edges for the holds layer, made by next/holds/make.py')
    a = p.parse_args()
    if a.out.exists(): raise SystemExit('Choose a new output folder')
    pack = json.loads((a.base/'pack.json').read_text()); files = pack['files']
    (a.out/'dist').mkdir(parents=True); shutil.copytree(a.base/'gfx_r01', a.out/'gfx_r01')
    for f in sorted(a.maps.glob('*.tex')):
        source = a.game/'gfx_hd'/f.name
        if source.stat().st_size != f.stat().st_size or source.read_bytes()[:20] != f.read_bytes()[:20]:
            raise SystemExit('Layout differs from the shipped map: '+f.name)
        shutil.copyfile(f, a.out/'gfx_r01'/f.name)
        files[f.name] = {'bytes': f.stat().st_size, 'source': sha(source), 'result': sha(f)}
    pack.pop('extra', None); (a.out/'gfx_r01/holds.bin').unlink(missing_ok=True)      # never carry an older list over
    if a.holds:
        if a.holds.read_bytes()[:8] != b'ACBH\3\0\0\0': raise SystemExit('Not a list of holds for this module: '+a.holds.name)
        shutil.copyfile(a.holds, a.out/'gfx_r01/holds.bin')
        pack['extra'] = {'holds.bin': {'bytes': a.holds.stat().st_size, 'result': sha(a.holds)}}
    for folder, names in ((a.build, ('manifest.json', 'candidate.json', 'gfx_roma01.dll')), (a.proxy, ('overlay.json', 'd3d9.dll'))):
        for n in names: shutil.copyfile(folder/n, a.out/'dist'/n)
    pack.update(module_sha256=sha(a.out/'dist/gfx_roma01.dll'), proxy_sha256=sha(a.out/'dist/d3d9.dll'), files=files)
    (a.out/'pack.json').write_text(json.dumps(pack, sort_keys=True, indent=2)+'\n')
    print(len(files), 'maps', 'and holds.bin' if a.holds else '')

if __name__ == '__main__': main()
