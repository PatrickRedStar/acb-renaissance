"""Isolate color and normal changes on pairs regressing in two matched sweeps.

Run via tools/pack_guard.py matrix mix. Use private folders only.
"""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import pack_lab
import pack_matrix as m
import motion_summary as previous
import mix_summary as mix


def key(row):
    return row['diffuse'], row['normal']


def select(pair, left, right):
    """Match by path and by both keys. A regression in a different path is not a repeat."""
    found = []
    m.check(len(left) == len(right) == 3, 'Incomplete baseline')
    for name, a, b in zip(previous.PATHS, left, right):
        m.check(key(a) == key(b) == key(pair) and a['path'] == b['path'] == name,
                'Mismatched motion comparisons')
        if all(r['trial'][0] > r['base'][0] for r in (a, b)):
            found.append(name)
    return found


def catalog(pack, source):
    batches = list(m.batches(pack))
    expected = {f'batch-{i:02d}' for i in range(1, len(batches)+1)}
    m.check({p.name for p in source.glob('batch-*')} == expected, 'Unexpected reference batches')
    manifest = m.read(pack/'pack.json')['files']
    targets, owners = [], {}
    for i, batch in enumerate(batches, 1):
        root = source/f'batch-{i:02d}'
        left, right = [list(previous.batch_report(root, batch, manifest, flag)) for flag in (False, True)]
        for j, pair in enumerate(batch):
            paths = select(pair, left[j*3:j*3+3], right[j*3:j*3+3])
            if not paths:
                continue
            owners[key(pair)] = root
            targets.append(dict(pair, paths=paths))
    m.check(targets, 'No repeated regressions')
    return targets, owners, manifest


