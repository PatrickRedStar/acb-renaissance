"""Reproduce the selected reference module before applying visual layers.

The historical y6 tree and packaged files stay untouched. y8 and y9 carry only
the renderer changes needed for the byte-verified local module.
"""
import json
from pathlib import Path
import shutil
from build import ROOT, plugin, reproduce, sha

DEFAULT = 'y9'
BASES = ('y6','y8','y9')

def release(version):
    if version not in BASES:
        raise ValueError('Unsupported renderer baseline')
    root=ROOT/'stable' if version=='y6' else ROOT/'upstream'/version
    info=json.loads((root/'release.json').read_text())
    if info['version']!=version or 'gfx_'+version+'.dll' not in info['files']:
        raise ValueError('Wrong baseline manifest')
    return info

def digest(path):
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise ValueError('Unexpected source type')
    return sha(path) if path.is_file() else None

def overlay(gfx,update):
    gfx=gfx.resolve(strict=True)
    update=update.resolve(strict=True)
    if gfx.is_relative_to(ROOT/'upstream') or gfx==update:
        raise ValueError('Use a disposable build copy')
    changes=json.loads((update/'changes.json').read_text())
    pending=[]
    for name,pair in changes.items():
        key=Path(name)
        if (key.is_absolute() or key.as_posix()!=name or '..' in key.parts or
                len(key.parts)>2 or (len(key.parts)==2 and key.parts[0]!='ao')
                or key.suffix not in {'.c','.h','.hlsl','.sh'}):
            raise ValueError('Unexpected baseline path')
        old,new=gfx/key,update/key
        if old.parent.is_symlink() or new.parent.is_symlink():
            raise ValueError('Unexpected source directory')
        if (digest(old)!=pair['before'] or digest(new)!=pair['after'] or
                pair['before']==pair['after']):
            raise ValueError('Baseline mismatch for '+name)
        pending.append((old,new,pair['after']))
    for old,new,expected in pending:
        if expected is None:
            old.unlink()
        else:
            shutil.copyfile(new,old)
            if digest(old)!=expected:
                raise ValueError('Failed baseline copy')

def prepare(out,version=DEFAULT):
    info=release(version)
    gfx=reproduce(out)
    if version!='y6':
        overlay(gfx,ROOT/'upstream'/'y8')
        if version=='y9':
            overlay(gfx,ROOT/'upstream'/'y9')
        name='gfx_'+version
        spec=info['files'][name+'.dll']
        module=plugin(gfx,name,spec['timestamp'])
        if sha(module)!=spec['sha256'] or module.stat().st_size!=spec['bytes']:
            raise ValueError('Cannot reproduce '+name+'.dll')
        print(spec['sha256'],name+'.dll')
    return gfx,info
