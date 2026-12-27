"""Build the private fronton lighting preview from the local test mesh."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MAP = 'w_5df42f6c.tex'


def generate(folder, out):
    out = out.absolute()
    parent = out.parent.resolve(strict=True)
    if (os.path.lexists(out) or parent.is_relative_to(ROOT) or
            parent.is_relative_to(folder.resolve(strict=True)) or
            any(os.path.lexists(p/'.git') or (p/'ACBSP.exe').exists()
                for p in (parent, *parent.parents))):
        raise ValueError('Choose a new private HTML file outside the repository and game')
    path = folder / MAP
    records = (ROOT / 'stable/gfx_hd.tsv').read_text(encoding='ascii').splitlines()
    if path.is_symlink() or not path.is_file() or path.stat().st_size != 1398121:
        raise ValueError('Not a regular height map')
    data = path.read_bytes()
    if f'{hashlib.sha256(data).hexdigest()}\t{len(data)}\t{MAP}' not in records:
        raise ValueError('Unknown height map')
    template = (ROOT/'tools/front_view.html').read_text()
    if template.count('@@MESH@@') != 1:
        raise ValueError('Invalid template')
    with tempfile.TemporaryDirectory(dir=parent) as tmp:
        (Path(tmp)/MAP).write_bytes(data)
        exe = Path(tmp)/'front'
        subprocess.run(['clang','-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function',
                        ROOT/'tests/front_export.c','-lm','-o',exe], check=True,
                       env={**os.environ, 'TMPDIR':tmp})
        raw = subprocess.check_output([exe, tmp]).decode('ascii').strip()
    model = json.loads(raw)
    if (len(model['v']) != 552*55*3 or len(model['i']) != 44712*3 or
            min(model['i']) != 0 or max(model['i']) != 552*55-1 or
            set(raw)-set('0123456789-.,"iv:{}[]')):
        raise ValueError('Unexpected mesh data')
    with out.open('x',encoding='utf-8') as f:
        f.write(template.replace('@@MESH@@',raw))
    print('Generated local inspection view for 44,712 triangles.')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gfx_hd',type=Path)
    cli.add_argument('out',type=Path)
    args = cli.parse_args()
    generate(args.gfx_hd, args.out)
