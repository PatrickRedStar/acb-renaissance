"""Aggregate readbacks from a completed mix run and two panel experiments.

Call matrix mix --verify first for the full input byte checks. This report
rechecks the records, shader sources, pair identities and linked digests.
"""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from mix_matrix import m, mix, catalog, key, previous


def load(folder, rows, owners, manifest, variant):
    doc = m.read(folder/'inputs.json')
    proof = m.read(folder/'verified-mix.json')
    m.check(proof == dict(schema=1, probes=3072*len(rows), rows=9*len(rows),
                         inputs=m.sha(folder/'inputs.json'), shots=m.sha(folder/'pack-results.jsonl'),
                         motion=m.sha(folder/'mix.jsonl')), 'Invalid mix verification record')
    m.check(doc['mix']=={n:m.sha(HERE/n) for n in ('mix_motion.h','pack_gpu.c','motion_metric.h','pack_lab.py')}
            and doc['fixture_sha256']==m.sha(folder/'fixture.h')
            and doc['exe_sha256']==m.sha(folder/'pack.exe')
            and doc['layer_sha256']==m.sha(folder/'overlay_layer.h'), 'Different mix executable or sources')
    summary = m.measurements(folder, rows, doc)
    for row, item, case in zip(rows, summary['rows'], doc['cases'], strict=True):
        previous.validate_case(row, case, item, manifest)
    return mix.validate(folder, [key(r) for r in rows], None if variant else owners)


def selected_stats(rows, targets):
    """Distinguish a flagged path from a flagged material."""
    by_pair = {key(t):t['paths'] for t in targets}
    selected = [r for r in rows if r['path'] in by_pair[key(r)]]
    result = {}
    for view in mix.VIEWS:
        part = [r for r in selected if r['view']==view]
        positive = [r for r in part if r['stats'][3][0] > r['stats'][0][0]]
        by_path = {}
        for path in mix.PATHS:
            group = [r for r in part if r['path']==path]
            by_path[path] = dict(tested=len(group), confirmed=sum(
                r['stats'][3][0] > r['stats'][0][0] for r in group))
        result[view] = dict(**mix.totals(part), confirmed_paths=len(positive),
                            confirmed_pairs=len({key(r) for r in positive}), paths=by_path)
    return result


def compare(before, after):
    """One position in the nine-row sequence is one set of pixel triples."""
    result = []
    for a, b in zip(before, after, strict=True):
        m.check(mix.checked(a)==mix.checked(b) and a['stats'][0]==b['stats'][0],
                'Mixed inputs have different controls')
        if a['path']=='near':
            m.check(a==b, 'Near motion changed')
        result.append(dict(view=a['view'], path=a['path'],
                           y9=a['stats'][0], previous=a['stats'][3], next=b['stats'][3]))
    return result


def release(pack, matrix, baseline, new, experiment):
    targets, owners, manifest = catalog(pack, matrix)
    before = []
    for n in range(0,len(targets),15):
        before += load(baseline/f'mix-{n//15+1:02d}', targets[n:n+15], owners, manifest, False)
    fresh = m.read(new/'pack.json')['files']
    m.check(manifest.keys()==fresh.keys() and all(
        (r['bytes'],r['source'])==(fresh[k]['bytes'],fresh[k]['source'])
        for k,r in manifest.items()), 'Changed source pack')
    changed = {k for k in manifest if manifest[k]['result'] != fresh[k]['result']}
    panels = [r for r in targets if r['kind']=='contour']
    m.check(len(panels)==2 and changed=={k+'.tex' for r in panels for k in key(r)},
            'Expected the two measured contour pairs only')
    after = load(experiment/'mix-01',panels,owners,fresh,True)
    material = {}
    for panel in panels:
        def entries(rows):
            return [r for r in rows if key(r)==key(panel)]
        material[panel['diffuse']] = compare(entries(before), entries(after))
    subset = [r for r in before if key(r) in {key(p) for p in panels}]
    return dict(schema=1, baseline_pairs=len(manifest)//2, selected=len(targets),
                input_batches=(len(targets)+14)//15, observed=sum(bool(t['frames']) for t in targets),
                changed_maps=len(changed), flagged=selected_stats(before,targets),
                survey=mix.summarize(before), panels=material, columns=['count','sum','peak'],
                previous=mix.totals(subset), next=mix.totals(after))


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('pack','matrix','baseline','new','experiment'):
        parser.add_argument(name, type=Path)
    try:
        args=parser.parse_args()
        print(json.dumps(release(**vars(args)), indent=2, allow_nan=False))
    except (OSError,ValueError,TypeError,KeyError,OverflowError):
        parser.error('Invalid mix inputs or controls')
