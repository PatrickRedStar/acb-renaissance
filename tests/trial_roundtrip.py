"""Exercise the actual candidate and hashes on a temporary, unplayable fixture.

Read the used maps from a private HD snapshot. No game executable, original
selector or Steam installation is used. Only the fixture receives writes.
"""
from pathlib import Path
import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import trial
from baseline import release

def check(ok):
    if not ok: raise ValueError('Trial roundtrip assertion failed')

def reject(game,dist):
    try:
        trial.action(game,dist,'enable')
    except ValueError:
        check(not (game/trial.MODULE).exists() and not (game/trial.BACKUP).exists())
        return
    raise ValueError('Refusal expected')

def run(build,hd):
    pkg=build/'dist'
    info=json.loads((pkg/'candidate.json').read_text())
    manifest=json.loads((pkg/'manifest.json').read_text())
    version=info['version']
    ref=release(version)
    base='gfx_'+version+'.dll'
    check(manifest['base']==base and manifest['module']==trial.MODULE)
    check(ref['source']==info['source'] and ref['files']==info['files'])
    check(hd.is_dir() and hd.name=='gfx_hd' and not (hd.parent/'ACBSP.exe').exists())
    with tempfile.TemporaryDirectory() as tmp:
        game=Path(tmp)/'fixture'
        (game/'gfx_hd').mkdir(parents=True)
        (game/'ACBSP.exe').write_bytes(b'Not a runnable image')
        for f in (base,'d3d9.dll'):
            shutil.copyfile(build/'gfx/out'/f,game/f)
        names=['w_0ee03349.tex',*manifest['additional']]
        for name in names:
            check(bool(re.fullmatch(r'[a-z0-9_]+\.tex',name)) and not (hd/name).is_symlink())
            # Clone only listed maps. Never link the fixture to the source.
            subprocess.run(['cp','--reflink=auto','--',hd/name,game/'gfx_hd'/name],check=True)
        cfg=game/'gfx_auto.txt'
        original=base.encode()+b'\r\n'
        cfg.write_bytes(original)
        check(game.resolve().parent==Path(tmp).resolve())
        with patch.object(trial,'idle',return_value=False):
            reject(game,pkg)
            check(cfg.read_bytes()==original)
        with patch.object(trial,'idle',return_value=True):
            cfg.write_bytes(b'gfx_other.dll')
            reject(game,pkg)
            check(cfg.read_bytes()==b'gfx_other.dll')
            cfg.write_bytes(original)
            trial.action(game,pkg,'enable')
            check(cfg.read_bytes()==trial.MODULE.encode())
            check(trial.sha(game/trial.MODULE)==info['sha256'])
            check('is active' in trial.action(game,pkg,'status'))
            trial.action(game,pkg,'undo')
            check(cfg.read_bytes()==original)
            check(not (game/trial.MODULE).exists() and not (game/trial.BACKUP).exists())
            check('is inactive' in trial.action(game,pkg,'status'))
        print('Fixture verified',version,len(names),'maps, active game and changed selector refused, exact rollback')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('build',type=Path)
    cli.add_argument('snapshot',type=Path)
    args=cli.parse_args()
    run(args.build.resolve(strict=True),args.snapshot.resolve(strict=True))