def full_level_equal(original, other):
    """Test compressed bytes, including the header and the whole top level."""
    with original.open('rb') as a, other.open('rb') as b:
        header = a.read(20)
        magic,w,h,format_,levels = struct.unpack('<4sII4sI', header)
        m.check(magic==b'HD01' and 0<w<=8192 and 0<h<=8192 and levels>=2 and
                format_ in (b'DXT1',b'DXT5') and header == b.read(20), 'Variant header changed')
        size = ((w+3)//4)*((h+3)//4)*(8 if format_==b'DXT1' else 16)
        while size:
            n = min(size, 65536)
            x, y = a.read(n), b.read(n)
            m.check(len(x) == n and x == y, 'Variant must preserve mip zero')
            size -= n


def adjust(pack, folder, pairs, manifest, *, color_study=False):
    """Read an experimental overlay without changing the source inventory."""
    out = dict(manifest)
    for pair in pairs:
        changed = False
        for item in key(pair):
            name = item + '.tex'
            current, alt = pack/'gfx_r01'/name, folder/name
            entry = manifest[name]
            m.check(m.sha(current) == entry['result'] and
                    alt.stat().st_size == current.stat().st_size, 'Unexpected variant size or origin')
            digest = m.sha(alt)
            if color_study:
                # Only diffuse may change here. HD01 structure and masks
                # are checked separately by the decoder and the lab.
                if item == pair['normal']:
                    m.check(digest==entry['result'], 'Normal changed during color study')
                with current.open('rb') as a, alt.open('rb') as b:
                    m.check(a.read(20)==b.read(20),'Changed color header')
            else:
                full_level_equal(current, alt)
            out[name] = dict(entry, result=digest)
            changed |= digest != entry['result']
        m.check(changed, 'Redundant candidate')
    return out


def check_inputs(folder, rows, manifest):
    doc = m.verify_inputs(folder, rows, manifest)
    m.check(doc.get('mix') == {n:m.sha(HERE/n) for n in
                               ('pack_gpu.c','motion_metric.h','mix_motion.h','pack_lab.py')}
            and doc['layer_sha256'] == m.sha(folder/'overlay_layer.h') == pack_lab.digest(pack_lab.layer())
            and doc['fixture_sha256'] == m.sha(folder/'fixture.h'), 'Different material fixture')
    return doc


def verify(folder, rows, owners, manifest, variant, *, color_study=False):
    doc = check_inputs(folder, rows, manifest)
    check = m.measurements(folder, rows, doc)
    pairs = [key(r) for r in rows]
    data = mix.validate(folder, pairs, None if variant else owners)
    if variant:
        for record in data:
            if record['view'] == 'test':
                continue
            path = owners[key(record)] / (record['view']+'.jsonl')
            reference = [json.loads(s) for s in path.read_text().splitlines()]
            prior = [r for r in reference if key(r) == key(record) and r['path'] == record['path']]
            m.check(len(prior) == 1 and prior[0]['base']==record['stats'][0], 'Changed source image on variant')
            if record['path']=='near' and not color_study:
                bins = record['bins']
                m.check(prior[0]['trial']==record['stats'][3] and
                        prior[0]['added']==sum(bins[8::2]) and prior[0]['removed']==sum(bins[1:8:2]),
                        'Variant changed near motion')
    return dict(schema=1, probes=check['probes'], rows=len(data),
                inputs=m.sha(folder/'inputs.json'), shots=m.sha(folder/'pack-results.jsonl'),
                motion=m.sha(folder/'mix.jsonl')), data


def main(args):
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('bundle', 'gfx_hd', 'inventory', 'source', 'output'):
        p.add_argument(name, type=Path)
    p.add_argument('--first', type=int, default=1)
    p.add_argument('--last', type=int, default=999)
    p.add_argument('--only', action='append', help='Diffuse key from the repeated regressions')
    p.add_argument('--variant', type=Path, help='Private variant directory, preserving mip zero by default')
    p.add_argument('--color-study',action='store_true',
                   help='Allow a new top-level diffuse but require a byte-identical normal')
    p.add_argument('--verify', action='store_true', help='Recheck results, without launching D3D9')
    a = p.parse_args(args)
    m.check(not a.color_study or a.variant, 'Color study needs a variant')
    m.check(os.getenv('ACB_MATRIX_GUARD')=='active', 'Use tools/pack_guard.py matrix mix')
    pack, src, dest = (z.resolve() for z in (a.bundle, a.source, a.output))
    blocked = [HERE.parent, a.gfx_hd.resolve(), pack, src]
    if a.variant:
        blocked.append(a.variant.resolve())
    m.check(not any(dest.is_relative_to(f) for f in blocked) and
            not any((d/'.git').exists() or (d/'ACBSP.exe').exists() for d in (dest,*dest.parents)),
            'Use a separate lab')
    targets, owners, manifest = catalog(pack, src)
    overlay = pack/'gfx_r01'
    if a.only:
        targets = [row for row in targets if row['diffuse'] in a.only]
        m.check(len(targets)==len(a.only) and {r['diffuse'] for r in targets} == set(a.only),
                'Unexpected requested pairs')
    if a.variant:
        m.check(a.only and a.variant.is_dir() and not a.variant.is_symlink(),
                'Specify individual pairs for a private variant')
        overlay = a.variant.resolve()
        manifest = adjust(pack, overlay, targets, manifest, color_study=a.color_study)
    jobs = [targets[j:j+15] for j in range(0,len(targets),15)]
    m.check(1 <= a.first <= len(jobs) and a.first <= a.last, 'Invalid job range')
    for i, rows in enumerate(jobs, 1):
        if not a.first <= i <= a.last:
            continue
        folder = dest/f'mix-{i:02d}'
        m.check(not folder.is_symlink(), 'Unexpected lab link')
        if not a.verify:
            print('Preparing', i, 'of', len(jobs), len(rows), 'pairs', flush=True)
            pack_lab.prepare(a.gfx_hd, overlay, folder, [':'.join(key(r)) for r in rows],
                             a.inventory, mix=True)
            inputs = check_inputs(folder, rows, manifest)
            m.wait_idle()
            with (folder/'run.log').open('xb') as log:
                code = subprocess.run(['bash','run.sh','pack.exe'], cwd=folder, stdout=log,
                                      stderr=subprocess.STDOUT).returncode
            if code:
                sys.exit(code)
            m.check(m.read(folder/'inputs.json')==inputs, 'Changed input manifest')
        report, records = verify(folder, rows, owners, manifest, bool(a.variant), color_study=a.color_study)
        if a.verify:
            m.check(m.read(folder/'verified-mix.json') == report, 'Stale mix results')
        else:
            with (folder/'verified-mix.json').open('x') as out:
                json.dump(report, out, sort_keys=True, indent=2)
        print('Verified', i, report['probes'], 'probes', len(records), 'comparisons', flush=True)
