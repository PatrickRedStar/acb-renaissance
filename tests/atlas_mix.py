"""Private atlas mix experiment. Run via tools/pack_guard.py matrix atlas-mix.

The paired ordinary runs already contain two trajectories. The mix shader adds
two single-map controls and an independent third trajectory, reported apart.
Only the three single-sample materials are rendered. No installable output.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import mix_matrix as mm
from mix_matrix import m, mix, pack_lab

SELECTED = {'839bd90c':'2bb98f8c', 'cd433d35':'8f3acbf7', 'f0359df5':'64cf99cc'}
# Bind the experiment to the reviewed lab overlay and its three matched sweeps.
# The old launchers and executable timestamps are intentionally excluded.
CONTROL = 'b7993a5c307131b56a7017606c05354b042d725bc93ebb48665f1dfc2008780b'


def references(layer):
    pack = layer/'trial'
    paths = [pack/'pack.json', pack/'materials.json']
    refs = {}
    for name in ('main', 'high', 'reverse'):
        root = layer if name == 'main' else layer.with_name(layer.name+'-'+name)
        ref = root/'matrix'/'batch-01'
        refs[name] = ref
        paths.extend(ref/f for f in ('verified.json','motion.jsonl','cross.jsonl','fixture.h'))
    digest = hashlib.sha256(''.join(m.sha(p)+'\n' for p in paths).encode('ascii')).hexdigest()
    m.check(digest == CONTROL, 'Different atlas controls')
    doc = m.read(paths[0])
    m.check(doc.get('lab_only') is True and m.read(paths[1]).get('lab_only') is True,
            'Expected an isolated study')
    rows = [r for batch in m.batches(pack) for r in batch if r['diffuse'] in SELECTED]
    m.check(len(rows) == 3 and dict(map(mm.key, rows)) == SELECTED, 'Different atlas pairs')
    for row in rows:
        for key in mm.key(row):
            filename = key+'.tex'
            entry = doc['files'][filename]
            m.check(m.sha(pack/'gfx_r01'/filename) == entry['result'] and
                    m.sha(refs['main']/'gfx_hd'/filename) == entry['source'], 'Changed input map')
    return pack, doc['files'], rows, refs


def fixture(ref, lab, direction):
    # The only change allowed in the header is dropping the unrelated metal pair.
    before = (ref/'fixture.h').read_text()
    expected = ''.join(line for line in before.splitlines(True) if '    {0xe8a3f3e4u,' not in line)
    m.check(before != expected and expected.startswith('#define SIDE 512\n'+pack_lab.lighting(direction)[0])
            and expected == (lab/'fixture.h').read_text(), 'Different shader, light or case list')


def measure(lab, ref, rows, manifest, direction, run):
    pairs = [mm.key(r) for r in rows]
    fixture(ref, lab, direction)
    inputs = mm.check_inputs(lab, rows, manifest)
    if run:
        m.wait_idle()
        with (lab/'run.log').open('xb') as log:
            result = subprocess.run(['bash','run.sh','pack.exe'], cwd=lab, stdout=log,
                                    stderr=subprocess.STDOUT)
        if result.returncode:
            sys.exit(result.returncode)
        m.check(m.read(lab/'inputs.json') == inputs, 'Changed input manifest')
    # Reuse the standard mix checker: counts, amplitudes, 16 coincidence bins,
    # repeat frames, old and new results and added/removed events must match.
    report, records = mm.verify(lab, rows, {k:ref for k in pairs}, manifest, False)
    old = m.read(ref/'verified.json')['rows']
    matched = [r for r in old if r['diffuse'] in SELECTED]
    current = m.measurements(lab, rows, inputs)
    m.check(report['probes'] == len(rows)*3072 and current['rows'] == matched,
            'Different static probes or depth tail')
    for row in rows:
        name = 'pair-'+row['diffuse']+'.ppm'
        m.check(m.sha(ref/name) == m.sha(lab/name), 'Different preview pixels')
    report.update(fixture=inputs['fixture_sha256'], program=inputs['exe_sha256'])
    return report, records


def tally(rows):
    # Count deltas need not be additive. The last term is the difference
    # of differences. Peaks are maxima, not tracked pixel locations.
    t = mix.totals(rows)
    counts = [t[k]['count'] for k in mix.MIXES]
    t['count_interaction'] = counts[3]-counts[1]-counts[2]+counts[0]
    return t


def aggregate(records):
    m.check(len(records) == 27 and len({mix.checked(r) for r in records}) == 27,
            'Incomplete mixed sweep')
    control = [r for r in records if r['view'] != 'test']
    holdout = [r for r in records if r['view'] == 'test']
    m.check(len(control) == 18 and len(holdout) == 9, 'Missing trajectory')
    result = {}
    for key in SELECTED:
        chosen = [r for r in records if r['diffuse'] == key]
        result[key] = dict(matched=tally([r for r in chosen if r['view'] != 'test']),
                           holdout=tally([r for r in chosen if r['view'] == 'test']),
                           sweeps=[dict(view=r['view'], path=r['path'], stats=r['stats'],
                                        bins=r['bins']) for r in chosen])
    return dict(matched=tally(control), holdout=tally(holdout), materials=result)


def focus(all_rows):
    out = {}
    for tag, light, key, path, index, expected in (
        ('cliff_count','reverse','cd433d35','mip',0,(94,96)),
        ('prop_peak','high','839bd90c','mid',2,(54,55))):
        selected = [r for r in all_rows[light] if r['view']=='motion'
                    and r['path']==path and r['diffuse']==key]
        m.check(len(selected)==1 and tuple(selected[0]['stats'][i][index] for i in (0,3))==expected,
                'Reference regression not reproduced')
        out[tag] = dict(light=light, material=key, view='motion', path=path, **tally(selected))
    return out


def main(args):
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','output'):
        p.add_argument(name, type=Path)
    opt = p.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run', action='store_true')
    opt.add_argument('--verify', action='store_true')
    a = p.parse_args(args)
    m.check(os.getenv('ACB_MATRIX_GUARD') == 'active', 'Use tools/pack_guard.py matrix atlas-mix')
    dest = a.output.resolve()
    layer = a.layer.resolve()
    roots = [HERE.parent, layer, layer.with_name(layer.name+'-high'), layer.with_name(layer.name+'-reverse')]
    m.check(not a.output.is_symlink() and not any(dest.is_relative_to(r.resolve()) for r in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (dest,*dest.parents)), 'Use a separate private folder')
    pack, manifest, rows, refs = references(layer)
    if a.run:
        dest.mkdir(mode=0o700,parents=True,exist_ok=False)
    report = dict(schema=1, lab_only=True, release_pairs_added=0, pairs=len(rows), reference=CONTROL,
                  inventory=m.sha(a.inventory), threshold=mix.THRESHOLD, samples_per_sweep=mix.SAMPLES,
                  variants=list(mix.MIXES), stats=['count','sum','peak'], lights={})
    combined = {}
    for name, ref in refs.items():
        lab = dest/name
        direction = m.SUNS[name]
        m.check(not lab.is_symlink(), 'Linked output')
        if a.run:
            pack_lab.prepare(refs['main']/'gfx_hd', pack/'gfx_r01', lab,
                             [':'.join(mm.key(r)) for r in rows], a.inventory, mix=True, direction=direction)
        proof, records = measure(lab,ref,rows,manifest,direction,a.run)
        combined[name] = records
        report['lights'][name] = dict(direction=list(direction), proof=proof, **aggregate(records))
        print(name, proof['probes'], 'probes, 18 matched sweeps, 9 holdouts', flush=True)
    report['focus'] = focus(combined)
    for part, extra in [('matched',False),('holdout',True)]:
        report[part] = tally([r for group in combined.values() for r in group if (r['view']=='test')==extra])
    output = dest/'atlas-mix.json'
    if a.run:
        with output.open('x') as out:
            json.dump(report,out,indent=2,allow_nan=False)
            out.write('\n')
    else:
        m.check(not output.is_symlink() and m.read(output)==report, 'Different atlas mix summary')
    for key, row in report['focus'].items():
        print(key, [(k,row[k]['count'],row[k]['peak']) for k in mix.MIXES], flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
