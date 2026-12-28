"""Build the owner's offline geometry comparison outside the repository."""
import argparse
import hashlib
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def build(path):
    raw = json.loads(path.read_text())
    report = json.loads((ROOT/'docs/pebble-01.json').read_text())
    module = report.pop('candidate')
    report.pop('control')
    if not (hashlib.sha256((ROOT/'dist/gfx_roma01.dll').read_bytes()).hexdigest()==module
            and report==raw['metrics'] and len(raw['sites'])==24):
        raise ValueError('Different geometry, report or fixture')
    for s in raw['sites']:
        if not (re.fullmatch(r'[0-9a-f]{8}',s['tag']) and len(s['masks'])==24
                and all(len(pair)==2 and all(len(r)==66 for r in pair) for pair in s['masks'])
                and len(s['before'])==len(s['after'])==25):
            raise ValueError('Incomplete sweep')
    data = json.dumps(raw['sites'],separators=(',',':'),allow_nan=False).replace('<',r'\u003c')
    return (HERE/'pebble_view.html').read_text().replace('@@DATA@@',data).replace('@@SHA@@',module[:12])


if __name__=='__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path)
    cli.add_argument('page',type=Path)
    args = cli.parse_args()
    target = args.page.resolve()
    if (args.page.is_symlink() or target.suffix!='.html' or target.is_relative_to(ROOT)
            or any((p/'.git').exists() or (p/'ACBSP.exe').exists() for p in target.parents)):
        cli.error('Choose a new private HTML file outside the repository and game')
    doc = build(args.source)
    with target.open('x') as out:
        out.write(doc)
